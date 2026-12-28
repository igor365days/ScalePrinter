# ScalePrinter — Stage 1 implementation plan (COMPLETED / HISTORICAL)

> This is the original Stage 1 plan and is retained for project history. It is not an active backlog. Stage 1 and subsequent application integration work have been completed; consult `docs/STATUS.md` for the current implementation baseline.


Date: 2026-11-20
Branch: `feature/on-demand-memory-report`
Legacy behavior reference: `Common_v0_33_BLE_ScalePrinter_v0_8.ino`
CT baseline at planning: `6cc2a9d60e93f976afa640d9af8d306a2bbe46b3`

## 1. Purpose and exit result

Stage 1 restores the complete scale-facing part of the former ScalePrinter application as a real CT APPLICATION. At the end of this stage the device must provide a ScalePrinter interface (not a diagnostic-only page), allow selection and editing of a scale profile, preserve the selection across reboot, acquire the COMMON UART resource with the profile's serial settings, decode the selected protocol, and display the latest accepted weight and connection/decoder state.

Stage 1 does not yet print labels. Products, calculations, barcode generation, template management and HPRT transport remain later stages. The scale-facing part must nevertheless expose a clean weight event/result API so later product/print stages can consume it without reworking UART or parser code.

## 2. Evidence from legacy ScalePrinter v0.8

The historical sketch was inspected directly. The following are application behaviors, not COMMON architecture to copy:

- Application-owned scale profiles are stored as `/scale_profiles.json`; selected profile ID is stored under the application NVS key `scaleProfile`.
- The legacy profile capacity is 20.
- A profile contains: ID, manufacturer, model, serial settings (baud, data bits, parity, stop bits, flow control), transmission mode, framing definition, and parser ID.
- Serial and transmission fields preserve whether a value was explicitly defined and whether it came from the profile or a manufacturer default.
- The scale settings UI lists profiles, selects the active profile, shows resolved serial settings, allows editing/adding/deleting profiles, and does not allow deleting the final profile.
- Legacy parser entry points are distinct: PR-II, DB-H, DBII-E, HDI and SW. Similar textual formats are not a reason to merge their profile/parser identities.
- PR-II STABLE uses a rolling three-line CR/LF group; the middle line contains the weight. On an invalid group the last two lines are retained for resynchronization.
- PR-II REQUEST uses the transaction 0x05 -> ACK 0x06 -> 0x11 -> 15-byte response. The frame parser accepts status S/U; only S with a non-zero weight is eligible for the old automatic print path.
- The old request implementation uses blocking waits and direct Serial1 access. Those mechanics must not be copied. Reimplement the protocol as a bounded, non-blocking state machine in the existing COMMON-managed APPLICATION worker, using COMMON UART APIs.
- The legacy `processScaleLine()` rejects zero weight. This remains an acceptance rule for the future weight event, but Stage 1 has no printer side effect.

Legacy application routes relevant to this stage were `/settings`, `/scale-profile`, `/scale-settings-save`, `/scale-profile-new`, `/scale-profile-delete`, and `/scale-read`. The new CT version must use the one COMMON HTTP server and a generic application web-action boundary; it must not register routes through direct access to `server`.

## 3. Stage 1 user interface

The COMMON header/navigation remains COMMON-owned. The ScalePrinter application page becomes the application home and contains:

1. **Scale status**
   - selected manufacturer/model/profile;
   - effective serial format (baud, data bits, parity, stop bits, flow control);
   - effective transmission mode and framing;
   - UART state (not configured / acquiring / receiving / protocol timeout / fault);
   - received byte count, decoded frame count and invalid/overflow counters;
   - latest parsed weight, unit and stable/unstable state;
   - last protocol activity indication based on event timestamps, not a periodic sampler.

2. **Scale selection**
   - select an existing profile;
   - open profile editor;
   - add profile;
   - delete profile, except the final remaining profile;
   - display which settings are explicit and which are inherited from manufacturer defaults.

3. **Profile editor**
   - ID, manufacturer, model, parser;
   - serial parameters;
   - transmission mode and framing;
   - validation before a profile can become active;
   - no unsupported defaults silently inserted into an unknown model.

