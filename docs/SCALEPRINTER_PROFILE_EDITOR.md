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
| `profile-update` | `ID|manufacturer|model|parser|baud|data|parity|stop|flow|mode|framing` | Atomically replace editable profile fields |
| `profile-set` | `ID|field|value` | Change one field; retained for bounded single-field operations |

The mailbox payload limit is 191 bytes. Profile IDs are decimal integers.
Parser values are 0=PRII, 1=DBH, 2=DBIIE, 3=HDI, 4=SW. Data bits are 7 or 8;
parity is 0=NONE, 1=EVEN, 2=ODD; stop bits are 1 or 2; flow control is 0 or 1.
Transmission mode is 1=STABLE, 2=REQUEST, 3=CONTINUOUS. Framing is
1=CRLF_THREE_LINES_MIDDLE_WEIGHT, 2=CRLF_LINE, 3=PRII_REQUEST_15_BYTE.

The `mode-framing` single-field command updates both protocol fields together. The update command validates the complete candidate profile before changing
the in-memory catalog. Mode and framing are therefore changed together, so an
intermediate invalid combination is never persisted. Profile text is bounded
by the existing model capacities and cannot contain the command separator.

## Runtime and storage safety

- The APPLICATION worker stops its UART lease before mutating the catalog.
- The repository's A/B storage writer verifies the inactive bank before
  switching the active marker.
- A failed save reloads the committed catalog instead of keeping unsaved edits.
- After a successful edit, the selected profile is reapplied. A profile with
  unknown or unsupported runtime parameters is retained but leaves UART
  disabled and reports the existing DEGRADED lifecycle state.
- A failed UART reacquisition reports FAULTED.
- Invalid commands do not change the catalog; if UART had been running, the
  previous profile is reapplied and UART is reacquired.

## Current scope

The web page supports listing, selecting, adding, deleting, and editing the
manufacturer, model, parser, baud, data bits, parity, stop bits, flow control,
transmission mode, and framing. Product-specific protocol parameters beyond
these model fields are not inferred or added by the editor.
