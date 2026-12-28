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

Текущая версия приложения — **0.1.0**. Стабильная release-сборка CT 1.1.0 + ScalePrinter 0.1.0 прошла CI для Classic ESP32 и ESP32-C3 и физически проверена пользователем на обеих платах. Состояние публичного Git-тега и GitHub Release проверяйте по live GitHub; release firmware acceptance не означает автоматическую публикацию GitHub Release.

Обычная разработка ведётся в ветке `develop`; `main` содержит проверенное интегрированное состояние. Подробности: [docs/STATUS.md](docs/STATUS.md) и [docs/DEVELOPMENT_HANDOFF.md](docs/DEVELOPMENT_HANDOFF.md).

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
- APPLICATION name and version are taken from `scaleprinter::APPLICATION_NAME` and `scaleprinter::APPLICATION_VERSION` in `applications/scaleprinter/scaleprinter_application.h`; current version is `0.1.0`.
- The workflow verifies that both checkouts resolve to the requested refs, generates the seven `CT_APP_BUILD_*` values in `build-src/`, and retains the original CT build identity/defaults. No CT source or APPLICATION source file is modified by staging.
- Each target gets an `application-build-manifest.json` describing exact CT/Application SHA, refs, app version, branch/PR, build type, run, UTC build time, target and all macro values. It is included in the target firmware artifact and in GitHub Step Summary.
- PR is empty for non-PR events. Local build path does not run the metadata generator or require CI variables, GitHub API, credentials or network; CT defaults remain `APPLICATION not selected` / `standalone`.
- Generator tests validate field limits, 40-char commit format, C literal escaping, empty PR, manifest field parity and compile the generated header against CT defaults. Native CI includes these tests.


## APPLICATION build metadata contract

ScalePrinter supplies the CT-owned compile-time `CT_APP_BUILD_*` values only from the application integration workflow. CT owns and renders the system `/status` page; ScalePrinter does not modify it or create a parallel identity mechanism.

- Contract: https://github.com/igor365days/CT/blob/main/docs/BUILD_METADATA.md. CT PR #18 merged as `1405cfc1d135c4bfc281f1be7341e66b5e9f4db3`; integration checks out that immutable CT SHA by default. An explicit `workflow_dispatch` ref is also supported and is recorded in the manifest.
- APPLICATION name/version are read from `scaleprinter::APPLICATION_NAME` and `scaleprinter::APPLICATION_VERSION` in `applications/scaleprinter/scaleprinter_application.h` (version `0.1.0`). Commit SHA and source branch come from the exact checkout; PR is supplied only for pull-request events and otherwise remains empty.
- The workflow checks that requested CT and ScalePrinter refs resolve to the checked-out full SHAs. It generates the CT build header and per-target manifest only in a staging directory. CT build identity remains in `CT_BUILD_*`; APPLICATION identity remains in `CT_APP_BUILD_*`.
- Each target artifact contains `application-build-manifest.json`, compile output and resource profile. The Step Summary records both full source SHAs, refs, version, branch/PR, build type, run and target.
- Local application build is independent of GitHub Actions and this generator. The unmodified CT defaults retain empty optional APPLICATION metadata and `CT_APP_BUILD_TYPE=standalone`; no GitHub API or network access is needed.
- Generator regression coverage includes all CT length limits, a full 40-character APPLICATION SHA, empty/nonempty PR, C literal escaping for quotes/backslashes/control characters, generated-header compile against CT defaults, and manifest/header field parity.
