# ScalePrinter profile editor

## Runtime path

The browser submits one bounded command to COMMON's existing
`/application/action` endpoint. COMMON places the command in its single
mailbox; the persistent APPLICATION worker executes it through
`appHandleWebAction()`. No second task, timer, queue, or direct NVS
access is introduced.

A command is acknowledged only after the APPLICATION callback completes.
The browser polls the existing action-status endpoint and reloads the page
after a successful operation.

## Supported commands

| Action | Payload | Result |
|---|---|---|
| `profile-select` | Decimal profile ID | Select existing profile |
| `profile-add` | Preset index 0..4 | Clone preset to lowest free ID and select it |
| `profile-delete` | Decimal profile ID | Delete profile; cannot delete the last profile |
| `profile-mode` | `ID|mode` | Change only the selected profile's operating mode; protocol dependencies are resolved by APPLICATION |
| `profile-set` | `ID|field|value` | Retained for bounded internal single-field operations |
| `profile-update` | Legacy full-field payload | Retained for compatibility/tests; not used by the web editor |

The web editor exposes only two operating modes: 1=STABLE and 2=REQUEST.
It sends only the selected profile ID and the selected mode. Parser, framing,
baud rate, data bits, parity, stop bits and flow control are not browser
inputs and are never copied from hidden form fields.

APPLICATION resolves protocol dependencies atomically:
- REQUEST is supported only for PR-II; it selects the PR-II parser and
  `PRII_REQUEST_15_BYTE` framing.
- STABLE resolves PR-II to `CRLF_THREE_LINES_MIDDLE_WEIGHT`.
- STABLE resolves DB-H and DBII-E to `CRLF_LINE`.
- Models with undocumented/unknown framing are rejected rather than assigned
  an invented protocol configuration.
- Existing serial parameters from the profile are preserved; the editor does
  not expose them as independent choices.

The complete candidate profile is validated before replacing the in-memory
profile. No intermediate mode/framing combination is persisted.

## Mode transition transaction

The web editor handles `profile-mode` as a dedicated transition:

1. Snapshot the selected profile and stop its current UART lease.
2. Apply the candidate mode and its derived parser/framing configuration.
3. Acquire UART with the candidate configuration.
4. Only after successful runtime activation, commit the profile through A/B storage.
5. If activation fails, restore the previous in-memory profile and runtime configuration.
6. If storage fails, stop the temporary runtime, reload the committed A/B profile, and restore the previous UART-running state.

Thus a failed mode change is reported as failed and must not leave a newly persisted mode that the APPLICATION worker could not activate. A successful change returns only after both runtime activation and storage commit have succeeded.

## Runtime and storage safety

- The APPLICATION worker stops its UART lease before mutating the catalog.
- The repository's A/B storage writer verifies the inactive bank before
  switching the active marker.
- A failed save reloads the committed catalog instead of keeping unsaved edits.
- After a successful save, the selected profile is reapplied and UART is
  reacquired using the existing worker flow.
- Unsupported protocol combinations are rejected before storage is changed.
- Invalid commands do not change the catalog; if UART had been running, the
  previous profile is reapplied and UART is reacquired.

## Regression addressed

The former browser form submitted hidden parser/serial/framing fields alongside
the visible mode. Its stop-bit representation did not match the update parser's
expected range (the model stores ONE as enum value 0, while the legacy update
payload expected 1), so an otherwise valid mode change could be rejected.
The new mode-only action removes this coupled payload entirely and makes the
APPLICATION the sole authority for dependent settings.


## Manual REQUEST read button

The main-page «Read weight» command is a one-shot request. The browser submits
it once to the existing APPLICATION action endpoint and does not wait for the
scale response or the worker's protocol timeout. In REQUEST mode the button
remains continuously enabled; it is disabled only in STABLE mode. There is no
browser timeout, debounce or response wait. Live weight/status continues to
be refreshed independently by the existing weight-status poll. No extra
worker, timer, endpoint or protocol retry is added.


## Manual REQUEST button availability

The weight-read button is always rendered and disabled only for STABLE mode. In REQUEST mode it remains continuously enabled. Each click submits a new APPLICATION action immediately, without browser debounce, lockout timer, or waiting for a scale response. A new request replaces any previous unanswered/terminal REQUEST exchange; stale UART bytes are drained before the new protocol start command. Protocol processing remains asynchronous and retains its bounded worker-side ACK/frame deadline for diagnostics; it never blocks the button or APPLICATION loop.


The live weight refresh script must not depend on manual-request button lockout state. In REQUEST mode the read button remains continuously enabled; status refresh and diagnostics remain independent of button clicks.
