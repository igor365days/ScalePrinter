# ScalePrinter — CT Application

ScalePrinter — прикладное приложение экосистемы контроллеров CT: получение веса с электронных весов и печать этикеток.

## Место в экосистеме

1. Аппаратная платформа — контроллер ESP32 и его ресурсы.
2. **CT (COMMON)** — единая общая программная платформа контроллера.
3. **APPLICATION** — прикладной уровень. ScalePrinter — одно из приложений наряду с будущими ScaleServer, TesterRS и другими.

COMMON и CT — одна сущность. CT предоставляет общие системные механизмы и публичные API.

## Назначение

Репозиторий содержит прикладную логику ScalePrinter: профили и протоколы весов, каталог товаров и импорт, шаблоны этикеток, команды печати/ZPL, взаимодействие с HPRT, пользовательский интерфейс, тесты и документацию.

Системные службы Wi-Fi, HTTP, авторизация, владение физическими GPIO/UART, generic TCP, OTA и общая диагностика принадлежат CT.

## Сборка и зависимость от CT

Текущая firmware composition выбирает одно основное APPLICATION:

`CT (COMMON) + ScalePrinter APPLICATION + HARDWARE PROFILE + BUILD PROFILE`

Многоприложенческий runtime пока не реализован. ScalePrinter использует публичные API CT и не создаёт собственные системные службы.

Интеграционная сборка CT + ScalePrinter принадлежит этому репозиторию: [application-integration.yml](.github/workflows/application-integration.yml). Workflow собирает Classic ESP32 и ESP32-C3, фиксирует полные SHA обеих частей и формирует manifest и комплект прошивок. Для воспроизводимой сборки CT задаётся immutable commit SHA; фактический pin находится в workflow и `docs/STATUS.md`.

## Текущий статус

- Версия приложения: **0.1.0**.
- Принятый CT baseline для проверенной release-прошивки: **1.1.0**.
- Release-сборка прошла Native tests и интеграционные сборки для Classic ESP32 и ESP32-C3.
- Пользователь физически проверил release-прошивки на обеих платах.
- Локализация EN / UK / RU и переключение режимов весов физически проверены на обеих платах.
- `main` — авторитетное текущее состояние разработки и обязательная отправная точка для новых задач. Feature/fix-ветки создаются от live `main`. `develop` — вторичная синхронизированная ветка, не используемая как default starting point.
- Release firmware acceptance не означает автоматического создания Git-тега или публичного GitHub Release. Их наличие проверяется отдельно по live GitHub.

Актуальные сведения о HEAD, CI, принятых прошивках, контрольных суммах и открытых вопросах находятся в [docs/STATUS.md](docs/STATUS.md). Порядок продолжения разработки — в [docs/DEVELOPMENT_HANDOFF.md](docs/DEVELOPMENT_HANDOFF.md).

## APPLICATION build metadata

ScalePrinter передаёт CT значения `CT_APP_BUILD_*` только через интеграционный workflow. CT владеет системной страницей `/status`; ScalePrinter не создаёт параллельный механизм идентификации.

- Контракт: [CT BUILD_METADATA.md](https://github.com/igor365days/CT/blob/main/docs/BUILD_METADATA.md).
- Имя и версия приложения берутся из `scaleprinter::APPLICATION_NAME` и `scaleprinter::APPLICATION_VERSION` в `applications/scaleprinter/scaleprinter_application.h`.
- Workflow проверяет точные SHA CT и ScalePrinter, формирует build header и per-target manifest во временной staging-директории.
- Manifest фиксирует исходные SHA, refs, версию приложения, тип сборки, run и target.
- Локальная сборка приложения не зависит от GitHub Actions или генератора метаданных.
- Подробный контракт и проверки находятся в workflow и `tests/native/`.
