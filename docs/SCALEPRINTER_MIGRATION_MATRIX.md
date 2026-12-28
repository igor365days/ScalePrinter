# ScalePrinter APPLICATION — migration matrix (HISTORICAL)

> This matrix documents the earlier CT APPLICATION migration phase. It is retained as historical design/implementation context; its dated branches, baselines, and planned work are not current status. The migration is complete. Use `docs/STATUS.md` for current accepted behavior and open work.


> Architecture correction (2026-11-19): CT is the reusable platform. The checked-in CT binding is an inert stub; ScalePrinter is selected only by the CT + ScalePrinter build composition. Earlier sections describing ScalePrinter as already connected to the base CT sketch are superseded by `docs/CT_BUILD_COMPOSITIONS.md`.

Date: 2026-11-19  
Source branch: `feature/on-demand-memory-report`  
CT baseline: `b4b953e6607e1a273ae519ac55a7604ed217d20a`  
Historical behavior source: `Common_v0_33_BLE_ScalePrinter_v0_8.ino` (uploaded reference; unchanged)

## 1. Current CT boundary audit

The active transition source is the reusable CT platform at `projects/ct_transition_v0_1/ct_transition_v0_1.ino`. COMMON owns the APPLICATION worker and invokes one selected binding through `ct_application_binding.h`. The checked-in binding at `projects/ct_transition_v0_1/ct_application_binding.h` is an inert standalone stub. ScalePrinter callbacks live in `applications/scaleprinter/ct_application_binding.h` and are staged only for the CT + ScalePrinter composition. The ScalePrinter raw-UART implementation is therefore not part of standalone CT.

COMMON declares the application-facing lifecycle contract; the selected binding supplies its implementations:

- Lifecycle callbacks: `appLoadConfig()`, `appSaveConfig()`, `appResetConfig()`, `appFactoryReset()`, `appSetup()`, `appLoop()`, `appStop()`, `appWebPage()`.
- COMMON accessors: `commonGetDeviceId()`, `commonGetSerialNumber()`, `commonGetDeviceName()`, `commonGetLanguage()`, `commonWiFiConnected()`, `commonGetIPAddress()`.
- Optional header label: `commonSetAppHeaderInfo()`.
- Lifecycle reporting/control: `commonReportApplicationState()`, `commonRequestApplicationStop()`, `commonRequestApplicationRestart()`.

The lifecycle callbacks run in the COMMON-managed APPLICATION task. COMMON invokes `appLoadConfig()` during startup before starting the network, then starts the APPLICATION worker after the common web server is available. COMMON owns the one `WebServer` instance and currently calls `appWebPage()` from its `/application` handler. `appResetConfig()` and `appFactoryReset()` are invoked by the corresponding COMMON reset flows. `appSaveConfig()` is declared but has no COMMON call site in this transition source; application settings changes must therefore explicitly persist through an approved API.

**Current API boundary:** the active transition source includes a COMMON-owned logical UART service (`ct_uart_service.h`) and exposes its acquire/available/read/write/release functions to APPLICATION. The old reference `docs/architecture/COMMON_API_v0.1.md` is not present at that path on this branch. Generic TCP client transport, APPLICATION-owned file storage and additional route registration are not established by the current implementation. Do not treat direct access to `Serial1`, `server`, `LittleFS`, or the global `appNVS` object as a supported APPLICATION API.

## 2. Feature migration matrix

