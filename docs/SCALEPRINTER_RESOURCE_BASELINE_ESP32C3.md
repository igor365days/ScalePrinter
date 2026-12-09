# ScalePrinter ESP32-C3 resource baseline

## Baseline revision

- Repository: `igor365days/CT-Modular`
- Branch: `feature/on-demand-memory-report`
- Source revision: `2e049693b5ced81f9af61ee6ced370f6acbf2b5a`
- GitHub Actions run: [#382](https://github.com/igor365days/CT-Modular/actions/runs/45852830772)
- Target: `esp32:esp32:esp32c3`
- ESP32 Arduino core: `3.3.12`
- Build: CT + ScalePrinter, BLE disabled
- Partition scheme: `min_spiffs`

## Compile-time resource report

| Metric | Baseline |
|---|---:|
| Program storage used | 1,282,271 bytes |
| Program storage maximum | 1,966,080 bytes |
| Program storage remaining | 683,809 bytes |
| Program storage used | 65% |
| Static/global RAM used | 45,568 bytes |
| Dynamic RAM maximum reported by linker | 327,680 bytes |
| RAM remaining after static allocation | 282,112 bytes |
| Static RAM used | 13% |

Build output files:

| File | Size |
|---|---:|
| `ct_transition_v0_1.ino.bin` | 1,282,416 bytes |
| `ct_transition_v0_1.ino.bootloader.bin` | 19,536 bytes |
| `ct_transition_v0_1.ino.partitions.bin` | 3,072 bytes |
| `ct_transition_v0_1.ino.merged.bin` | 4,194,304 bytes |
| `ct_transition_v0_1.ino.elf` | 15,618,184 bytes |
| `ct_transition_v0_1.ino.map` | 12,264,915 bytes |

Artifact: [ct-scaleprinter-esp32-c3-no-ble](https://github.com/igor365days/CT-Modular/actions/runs/45852830772/artifacts/15133969320)

Artifact ZIP size: 7,765,129 bytes. SHA-256:
`3da732a5f091c10b1d7b4768572e7a06e33f001a051c16806140f35006ec806b`.

## Interpretation and limitations

- Program storage and static RAM values are compile-time figures from Arduino CLI.
- The reported RAM remainder is not a runtime free-heap measurement.
- This baseline does not measure heap fragmentation, largest free block, task stack high-water marks, CPU load, or runtime network buffers.
- The 4 MiB merged image is the flash-layout image; it must not be confused with the application `.bin` size.
- Compare later builds against the same board target, core version, partition scheme, and build options.
- Runtime heap/stack measurements require a physical controller or a suitable runtime test environment.

## Acceptance reference

The first verified compile baseline has approximately 35% program-storage headroom and 87% RAM headroom after static allocation. Changes that materially increase either value must be explained by required functionality and measured against this baseline.
