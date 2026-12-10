# ScalePrinter — текущий статус

Дата актуализации: 2026-12-10. GitHub — источник истины.

## Репозиторий

- Repository: `igor365days/ScalePrinter`
- Default branch: `main`
- Текущий main SHA: `168acd2f640ce86c2edde604a679861f81f68158`
- PR #1 — архитектурные инструкции и документация — merged.
- PR #2 — перенос HTTP routes/handlers в APPLICATION — merged.
- Открытых PR и Issues на момент актуализации не было.
- Актуальная рабочая ветка текущей итерации: `chore/align-scalepinter-with-ct-platform`.
- Issue #3: [Bring ScalePrinter repository and build lifecycle in line with CT platform](https://github.com/igor365days/ScalePrinter/issues/3).

Предыдущая версия этого файла ошибочно описывала старый main SHA `6d943ebe...`, незавершённые PR #1/#2 и отсутствие слияний. Эти сведения устарели и заменены фактическим состоянием GitHub.

## Положение в экосистеме

ScalePrinter — APPLICATION. Репозиторий содержит только прикладную реализацию:
- профили, конфигурацию и протоколы весов;
- парсеры CAS и stream decoder;
- каталог товаров и импорт;
- шаблоны этикеток;
- формирование команд печати, ZPL и взаимодействие с HPRT;
- прикладные страницы, маршруты и обработчики;
- прикладные native tests.

CT owns lifecycle, Wi-Fi, HTTP server, authentication/session validation, physical UART/GPIO, generic TCP, storage services, OTA and system diagnostics through public APIs. ScalePrinter не должен копировать CT, напрямую обращаться к его внутренним объектам или создавать параллельные системные службы.

Общая модель: [CT Ecosystem Operating Model](https://github.com/igor365days/CT/blob/main/docs/ECOSYSTEM_OPERATING_MODEL.md).

## Архитектурная граница, реализованная в main

- ScalePrinter регистрирует прикладные маршруты через статический `appRegisterWebRoutes()`.
- WebServer и session internals остаются внутри CT.
- Маршруты используют CT-owned protected helpers.
- Upload context values (`PRODUCTS`, `TEMPLATES`) определяются приложением; CT передаёт непрозрачный контекст.
- Snapshot веса и синхронизация worker-to-HTTP принадлежат ScalePrinter.
- Большие ответы и загрузки обрабатываются bounded chunks.
- Каталожные форматы и browser-facing HTTP behavior сохранены.

## Функциональная основа, которую нельзя менять без отдельного основания

- Модельные парсеры и stream decoder.
- Правило автоматической печати стабильного ненулевого веса.
- Проверенная последовательность TCP-сессий HPRT HD600.
- UTF-8 → CP1251 для проверенной конфигурации принтера.
- Полные названия товаров и состав.
- Форматы каталога/шаблонов, upload validation, backup/rollback и interrupted-upload recovery.

Протоколы весов, генерацию печатных команд, ZPL, CP1251 и последовательности обмена с принтером не переписывать ради архитектурного выравнивания.

## Проверки и доказательства

Ранее успешно выполнялись:
- ScalePrinter native tests: [run 48532480436](https://github.com/igor365days/ScalePrinter/actions/runs/48532480436), source head `10db896dd829f97c525b005c94d898b75b9c58b1`.
- Дополнительный native run на документационном head: [48532915525](https://github.com/igor365days/ScalePrinter/actions/runs/48532915525).
- Интеграционная сборка CT + ScalePrinter на ESP32-C3 и Classic ESP32: [CT run 48532606660](https://github.com/igor365days/CT/actions/runs/48532606660).
- Точная пара той интеграционной сборки: CT `b102f9628a78b5559c2ef542b4d28ae63eb436df` + ScalePrinter `10db896dd829f97c525b005c94d898b75b9c58b1`.
- Build profile: Espressif Arduino core `3.3.12`, `PartitionScheme=min_spiffs`, ESP32-C3 и Classic ESP32.

Это исторические CI-результаты для указанных SHA, а не доказательство, что текущий main уже прошёл новую интеграционную сборку с актуальным CT.

## Известные ограничения

- Открытая функциональная проблема: endpoint `/application/weight-status` возвращает стабильный вес, но UI обновляет показание только после ручного обновления страницы. Перенос snapshot/route не является исправлением; требуется отдельный тест.
- Runtime Heap, минимальный Heap, largest free block, worker stack high-water, CPU и динамика памяти для актуальной интеграционной пары не зафиксированы.
- CI compile не подтверждает физическую работу весов и принтера.
- Indexed template chunking повторно проходит каталог для следующей части. Это осознанный bounded-memory/CPU tradeoff; оптимизировать только по результатам измерений.
- Исторический ресурсный baseline ESP32-C3 в `docs/SCALEPRINTER_RESOURCE_BASELINE_ESP32C3.md` относится к CT-Modular и не должен выдаваться за baseline текущего CT main.
- Ресурсные показатели обеих актуальных integrated target configurations требуется сформировать заново.

## Исправления надёжности, уже присутствующие в исходниках

- HTTP streaming error использует `commonWebAbortResponse()`, чтобы не завершать ошибочный фиксированный Content-Length как успешный документ.
- Upload cleanup сохраняет активное состояние до успешного удаления временного файла.
- Startup recovery восстанавливает `/products.bak` и `/templates.bak`, удаляет незавершённые временные файлы; ошибка приводит к DEGRADED, но не блокирует запуск UART.
- Catalog commit/rollback сохраняет предыдущие данные при ошибке установки.
- Deferred ABORT использует уже существующий APPLICATION worker; отдельные задачи, очереди и polling не добавлены.

## Текущая работа: выравнивание с CT

Issue #3 ведёт работу по этапам:

1. Актуализировать документацию и точное состояние.
2. Обеспечить собственный ScalePrinter integration workflow в этом репозитории.
3. Зафиксировать точную CT dependency revision и совместимость; не указывать `v1.0.0`, пока тег/релиз CT фактически не опубликован.
4. Собирать CT + ScalePrinter для ESP32-C3 и Classic ESP32, сохранять оба исходных SHA.
5. Сформировать Flash/Static RAM baseline для обеих плат.
6. Проверить прикладную границу и заменить только подтверждённые нарушения существующими CT API.
7. Оставить физические проверки весов, браузерного обновления, каталога/шаблонов и печати отдельным этапом.

Любая новая общая возможность сначала рассматривается в CT; её реализация не копируется в ScalePrinter.

## Критерий завершения

- Документация отражает фактический main и реальную совместимость.
- Native tests и APPLICATION-owned integration CI проходят.
- Есть воспроизводимые сборки обеих плат с точными CT/Application SHA.
- Flash и Static RAM записаны отдельно по target.
- Runtime и физические проверки не смешаны с CI.
- Проверенные протоколы и пользовательские сценарии сохранены.