| ScalePrinter capability | APPLICATION responsibility | Required COMMON public service | Current availability | Migration decision / evidence |
|---|---|---|---|---|
| Application lifecycle and status | ScalePrinter initialization, runtime status, degraded/error state | Lifecycle callbacks and reporting | Implemented and used by raw-UART APPLICATION | Use existing lifecycle; no second task. Report RUNNING/FAULTED through the existing lifecycle boundary. |
| Scale model profiles | Model IDs, serial settings, mode, parser selection | APP-scoped persistent storage | Missing public storage API; historical source uses LittleFS directly | Keep schema and validation in APPLICATION. Persist only via a documented APP_ID storage service once available. |
| UART receive/configuration | Scale-specific serial configuration and frame parsing | Logical UART acquisition/release, configured serial handle, bounded RX access | Implemented for UART1 on ESP32-C3 | COMMON owns physical UART1 and pins. ScalePrinter acquires 9600 8N1 and receives via the public handle API; no direct `Serial1` access. Physical scale stream still requires confirmation. |
| CAS line parsers | PR-II, DB-H, DBII-E, HDI, SW parsing | None beyond UART bytes | Extracted as allocation-free APPLICATION module; not connected to live UART | Keep parsers hardware-independent and model-specific. Connect only after raw hardware stream/profile verification. |
| PR-II stable 3-line framing | PR-II stream grouping and resynchronization | UART byte stream | Application-only | Preserve rolling 3-line grouping; only middle line is parsed as documented. |
| PR-II request mode | 0x05/ACK 0x06 then 0x11/frame, timeout and status handling | UART read/write with bounded timeout/yield semantics | UART byte write API exists; request transaction not integrated | Keep request protocol in APPLICATION. Implement bounded state-machine steps in the existing APPLICATION worker; do not block the COMMON web loop. |
| Stable/non-zero acceptance | Stable decision, zero rejection, duplicate/event policy | None | Application-only | Preserve stable + non-zero gate; request-mode S/U status interpretation remains protocol-specific. |
| Product data and calculations | Product selection, price/kg, sum, product code | APP-scoped storage | Missing public storage API | Keep all product rules and schemas in APPLICATION. Avoid duplicate in-memory copies; retain bounded record counts unless requirements change. |
| VMN-13 / EAN-13 | Product-code and weight encoding/check digit | None | Historical implementation exists; vectors not yet independently verified | Port only after extracting exact test vectors and verifying the current algorithm. No silent formula changes. |
| Label templates | Template metadata, upload/select/delete/preview and template data | APP-scoped file storage; streaming upload/download | Missing public storage API | APPLICATION owns file format and template selection. Storage API must support bounded streaming; avoid loading multiple full template copies. |
| HPRT/ZPL | Form extraction, FN1–FN6 data, CP1251 conversion, ZPL generation | Generic TCP client transport | Missing | Keep all ZPL and printer behavior in APPLICATION. Preserve three separate TCP sessions exactly. |
| Web UI and routes | Product/template/scale settings pages and handlers | Authenticated route registration on COMMON's single server; common response/request context | Missing public route API | Do not use `server.on()`, `server.send()`, or COMMON auth internals directly. Add only a generic route registration contract if confirmed absent from the canonical API. |
| Authentication | No application-owned authentication | COMMON authorization context / authenticated route policy | COMMON owns authentication; route integration API missing | Never duplicate login/session/security logic in ScalePrinter. |
| Factory reset | Clear ScalePrinter-owned settings/data | COMMON invokes application reset callbacks and provides APP storage clear | Callback exists; storage API missing | Keep application-specific reset logic in APPLICATION; preserve COMMON identity and system data. |
| Diagnostics/resource report | ScalePrinter-specific status only | COMMON on-demand memory/status diagnostics | Implemented and accepted | Reuse existing COMMON Status report; no application sampler/history/task. |

## 3. Historical implementation details to preserve

### Scale input
- Hardware target: ESP32-C3 SuperMini.
- MAX3232 TXD -> GPIO4 (UART RX); MAX3232 RXD -> GPIO3 (UART TX).
- Do not change pin assignment without a hardware reason and explicit agreement.
- CAS model profiles: PR-II, DB-H, DBII-E, HDI, SW.
- Do not merge model parsers because two models currently share a textual format.
- PR-II stable stream uses a rolling three-line group; the middle line is the weight line.
- PR-II request mode uses the observed transaction 0x05 -> ACK 0x06, then 0x11 -> 15-byte frame. Preserve unknown status/trailing fields as unknown.
- Reject zero weight before automatic print.