The UI must be usable on a phone and preserve the visual conventions of COMMON. No JavaScript polling loop is needed for the first implementation; status refresh is explicit/page-based until a concrete live-update requirement is demonstrated.

## 4. Profile and configuration model

Preserve the legacy conceptual model rather than flattening it to the current five-entry catalog:

- Maximum 20 profiles, fixed-capacity storage.
- Each field has a defined flag and source marker (profile, manufacturer default, unknown).
- Parser ID remains a separate explicit field.
- Transmission mode and framing are independent.
- Unknown/unsupported serial or transmission values remain UNKNOWN; never infer a protocol from manufacturer/model text alone.
- Profile validation checks ID uniqueness, required identity fields, parser support, supported UART settings, and mode/framing compatibility.
- A profile is not activated if its effective serial configuration cannot be represented by the selected COMMON UART hardware.
- Existing CAS profile catalog remains a set of known presets, not a hard-coded limitation to five total profiles. User-defined profiles can be added within the fixed 20-profile cap.

The first migration should import the known CAS presets with evidence-backed values. Unknown HDI/SW framing/mode remains visibly unknown until the user supplies or verifies it. REQUEST is supported only for the PR-II profile where the evidence exists.

## 5. Runtime architecture

### COMMON responsibilities
- Own physical UART1 and its pins.
- Keep the confirmed ESP32-C3 wiring: RX GPIO4, TX GPIO3.
- Expose only the logical UART acquire/available/read/write/release API.
- Own the HTTP server, authentication and application request dispatch.
- Expose a generic APP-scoped persistence API. It must not expose the global `appNVS`, COMMON NVS namespace, Preferences object or LittleFS internals.
- Keep the existing single APPLICATION worker; no additional task or timer.

### APPLICATION responsibilities
- Own profile schema, validation, defaults, selected profile, parsers and framing.
- Acquire UART only after profile validation.
- Release UART on stop, profile change and runtime fault.
- Consume at most a bounded number of bytes per worker iteration.
- Keep parsing allocation-free with fixed-size buffers.
- For REQUEST mode, execute a non-blocking state machine with bounded ACK/frame deadlines. No delay loops or blocking wait in appLoop.
- Publish a compact latest-weight result and bounded counters; no unbounded history.
- Ignore zero weight for the accepted-weight event. Preserve S/U status; unstable readings may be displayed but must not be marked accepted/stable.

### Web request concurrency
The COMMON HTTP handler runs in COMMON loop context; the APPLICATION worker runs separately. Do not mutate worker-owned active configuration directly from the web handler. The generic application action boundary must validate and stage a fixed-size request. The worker applies it at a safe callback boundary, releases/reacquires UART as needed, and acknowledges success/failure through bounded application state. No blocking wait for the worker from the HTTP handler.

## 6. Persistence and integrity

- Use an APP_ID-isolated COMMON storage service, not direct `appNVS` or LittleFS access.
- Store the profile catalog and selected profile as a versioned, bounded payload.
- Enforce a maximum serialized size before writing.
- Write a temporary/inactive record, verify it, then mark/replace the committed record so an interrupted write cannot destroy the previous valid profile set.
- Load into a temporary fixed-capacity structure, validate the entire record, then publish it to active RAM state.
- If storage is missing or corrupt, preserve the previous valid/default behavior, report a clear application configuration status, and do not silently overwrite the bad record during boot.
- Write only when profile data or selection actually changes.
- Factory reset clears only ScalePrinter-owned records through COMMON's APP storage contract.

## 7. Implementation increments

### 1.1 — COMMON contracts required by the stage
- Add the smallest generic APP storage operations needed for bounded key/value or blob read/write/remove.
- Add one generic authenticated application-action dispatch path on the existing server.
- Dispatch through a single fixed-size mailbox to the existing APPLICATION worker; action names are limited to 23 ASCII identifier characters and payloads to 191 bytes; reject a second request while pending/processing.
- Return HTTP 202 with a sequence number on acceptance; expose authenticated `/application/action-status?sequence=N` for pending/completed/failed acknowledgement. The retained result expires when a new command is accepted.
- Keep the standalone CT binding inert and compile-safe.
- Document the public API and ownership boundary.
- Native tests for argument bounds, action-name/payload validation, key/size validation and storage result handling.
- APPLICATION action callback executes only in the worker; completion/failure is retained in bounded COMMON state and can be queried by sequence.

