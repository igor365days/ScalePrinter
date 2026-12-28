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

The generic build-identity contract belongs to CT. ScalePrinter supplies the APPLICATION identity and immutable source/build inputs through its integration workflow. CT owns the system `/status` page; ScalePrinter must not create a parallel identity page or runtime identity mechanism.

- Contract: [CT BUILD_METADATA.md](https://github.com/igor365days/CT/blob/main/docs/BUILD_METADATA.md).
- APPLICATION name and version come from `scaleprinter::APPLICATION_NAME` and `scaleprinter::APPLICATION_VERSION` in `applications/scaleprinter/scaleprinter_application.h`. Do not maintain a second version constant.
- The integration workflow checks out exact CT and ScalePrinter revisions, verifies their full SHAs, and generates build metadata only in the staging directory under `build-src/`.
- The per-target manifest records exact source SHAs, refs, APPLICATION version, branch/PR context, build type, workflow run, build time, target and metadata values. It is packaged with the matching firmware artifact.
- PR metadata is populated only for pull-request events; it is empty for other event types.
- Local application builds do not require GitHub Actions, credentials, network access or this metadata generator. CT's standalone defaults remain valid.
- Generator tests: `python3 tools/application_build_metadata.py --defaults-header --header /tmp/ct_build_info.h`, `node tests/native/application_build_metadata_test.js`, and `node tests/native/test_application_build_metadata_contract.js`.