### Printer
- HPRT HD600, Ethernet TCP port 9100, ZPL-II.
- Preserve UTF-8 -> CP1251 conversion for the proven printer configuration.
- Preserve the separate TCP session sequence:
  1. store `PRODUCT_NAME.ZPL`, close;
  2. store `WORKING.ZPL`, close;
  3. invoke forms and send FN1...FN6, close.
- Never combine the three transfers into one session.
- FN1 product name; FN2 weight; FN3 composition; FN4 price; FN5 sum; FN6 barcode.
- Preserve `^PW464`, `^LL480`, `^CI33`, and multiline `^TBN` geometry from the printer reference.

## 4. Implementation stages

| Stage | Scope | Acceptance |
|---|---|---|
| 0 — source audit | This matrix; identify actual API gaps; keep historical source untouched | Matrix reviewed against active branch and historical source |
| 1 — parser extraction | Bounded, pure APPLICATION parser module; native tests for each parser and malformed input | Implemented; parser runner passes in recorded CI run #54; no Arduino/COMMON dependency |
| 2 — minimal public resource APIs | UART service is implemented. Add generic APP file storage, TCP transport and route registration only when their application stages require them and canonical API audit confirms the gap | UART API documented and compile-tested; remaining services are explicitly deferred |
| 3 — raw UART hardware acceptance | Verify ScalePrinter lifecycle + UART lease + byte reception with the actual scale and MAX3232 | ESP32-C3 firmware compile passes in recorded CI run #55; physical UART test remains pending |
| 4 — parser integration | Connect selected parser/framing logic and stable non-zero acceptance to the confirmed live stream | Native parser tests plus physical protocol vectors; no printer/product UI yet |
| 5 — printer slice | Generic TCP transport + exact three-session HPRT sequence | Native ZPL/encoding checks, build, then physical HD600 test |
| 6 — data/UI | APP storage, product/template management, route/page registration | Bounded upload/storage tests; authenticated UI through COMMON |
| 7 — integration/resource baseline | Full application, supported build targets | Flash/static RAM build measurements; runtime heap/largest block/stack snapshot; hardware acceptance recorded separately |

## 5. Resource constraints for this migration

- No additional APPLICATION task: use the existing COMMON-managed worker.
- No second HTTP server or independent authentication.
- No direct APPLICATION ownership of physical UART/GPIO.
- No unbounded line, template, product, upload or TCP buffers.
- No periodic polling task or diagnostic history.
- No template duplication in RAM; stream files and TCP data in bounded chunks where practical.
- No frequent NVS/Flash writes; persist on actual configuration changes.
- Measure Flash, static RAM, heap, largest free block and task stack after meaningful integration steps.

## 6. Current blockers and next acceptance gate

The generic COMMON logical UART service and the separate ScalePrinter raw-receive slice are implemented. Both standalone CT and CT + ScalePrinter build compositions are now defined in CI. The immediate application gate remains physical verification on the ESP32-C3 with the actual scale and MAX3232 adapter: confirm the scale model, serial settings, wiring and received byte stream on `/application`. No physical test is recorded yet.

Do not integrate model-specific parsing into the live receive path until the raw bytes and device profile are confirmed. The parser module and native tests exist independently and do not yet consume live UART data.

Separate future COMMON API gaps remain for generic TCP transport, APPLICATION file storage and any additional authenticated route registration. They are not blockers for the raw UART hardware check and must be designed only when the corresponding application stage is reached. Never replace these APIs with direct APPLICATION access to COMMON globals or hardware.


## 7. Verified implementation progress

### Stage 1 — parser extraction (2026-11-19)

Added:
- `applications/scaleprinter/scale_weight_parser.h` — allocation-free C++11 parser functions using bounded input spans, including the binary CAS PR-II request frame;
- `tests/native/scaleprinter_weight_parser_test.cpp` — native test vectors for all five line parsers, PR-II stable/unstable request frames, and malformed inputs.

Validation performed locally with:

```sh
g++ -std=c++11 -Wall -Wextra -Werror -pedantic \
  tests/native/scaleprinter_weight_parser_test.cpp \
  -o /tmp/scaleprinter_parser_test
/tmp/scaleprinter_parser_test
```