### 1.2 — Legacy profile model and persistence

**Implementation status: complete in source and native tests.**

Implemented:
- Fixed-capacity 20-profile model with unique non-zero IDs, separate parser identity, bounded manufacturer/model strings, and per-field defined/source metadata.
- Evidence-backed CAS preset conversion for the five parser identities. HDI/SW transmission mode and framing remain UNKNOWN.
- Bounded add/select/delete operations; deletion of the final profile is rejected.
- Deterministic little-endian version-1 binary serialization with CRC32, strict length/version/enum/source validation and no dynamic allocation. Maximum encoded catalog size is 1,376 bytes, within the COMMON 4,096-byte blob limit.
- A/B NVS repository: write inactive bank, read back and verify CRC/length, then switch a one-byte active marker. Boot loading validates the selected bank and falls back to the other bank if corrupt.
- Native model, serialization and repository tests, including interrupted-write and corrupt-active-bank recovery cases.
- Profile loading/saving through the COMMON APP storage API and ScalePrinter lifecycle callbacks. Profiles with unknown or unsupported settings remain inactive rather than receiving invented settings.
- Reset callbacks clear only ScalePrinter-owned records and preserve recovery data if any removal fails.

Explicitly not claimed:
- Legacy JSON import/backward compatibility. The exact legacy stored JSON schema and migration behavior have not been verified; the new CT storage format is versioned binary.
- Physical persistence acceptance on the user's controller.

### 1.3 — Scale settings UI

**Implementation status: implemented; native action handling and firmware compilation pass.**

- Profile list, selection, add from the known CAS catalog, edit and delete are exposed on the ScalePrinter application page.
- The editor covers identity, parser, serial parameters, transmission mode and framing.
- Profile mutations are submitted through the COMMON application-action mailbox and applied in the APPLICATION worker, not directly in the HTTP handler.
- Successful edits are saved through the A/B repository. Failed saves reload the last committed profile set.
- The UI prevents deleting the final profile and reports asynchronous command completion/failure.

Physical browser/controller acceptance remains separate from native and CI evidence.

### 1.4 — Continuous/STABLE UART integration

**Implementation status: decoder and live APPLICATION receive path implemented; native tests pass.**

- PR-II three-line middle-weight framing and CRLF single-line framing are separate.
- PR-II, DB-H, DBII-E, HDI and SW parser identities remain distinct.
- The selected profile's parser, mode and framing are passed into the live decoder.
- Receive work is bounded to 64 bytes per APPLICATION worker iteration; parsing uses fixed buffers.
- Malformed, overlong and zero readings are rejected. The previous accepted result is retained.
- Native tests cover all five parser identities, framing, zero rejection, PR-II resynchronization and the DB-H live receive path.

Physical reception and protocol confirmation with the actual connected scale are still pending.

### 1.5 — PR-II REQUEST state machine

**Implementation status: implemented and covered by deterministic native tests.**

- Non-blocking 0x05 / ACK 0x06 / 0x11 / 15-byte response sequence.
- Explicit WAIT_ACK, SEND_REQUEST, WAIT_FRAME, COMPLETE, TIMEOUT and ERROR states.
- Fixed 15-byte frame buffer, bounded receive budget and wrap-safe 5-second phase deadlines.
- Triggered by an explicit application action; no periodic polling task, blocking wait or delay loop.
- Preserves S/U status and leaves unknown frame byte semantics uninterpreted.
- Zero readings and malformed frames are rejected without replacing the last accepted result.
- Native tests cover ACK, request transmission, split frames, stable/unstable values, timeout, timer wraparound, zero and malformed responses.
- APPLICATION integration tests verify the transmitted bytes and published result.

Physical validation against a real PR-II scale remains pending.

