# ScalePrinter — текущий статус

Дата проверки: 2026-12-10. GitHub — источник состояния.

## Репозиторий и ветки

- Repository: `igor365days/ScalePrinter`
- `main`: `6d943ebe8409839827f4934fa39d31a1be271f08` — не изменялась.
- Рабочая ветка: `refactor/application-web-boundary`
- Проверенный APPLICATION source SHA: `b47c25de20e856d3bb86a15aa4347b8325292f25`
- PR #1 — [инструкции и модель экосистемы](https://github.com/igor365days/ScalePrinter/pull/1), открыт.
- PR #2 — [прикладные HTTP routes и handlers](https://github.com/igor365days/ScalePrinter/pull/2), открыт; основан на ветке документационного PR #1.
- Слияний нет.

## Назначение и граница

ScalePrinter владеет профилями/парсерами весов, каталогом товаров, импортом, шаблонами, генерацией команд печати/ZPL, прикладным UI, HTML, HTTP routes и обработчиками. CT владеет WebServer, авторизацией и проверкой web session.

- ScalePrinter подключает маршруты статическим `appRegisterWebRoutes()`.
- Все маршруты регистрируются через CT-owned protected helpers; WebServer object и session internals недоступны APPLICATION.
- Upload context values объявлены в ScalePrinter enum (`PRODUCTS`, `TEMPLATES`); CT передаёт непрозрачный byte без предметной интерпретации.
- Worker-to-HTTP snapshot веса и critical-section synchronization принадлежат ScalePrinter.
- Каталожные binary responses сохранены; большие записи передаются bounded chunks, HTTP формат для браузера не изменён.

## Существующая функциональная основа сохранена

- Модельные парсеры и stream decoder.
- Правило автоматической печати стабильного ненулевого веса.
- Проверенная последовательность TCP-сессий HPRT HD600.
- UTF-8 → CP1251 для проверенной конфигурации принтера.
- Работа с полными названиями товаров и составом.
- Форматы каталога/шаблонов и upload validation.
- В рамках этой работы не менялись протокол весов, генерация печатных команд и последовательности обмена с принтером.

## Проверки

- ScalePrinter native tests: PASS, run [48521786132](https://github.com/igor365days/ScalePrinter/actions/runs/48521786132). Выполнены parser, catalog JSON/repository, config, stream decoder, ZPL, print command и printer transport tests.
- CT standalone firmware: PASS для ESP32-C3 и Classic ESP32, run [48522058072](https://github.com/igor365days/CT/actions/runs/48522058072).
- CT + ScalePrinter integration: PASS для ESP32-C3 и Classic ESP32, run [48522058146](https://github.com/igor365days/CT/actions/runs/48522058146).

Точная интеграционная пара:

- CT: `3b748bd0f76477446e6c54437d8b8adc8fdcd07c`
- ScalePrinter: `b47c25de20e856d3bb86a15aa4347b8325292f25`

Build profile: Espressif Arduino core `3.3.12`, `PartitionScheme=min_spiffs`, Classic ESP32 и ESP32-C3. Подробное сравнение Flash/Global RAM зафиксировано в CT `docs/STATUS.md`.

## Известные ограничения

- Известная проблема из README/PROJECT_CONTEXT остаётся открытой: endpoint `/application/weight-status` возвращает корректный стабильный вес, но UI обновляет показание только после ручного обновления страницы. Перенос snapshot/route не объявляется исправлением этой проблемы; нужна физическая проверка.
- Runtime Heap, largest block, worker stack high-water и CPU на реальном контроллере не измерялись.
- Весы и принтер физически не тестировались в рамках CI; успешная компиляция не подтверждает работу оборудования.
- Indexed template chunking повторно проходит каталог для следующей части, чтобы не выделять дополнительный record-sized buffer; это осознанный bounded-memory/CPU tradeoff.

## Исправления по дополнительному review

- Для каталога и preview обработчики `handleScalePrinterCatalogItem()` и `handleScalePrinterPreview()` при ошибке получения или проверки очередного фрагмента после отправки HTTP-заголовков вызывают CT API `commonWebAbortResponse()`. Клиентское TCP-соединение закрывается без штатного завершения фиксированного `Content-Length`; браузер получает неполный ответ, а не ложный успешный документ. Ошибки до начала ответа по-прежнему возвращаются обычным HTTP status.
- Upload cleanup вынесен в локальную процедуру очистки состояния `appHandleFileUpload()`. Состояние активной загрузки сбрасывается только после успешного удаления временного файла. Новый START не переключает upload context, пока не удалён временный файл предыдущей загрузки.
- `appRecoverInterruptedUploads()` вызывается при старте APPLICATION: закрывает и очищает in-RAM upload state, восстанавливает `/products.bak` и `/templates.bak`, затем удаляет незавершённые `/products.tmp`, `/templates.tmp` и `/upload.tmp`. Если восстановление/очистка не удалось, APPLICATION сообщает DEGRADED с кодом 2005; запуск UART и штатной работы весов не блокируется.
- Для product/template catalog сохранён существующий backup/rollback через `appCommitCatalogImport()`. Восстановление backup выполняется до новой загрузки и при запуске, поэтому незавершённая замена после перезапуска возвращает предыдущий каталог, если новый target ещё не установлен.
- При ошибках START, WRITE и FINISH CT запрашивает ABORT; если mailbox занят или отказал, CT оставляет deferred-abort latch, который с приоритетом забирает уже существующий APPLICATION worker loop. Дополнительная задача, очередь или polling не добавлены.

Каталоговый commit/rollback и startup recovery вынесены в `scaleprinter_upload_recovery.h`. Native tests проверяют успешную замену, отказ установки с немедленным rollback, отказ rollback с последующим восстановлением backup, очистку временных файлов и отказ удаления backup без потери установленного каталога.

Проверки ScalePrinter native tests: PASS, run [48532480436](https://github.com/igor365days/ScalePrinter/actions/runs/48532480436), source head `10db896dd829f97c525b005c94d898b75b9c58b1`. Дополнительный запуск на документационном head `abf354e4c20f26a29e3a4cd301fb3f7d4044bd85` также PASS: [run 48532915525](https://github.com/igor365days/ScalePrinter/actions/runs/48532915525).

Интеграционная сборка точной пары CT `b102f9628a78b5559c2ef542b4d28ae63eb436df` + ScalePrinter `10db896dd829f97c525b005c94d898b75b9c58b1`: PASS для ESP32-C3 и Classic ESP32, [CT run 48532606660](https://github.com/igor365days/CT/actions/runs/48532606660). Сборочные метрики и ограничения зафиксированы в CT STATUS.

Изменения не затрагивают протоколы весов, генерацию команд печати, ZPL и последовательности обмена с принтером. Новые динамические буферы и статические массивы не добавлены.

## Следующий шаг

Review PR #2, затем физический тест весов, обновления веса в браузере, каталога/шаблонов и печати на целевых платах. Протоколы и проверенные последовательности обмена не менять без отдельного основания.