Result: `ScalePrinter parser tests: PASS` (including request-frame status `S`/`U`, decimal comma, invalid terminator and wrong frame length).

The parser module remains independent of the live CT UART receive path. It is not yet called by ScalePrinter APPLICATION; that separation is deliberate until the physical byte stream and scale profile are confirmed. APPLICATION must continue to access UART only through COMMON's logical handle API.

## 8. Historical parser source verification — 2026-11-19

The parser extraction was checked against the actual uploaded historical source
`Common_v0_33_BLE_ScalePrinter_v0_8.ino`, not only against the migration notes.

Verified source behavior:

- Text-line decimal parsing trims ASCII whitespace, accepts digits, one decimal
  point and an optional leading minus; it requires at least one digit.
- PR-II, HDI and SW text parsers take the text before the first `kg` marker.
- DB-H and DBII-E independently search for the exact `Weight :` marker, then
  parse the value up to `kg`. Their current grammar is similar, but the model
  entry points remain separate.
- PR-II request mode expects a 15-byte frame:
  `01 02`, status `S` or `U`, seven printable number bytes, `kg`, one
  additional byte whose meaning is not established, then `03 04`.
- In request mode the historical parser accepts digits and one decimal
  separator (comma is normalized to dot), but does not accept a minus sign.
- The additional byte at frame offset 12 remains uninterpreted. No semantic
  meaning is assigned to it.
- Request-mode parsing reports both stable and unstable frames. Automatic
  label processing is started only for status `S` and weight greater than zero.

The extracted request-frame parser was corrected to reject signed request-mode
values while retaining the historical signed-decimal grammar for text lines.
Tests now include this negative-frame rejection and null/length/boundary checks.

The request-mode receive transaction itself (timeouts, ACK wait, byte framing)
has not yet been migrated. It remains application protocol logic and must be
implemented on top of a COMMON-owned logical UART service, not by direct
APPLICATION access to `Serial1`.

Validation status: source comparison completed. The focused PR-II request-frame
logic was compiled and exercised in a local C++11 test with
`-Wall -Wextra -Werror -pedantic`; stable, unstable/comma, signed-value rejection,
null pointer and invalid-length cases passed. The committed parser test runner is included in CT transition runtime CI; workflow run #54 passed for the recorded source baseline.

## 9. COMMON logical UART service — first implementation stage

Implemented in the active transition source:

- Public logical resource: `CommonUartPort::UART1`.
- Ownership operations: `commonUartAcquire()` and `commonUartRelease()`.
- Data operations: `commonUartAvailable()`, `commonUartRead()` and `commonUartWrite()`.
- Handle contains a port identifier and 32-bit generation counter; stale/released handles are rejected.
- No heap allocation, temporary data buffer, FreeRTOS task, timer or polling loop is added by the service.
- COMMON selects the physical RX/TX pins through `ct_hardware_profile.h`.
- ESP32-C3 profile maps UART1 RX to GPIO4 and TX to GPIO3, matching the physical ESP32-C3-to-MAX3232 board wiring confirmed by the user.
- Other targets currently report UART1 unsupported until their hardware-profile pin mapping is explicitly defined. No pin assumptions are made for classic ESP32.
- The service uses the Arduino core's existing `Serial1` object and is included by the active CT transition sketch.

API behavior:
- Acquire fails for an unsupported port, zero baud rate, or an already allocated UART1.
- Read returns a byte value 0..255, -1 when no byte is ready, and -2 for an invalid handle.
- Write returns the number of bytes accepted by the UART driver; zero indicates invalid handle/input or zero-length write.
- Release flushes pending TX data, ends UART1 and invalidates the caller's handle.
- Calls are task-context only; they are not ISR-safe.