### 1.6 — CI and resource acceptance

**Implementation status: CI/build verification complete for the current source snapshot; hardware resource acceptance remains open.**

- Native lifecycle, storage, web-action, profile, parser, stream decoder, PR-II request and UART APPLICATION tests run in CI.
- Standalone CT and CT + ScalePrinter compile for Classic ESP32 and ESP32-C3.
- Current build-time Flash/static-RAM figures are recorded in `docs/CT_BUILD_COMPOSITIONS.md`.
- COMMON on-demand memory reporting is available without a periodic diagnostic task.
- Runtime heap, largest free block and APPLICATION stack high-water must be captured on the actual ScalePrinter firmware after hardware validation. Existing COMMON memory screenshots are not a substitute for measurements under ScalePrinter operation.
- Physical UART reception on ESP32-C3 with RX GPIO4/TX GPIO3 is not yet confirmed in this source/CI record.

## 8. Stage 1 acceptance criteria

Stage 1 is complete only when all are true:

- ScalePrinter page is a real scale-management UI, not the present UART diagnostic-only page.
- All five legacy CAS parser identities remain distinct.
- Profiles can be selected, added, edited and deleted within the fixed cap; the final profile cannot be deleted.
- Profile selection and edits survive reboot and corrupted writes do not destroy the last valid configuration.
- COMMON remains the only owner of WebServer, auth, NVS and physical UART.
- ScalePrinter has no direct access to `server`, `appNVS`, `LittleFS`, `Serial1` or GPIO.
- STABLE decoding is connected to live UART and uses the correct profile framing.
- PR-II REQUEST uses a non-blocking state machine; no blocking wait/delay.
- Zero readings are not emitted as accepted weight events.
- Native tests and both firmware composition matrices pass.
- Physical UART reception is verified on ESP32-C3 with RX GPIO4/TX GPIO3.
- Flash/static RAM and runtime heap/stack measurements are recorded separately.

## 9. Initial Stage 1 exclusions

The following were excluded from the original Stage 1 acceptance scope on 2026-11-20. They were deferred to subsequent implementation work, not discarded:

- products, prices, composition or sum;
- VMN-13/EAN-13 barcode generation;
- template database, template import or preview;
- HPRT IP/port settings or TCP client;
- ZPL form loading, CP1251 conversion or printing;
- automatic/manual label printing.

The later implementation status is recorded separately below. The original Stage 1 exit criteria remain limited to scale profile management and scale communication; implementing later-stage functions does not waive physical UART acceptance.

## 10. Current known risks and remaining acceptance work

1. **Physical UART validation is outstanding.** Verify the actual scale model, serial parameters, MAX3232 wiring, byte stream, framing and weight interpretation on ESP32-C3. CI and native UART mocks do not establish hardware acceptance.
2. **HDI/SW profiles remain intentionally incomplete.** Their transmission mode/framing and unsupported serial defaults must remain UNKNOWN until supported by verified device evidence. Do not activate them by guessing.
3. **Legacy profile migration is not implemented.** The CT binary catalog is versioned and CRC-protected; import from legacy JSON requires the exact legacy schema and a tested migration path.
4. **PR-II REQUEST physical behavior is unverified.** The state machine is implemented from the recorded 0x05 → ACK → 0x11 → 15-byte exchange, but its timing and frame semantics must be confirmed against a real PR-II device. Byte 12 remains uninterpreted.
5. **Runtime resource measurements are incomplete for the ScalePrinter composition.** Record current/minimum free Heap, largest free block, APPLICATION stack high-water and relevant CPU/background activity on hardware. Keep these separate from compiler-reported Flash/static RAM.
6. Product management, calculations, barcode generation, template database/import/preview, HPRT TCP transport and printing are later stages. They are deferred by design and must not be mixed into Stage 1 acceptance.

The current native and CI evidence supports the software implementation described above. It does not close physical hardware acceptance.

## 11. Subsequent product, template and printing implementation — 2026-12-01

This section tracks implementation added after the original Stage 1 plan. It does not change the Stage 1 acceptance criteria.

