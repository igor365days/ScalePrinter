# ScalePrinter implementation basis

## Source precedence

The implementation preserves the behavior of the supplied legacy
`Common_v0_33_BLE_ScalePrinter_v0_8.ino` where it contains an explicit,
working protocol path. The protocol registry and parser reference remain
separate evidence sources; differences are not silently merged.

## CAS PR-II

### STABLE

Legacy ScalePrinter v0.8 explicitly documents a complete message as three
CR/LF-terminated lines. The middle line contains the weight. The implementation
must retain a rolling three-line window and resynchronize by retaining the
last two lines after an invalid group.

The parser reference separately describes extracting a value from a line up
to `kg`. That extraction rule is still used on the middle line; it does not
replace the three-line message framing documented in the legacy application.

### REQUEST

The protocol registry v0.2 records the observed transaction:

1. Controller sends `0x05`.
2. Scale replies `0x06`.
3. Controller sends `0x11`.
4. Scale returns a 15-byte frame.

The observed frame contains `01 02`, status `S` or `U`, textual weight,
`kg`, one currently unknown byte, then `03 04`. The unknown byte must remain
uninterpreted. Captured intervals are observations, not guaranteed protocol
timings. The implementation must use a bounded non-blocking state machine;
it must not copy the legacy blocking waits and delays into the COMMON worker.

The registry marks PR-II STABLE as not investigated in v0.2. The legacy v0.8
application nevertheless contains the three-line STABLE implementation.
Both facts are retained: this code path is a legacy implementation, not a
claim that the registry experimentally validated the mode.

## Other CAS models

The parser reference specifies:

- DB-H: a CR/LF line containing `Weight :`, a decimal value and `kg`.
- DBII-E: a separate parser and profile, despite the same documented line
  structure as DB-H.
- HDI: a line with a decimal value followed by `kg`; the reference does not
  establish its serial framing/mode in the captured log.
- SW: a line with a decimal value followed by `kg`; it remains a separate
  parser/profile from HDI.

The parser reference gives a general CAS serial default of 9600, 8N1,
no flow control. Model-specific exceptions must override this only when
supported by evidence.

## Current code boundary

- `scale_weight_parser.h`: allocation-free text and PR-II request-frame parsers.
- `scale_profile_catalog.h`: fixed catalog of known models and evidence-backed
  defaults.
- `scale_application_config.h`: fixed-size runtime configuration and
  validation.
- `scale_stream_decoder.h`: fixed-buffer streaming/framing and decoded result.
- `scaleprinter_application.h`: bounded COMMON UART consumption and application
  state; no direct `Serial1`, GPIO, or network access.

## Known incomplete functionality

- Profile configuration is currently RAM-only; NVS persistence is not yet
  exposed through a public COMMON API.
- PR-II REQUEST frame decoding exists, but the non-blocking 0x05/0x06/0x11
  transaction state machine is not yet integrated.
- The web UI currently displays diagnostics; profile editing and save routes
  require a generic COMMON-owned application web-route/request API.
- Product/template storage and printer TCP transport are not yet integrated.
- No new firmware artifact is accepted until CI completes successfully.