Validation status:
- Source-level integration completed in the active CT transition sketch.
- A local C++11 mock-HardwareSerial compile/run passed with `-Wall -Wextra -Werror -pedantic`; it exercised acquire, exclusive allocation, configured baud/pins, byte availability/read, write, release and stale-handle rejection. This is a host mock test, not an ESP32 Arduino-core build.
- The committed native UART service/application test runner is included in the CT transition runtime CI workflow; workflow run #54 passed for the recorded source baseline.
- Compile workflow #55 passed for classic ESP32 and ESP32-C3. These results are recorded for the corresponding source revision, not as a claim of physical UART validation.
- No physical UART/scale test has been performed.
- The software UART integration is complete. Next acceptance step is physical raw-byte verification on ESP32-C3; parser integration remains gated on that result.

## 10. ScalePrinter UART application vertical slice — implementation checkpoint

Added `applications/scaleprinter/scaleprinter_application.h` and connected the
existing APPLICATION callbacks in the active CT transition sketch.

Current behavior:

- `appSetup()` requests COMMON logical UART1 at 9600 baud, 8N1.
- On success, APPLICATION reports `RUNNING` through the existing lifecycle API.
- On acquisition failure, it reports `FAULTED` with application error 2001.
- `appLoop()` reads through `commonUartAvailable()` / `commonUartRead()` only.
- Each loop invocation consumes at most 64 bytes, preserving bounded work and
  the existing COMMON heartbeat contract.
- APPLICATION retains a received-byte counter, last-byte value and fixed 16-byte rolling diagnostic sample; it does not accumulate an unbounded serial stream or allocate a receive buffer.
- A read/handle failure reports `FAULTED` once (error 2002).
- `appStop()` releases the logical UART through COMMON.
- The existing APPLICATION web page now shows allocation state, received byte
  count and last byte for on-demand inspection.
- Restart resets the receive counters and fault latch.

The UART handle generation counter was widened to 32 bits to avoid stale-handle
reuse after only 255 acquire/release cycles.

Added native test source and runner:
- `tests/native/scaleprinter_uart_application_test.cpp`
- `tests/native/run_scaleprinter_uart_application_tests.sh`

The test checks successful/exclusive allocation, bounded FIFO reception,
received-byte accounting, last-byte capture, 16-byte ring wrap and release.
The committed runner is part of the CT transition runtime CI workflow; run #54
passed for the recorded source baseline.

Validation limits:
- CI compile workflow #55 passed for ESP32-C3 and classic ESP32 on the recorded source baseline.
- No physical scale/RS-232 test has been performed.
- No scale model parser or PR-II request transaction is integrated yet.
- This is only the raw UART application vertical slice; TCP and printer work
  remain deferred.

## 11. Raw UART diagnostic sample — 2026-11-19

The UART receive stage now retains a fixed 16-byte rolling sample in APPLICATION
state. The sample is displayed oldest-to-newest on the existing APPLICATION
page, alongside the total received-byte counter and last byte. It is bounded,
does not allocate heap memory, and overwrites old bytes on wrap; it is a
diagnostic window, not a protocol/frame buffer.

Historical source review of `Common_v0_33_BLE_ScalePrinter_v0_8.ino` confirms
the CAS defaults and PR-II profile use 9600 baud, 8 data bits, no parity,
1 stop bit, no flow control. The active CT bring-up currently uses 9600 8N1
for this raw-reception stage. Other profiles (notably HDI) do not have enough
serial defaults in that source excerpt to infer their settings.

Native test now verifies 70 sequential bytes, ring wrap, last-byte value and
the retained 16-byte window. The corresponding runtime CI run #54 passed for
the recorded source baseline.

Physical verification is still required to confirm the actual scale model,
serial parameters, MAX3232 wiring and live byte stream. Do not integrate
model-specific parsing until that check is complete.

## 12. Build identity and APPLICATION navigation

The COMMON web header already supports an optional APPLICATION navigation link
through `commonSetAppHeaderInfo()`. ScalePrinter now sets that label during
`appSetup()` to `ScalePrinter v0.1.0-dev`, making the existing
`/application` diagnostics page reachable from the COMMON home page.