### Implemented in source and covered by native tests

- Product and template catalog readers support legacy root arrays and wrapped catalog objects. Parsing uses fixed-capacity records and a 64-byte read buffer.
- Product catalog records retain name, composition, price per kg and six-digit product code. Template records retain dimensions, ZPL filename and preview filename.
- Catalog upload uses a temporary file, bounded validation and replacement through COMMON file-storage APIs.
- Product/template selection and catalog management are handled through the APPLICATION web-action boundary.
- Individual template deletion preserves unknown JSON fields and root metadata, resets selection when the deleted template was selected, and removes shared assets only after checking remaining references.
- Full template-storage cleanup empties the catalog, clears selection and removes files in the template asset directory. A missing first-boot catalog is supported.
- Product print-command generation includes CP1251 conversion, VMN-13 data, weight, composition, price and calculated sum. Weight text retains the supplied precision; the automatic scale path supplies three decimal places, matching the legacy `String(weightKg, 3)` behavior. Manual input accepts up to four decimal places and normalizes comma to dot for printer output.
- ZPL forms `PRODUCT_NAME.ZPL` and `WORKING.ZPL` are located with a streaming scanner and sent from LittleFS in 64-byte chunks. The two forms and the print command use three separate TCP sessions, matching the legacy v0.8 sequence. Printer port defaults to 9100 and connection timeout is bounded at 1500 ms.
- Native tests cover catalog parsing/repository operations, deletion/cleanup, ZPL form location, bounded printer transport and print-command formatting.

### Latest verified firmware snapshot — CI #494

- Source commit: `4f97905a0a3e1d3959cac126d36a32c9523922a8`.
- CI run: [#494](https://github.com/igor365days/CT-Modular/actions/runs/46618459428); native tests and ESP32-C3 firmware build passed.
- Compiler report: program storage 1,323,957 / 1,966,080 B (67%); global variables 47,656 / 327,680 B (14%).
- OTA application binary: 1,324,112 B. SHA-256: `62e639819c0ff067e08889bc77090dc6608c8cbcf48b5527edf8399adf7235fa`. ZIP SHA-256 and full resource record are in `docs/CT_BUILD_COMPOSITIONS.md`.
- The firmware source/resource figures match CI #493; CI #494 adds test-only changes for transport failure paths.

The firmware is build-verified, not hardware-accepted. TCP success/flush does not prove that the physical printer rendered a label.

### Remaining acceptance work

1. CI #494 closes the compile/native-test verification item. Physical hardware acceptance remains open.
2. Verify actual printer IP/port and the selected HPRT HD600 template on hardware.
3. Verify that the printer accepts both stored forms and prints one correctly encoded label with product name, composition, weight, price, sum and barcode.
4. Native failure-path coverage is implemented and passes in CI #494: partial TCP write, connection failure, flush failure and file read failure. Physical fault injection (including printer power loss) and end-to-end UI verification remain hardware acceptance work.
5. Verify stable-weight auto-print behavior with the actual scale. The legacy `processScaleLine()` prints each accepted non-zero parsed weight; the CT path currently invokes printing for each newly decoded stable result. Confirm this matches the intended operator workflow.
6. Record runtime free/minimum heap, largest free block, APPLICATION stack high-water and CPU/background activity during scale reception and a complete print cycle.

CI/native tests do not replace physical printer or scale acceptance.


### CI #494 transport failure-path verification — 2026-12-01

The native printer-transport suite now explicitly covers short/partial TCP writes, TCP connection failure, flush failure and file-read failure. The tests verify that file/TCP resources are released and that transmission does not continue after a failed stage. CI #494 passed both native tests and the ESP32-C3 firmware build.

This is software fault-path coverage using native mocks. It does not establish behavior during a real printer power loss, network interruption or physical TCP stack failure. The printer transport still uses the legacy-compatible 100 ms delay after flush in each of its three TCP sessions; whether this delay is required should be determined by hardware testing, not removed speculatively.

The manual-print status UI reports completion only after the APPLICATION worker returns the result. This is transport/application completion feedback, not proof that the printer physically produced a readable label.
