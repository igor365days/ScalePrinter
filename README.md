# ScalePrinter — CT Application

ScalePrinter — прикладное приложение экосистемы контроллеров CT: получение веса с электронных весов и печать этикеток.

## Место в экосистеме

1. Аппаратная платформа — контроллер ESP32 и его ресурсы.
2. **CT (COMMON)** — единая общая программная платформа контроллера.
3. **APPLICATION** — прикладной уровень. ScalePrinter — одно из приложений наряду с будущими ScaleServer, TesterRS и другими.

COMMON и CT — одна сущность, а не два разных уровня. CT предоставляет общие системные механизмы и публичные API.

## Назначение

Этот репозиторий содержит прикладную логику ScalePrinter:
- профили и конфигурацию весов;
- протокольные декодеры и парсеры CAS;
- каталог товаров и импорт данных;
- выбор шаблонов этикеток;
- формирование команд печати;
- ZPL и прикладную логику взаимодействия с HPRT;
- веб-интерфейс приложения;
- прикладные тесты и документацию.

Системные службы Wi-Fi, HTTP, владение UART/GPIO, generic TCP, авторизация, OTA и общая диагностика принадлежат CT.

## Зависимость от CT

Текущая firmware composition выбирает одно основное APPLICATION:

`CT (COMMON) + ScalePrinter APPLICATION + HARDWARE PROFILE + BUILD PROFILE`

Это текущее ограничение сборки/runtime, а не запрет на будущее использование нескольких приложений на одном контроллере. Многоприложенческий runtime пока не реализован.

ScalePrinter использует только публичные API CT. Оно не должно самостоятельно создавать HTTP server, управлять физическими GPIO/UART, обращаться к внутреннему хранилищу CT или реализовывать системную авторизацию.

Интеграционная сборка CT + ScalePrinter принадлежит этому репозиторию: workflow [ScalePrinter APPLICATION integration](.github/workflows/application-integration.yml) собирает ESP32-C3 и Classic ESP32, фиксирует полные SHA обеих частей и сохраняет compile-time профиль Flash/Static RAM вместе с firmware artifacts. Для воспроизводимого выпуска CT должен задаваться опубликованным tag или полным commit SHA; ветка `main` используется только для текущей совместимой CI-проверки.

## Исходная точка переноса

Первоначальный снимок перенесён из:
- Repository: `igor365days/CT-Modular`
- Branch: `feature/print-full-product-text-from-9d48cc`
- Source commit: `1cc6022d222b39d77e9a84d1255b3139522e1034`

Это снимок исходников, а не перенос истории Git. История разработки сохранена в CT-Modular; новые изменения приложения выполняются в ScalePrinter.

## Проверенная функциональная основа

Сохранять рабочие механизмы и не переписывать их без конкретной причины. CI/native tests и физическая проверка весов/принтера — разные критерии.

## Актуальное состояние

См. [docs/STATUS.md](docs/STATUS.md). Известные дефекты и ограничения должны браться из актуального статуса, а не предполагаться исправленными.

## APPLICATION build metadata

The generic compile-time contract belongs to CT; ScalePrinter only supplies build inputs to the integration workflow. Contract: https://github.com/igor365days/CT/blob/feature/application-build-identification/docs/BUILD_METADATA.md and CT PR #18: https://github.com/igor365days/CT/pull/18.

- APPLICATION name and version are owned by `scaleprinter::APPLICATION_NAME` and `scaleprinter::APPLICATION_VERSION` in `applications/scaleprinter/scaleprinter_application.h`. Do not maintain a second version constant.
- The integration job checks out the exact CT ref and exact ScalePrinter commit, verifies both resolved SHAs, and records them in the Step Summary and per-target `application-build-manifest.json`.
- CT PR #18 must be selected explicitly until its contract is incorporated into the CT revision used for builds. The workflow default is the full CT PR #18 head SHA; a manual run may supply another compatible immutable ref.
- The workflow generates a staged `ct_build_info.h` plus `ct_app_build_metadata.h` only under `build-src/`. The CT source tree and APPLICATION source tree are not modified. It passes all seven `CT_APP_BUILD_*` values, with an empty PR outside pull-request events.
- The per-target manifest is included in the matching firmware/resource artifact. Its contents describe the checked-out build, not the later branch tip.
- Local ScalePrinter builds do not invoke the metadata generator or require Actions, CI variables, GitHub access, or network services. The unmodified CT defaults retain empty APPLICATION metadata and `CT_APP_BUILD_TYPE=standalone`.
- Generator/test commands: `python3 tools/application_build_metadata.py --defaults-header --header /tmp/ct_build_info.h`, `node tests/native/application_build_metadata_test.js`, and `node tests/native/test_application_build_metadata_contract.js`.


## APPLICATION build metadata contract

ScalePrinter supplies CT's generic compile-time `CT_APP_BUILD_*` inputs through its integration workflow. CT owns the system `/status` page and displays both CT and APPLICATION identity separately. ScalePrinter does not create or alter that page and adds no runtime identity mechanism.

- Contract: https://github.com/igor365days/CT/blob/main/docs/BUILD_METADATA.md. CT PR #18 has been merged as `1405cfc1d135c4bfc281f1be7341e66b5e9f4db3`; the integration default pins that exact CT merge commit until a compatible release tag is selected.
- APPLICATION name and version are taken from `scaleprinter::APPLICATION_NAME` and `scaleprinter::APPLICATION_VERSION` in `applications/scaleprinter/scaleprinter_application.h`; current version is `0.1.0-dev`.
- The workflow verifies that both checkouts resolve to the requested refs, generates the seven `CT_APP_BUILD_*` values in `build-src/`, and retains the original CT build identity/defaults. No CT source or APPLICATION source file is modified by staging.
- Each target gets an `application-build-manifest.json` describing exact CT/Application SHA, refs, app version, branch/PR, build type, run, UTC build time, target and all macro values. It is included in the target firmware artifact and in GitHub Step Summary.
- PR is empty for non-PR events. Local build path does not run the metadata generator or require CI variables, GitHub API, credentials or network; CT defaults remain `APPLICATION not selected` / `standalone`.
- Generator tests validate field limits, 40-char commit format, C literal escaping, empty PR, manifest field parity and compile the generated header against CT defaults. Native CI includes these tests.