The page heading identifies the application as ScalePrinter and displays
version `0.1.0-dev`. The active firmware header identifies the platform as
COMMON v0.42 WIFI and the selected application as ScalePrinter v0.1.0-dev.

This is the initial development version for the CT migration/UART bring-up,
not a claim that the full printer application is complete. The firmware is a
single combined image: one COMMON platform plus one selected APPLICATION.

## 13. Firmware identity displayed in the COMMON web header

The shared header now displays a compact build identity on every COMMON page:

- COMMON firmware version (`FIRMWARE_VERSION`, currently 0.42-CT-TRANSITION-0.1);
- APPLICATION identity in the header/navigation link (`ScalePrinter v0.1.0-dev`
  plus the current development stage);
- build stage (`UART raw receive`);
- source branch;
- short Git commit SHA;
- GitHub Actions run number.

`projects/ct_transition_v0_1/ct_build_info.h` provides safe defaults for
manual/local Arduino IDE builds (`local` / `manual`). Both CI build workflows
replace the staged copy with metadata from the exact workflow source revision.
The SHA therefore identifies the source commit used for that CI firmware build,
not the later commit that may update documentation or workflow metadata.

The APPLICATION version is a deliberate development version, not an automatic
commit counter. Increment it only when the application interface/behavior
version changes; use the commit SHA to identify every exact source snapshot.

## 14. Build identity placement in web UI

The COMMON header remains compact: it shows the COMMON firmware version and
the selected APPLICATION navigation label only. Detailed build provenance is
shown in the existing authenticated `Состояние контроллера` page, in a
dedicated `Идентификация сборки` section alongside the existing platform,
memory, Flash and network diagnostics.

The section displays development stage, source branch, short commit SHA,
GitHub Actions build number and APPLICATION version. This avoids adding
persistent header height or repeating long Git metadata on every page.


## 15. CI resource baseline — build 55 / runtime 54

GitHub Actions completed successfully for source commit `bbe512f`:
- Test CT transition runtime #54 — success (native lifecycle/runtime, COMMON UART,
  ScalePrinter UART application and parser runners).
- Compile CT platform #55 — success (classic ESP32 and ESP32-C3).

Compiler-reported resource baseline for the current combined COMMON +
ScalePrinter UART bring-up firmware:

| Target | Flash used | Flash limit | Static/dynamic globals | RAM limit |
|---|---:|---:|---:|---:|
| ESP32-C3 Super Mini | 1,417,975 B (72%) | 1,966,080 B | 47,096 B (14%) | 327,680 B |
| Classic ESP32 Dev Module | 1,356,408 B (68%) | 1,966,080 B | 59,892 B (18%) | 327,680 B |

These are compiler build figures, not runtime heap measurements. They do not
measure largest free block, task stack high-water marks under real load, CPU
utilization or UART traffic. Runtime memory diagnostics remain available on
the controller Status page. Record a new comparable baseline after material
COMMON/APPLICATION changes and compare per target; do not compare different
board targets as if their memory layouts were identical.


## 12. CT / APPLICATION composition correction — 2026-11-19

The previous implementation accidentally placed ScalePrinter callbacks in the CT sketch and copied ScalePrinter headers into every firmware staging directory. This made the former firmware compile workflows CT + ScalePrinter builds, not standalone CT builds.

Corrected source layout:

- `projects/ct_transition_v0_1/ct_application_binding.h` — standalone CT stub;
- `applications/scaleprinter/ct_application_binding.h` — ScalePrinter callback implementation;
- `applications/scaleprinter/scaleprinter_application.h` — ScalePrinter UART consumer;
- `ct_transition_v0_1.ino` includes only the selected binding header and no longer includes ScalePrinter directly.

CI now stages either the CT stub or the ScalePrinter binding at the same temporary include path. The ScalePrinter header is staged only for the ScalePrinter composition. Both workflows cover classic ESP32 and ESP32-C3; the runtime workflow also runs native tests.

This is a build-composition correction, not physical acceptance. Compile workflows must pass before claiming firmware build validation. UART reception on real scales remains pending.
