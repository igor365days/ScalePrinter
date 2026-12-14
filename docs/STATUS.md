# ScalePrinter — текущий статус

Дата актуализации: 2026-12-11. GitHub — источник истины.

## Репозиторий

- Repository: `igor365days/ScalePrinter`
- Default branch: `main`
- Текущий main SHA: `168acd2f640ce86c2edde604a679861f81f68158`
- PR #1 — архитектурные инструкции и документация — merged.
- PR #2 — перенос HTTP routes/handlers в APPLICATION — merged.
- PR #4 — интеграционная инфраструктура и актуализация состояния — открыт, не объединён.
- Issue #3: [Bring ScalePrinter repository and build lifecycle in line with CT platform](https://github.com/igor365days/ScalePrinter/issues/3).
- Рабочая ветка PR #4: `chore/align-scalepinter-with-ct-platform`.
- Текущий HEAD ветки PR #4: `d2813ea473980fe333c325ccec738250ca88f7c7`; UI follow-up branch `fix/weight-ui-refresh`.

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

### Текущая интеграция с CT v1.0.0

- ScalePrinter native tests: **PASS**, run [48786202218](https://github.com/igor365days/ScalePrinter/actions/runs/48786202218), commit `d2813ea473980fe333c325ccec738250ca88f7c7`.
- APPLICATION-owned CT + ScalePrinter integration: **PASS** для ESP32-C3 и Classic ESP32, run [48786202136](https://github.com/igor365days/ScalePrinter/actions/runs/48786202136).
- Точная проверенная пара исходников:
  - CT v1.0.0: `a3d1a04750645f57495f899e94c1abcf6bb525f2`
  - ScalePrinter APPLICATION: `d2813ea473980fe333c325ccec738250ca88f7c7`
- Build profile: Espressif Arduino core `3.3.12`, `PartitionScheme=min_spiffs`.
- Workflow checkout использует полный SHA CT v1.0.0. Полные CT и APPLICATION SHA сохраняются в job summary и в названиях artifacts. Для PR checkout приложения использует head SHA, а не синтетический merge commit.

### Compile-time resource baseline для точной пары выше

| Target | Flash | Flash limit | Static RAM | RAM limit |
|---|---:|---:|---:|---:|
| ESP32-C3 | 1,353,477 B (68%) | 1,966,080 B | 54,608 B (16%) | 327,680 B |
| Classic ESP32 | 1,253,764 B (63%) | 1,966,080 B | 64,208 B (19%) | 327,680 B |

Это показатели компилятора для указанного toolchain/partition profile. Они не являются runtime heap, largest-free-block, stack или CPU измерениями.

Оба target compile прошли с шестью предупреждениями `-Wvolatile` о deprecated increment volatile-qualified counters: четыре в CT `ct_transition_v0_1.ino`, два в ScalePrinter `scaleprinter_application.h`. Ошибок компиляции нет; предупреждения не изменяли в рамках интеграционной задачи.

### Предыдущие CI-результаты — только историческая справка

- ScalePrinter native tests: [run 48532480436](https://github.com/igor365days/ScalePrinter/actions/runs/48532480436), source head `10db896dd829f97c525b005c94d898b75b9c58b1`.
- Дополнительный native run на документационном head: [48532915525](https://github.com/igor365days/ScalePrinter/actions/runs/48532915525).
- Интеграционная сборка CT + ScalePrinter: [CT run 48532606660](https://github.com/igor365days/CT/actions/runs/48532606660), CT `b102f9628a78b5559c2ef542b4d28ae63eb436df` + ScalePrinter `10db896dd829f97c525b005c94d898b75b9c58b1`.
- Ранее успешный PR #4 run [48574959384](https://github.com/igor365days/ScalePrinter/actions/runs/48574959384) использовал CT `8befe3b24ab8e0e968b455ee426dbd0417357efd`, а не релизный CT v1.0.0. Его resource metrics не являются baseline релизной пары.

## Известные ограничения

- UI-дефект обновления веса выделен в отдельную работу на ветке `fix/weight-ui-refresh`: добавлено ограничение времени HTTP-запроса и запрет кэширования страницы; требуется CI и физическая проверка в браузере. Сам факт получения данных весами и автоматической печати пользователь подтвердил в рабочем режиме.
- Runtime Heap, minimum free Heap, largest free block, APPLICATION stack high-water, CPU и динамика памяти для актуальной интеграционной пары не измерялись.
- CI compile не подтверждает физическую работу весов и принтера.
- Indexed template chunking повторно проходит каталог для следующей части. Это осознанный bounded-memory/CPU tradeoff; оптимизировать только по результатам измерений.
- Исторический ресурсный baseline ESP32-C3 в `docs/SCALEPRINTER_RESOURCE_BASELINE_ESP32C3.md` относится к CT-Modular и не должен выдаваться за baseline текущего CT.
- Физические проверки весов, каталога/восстановления и HPRT остаются отдельными этапами.

## Исправления надёжности, уже присутствующие в исходниках

- HTTP streaming error использует `commonWebAbortResponse()`, чтобы не завершать ошибочный фиксированный Content-Length как успешный документ.
- Upload cleanup сохраняет активное состояние до успешного удаления временного файла.
- Startup recovery восстанавливает `/products.bak` и `/templates.bak`, удаляет незавершённые временные файлы; ошибка приводит к DEGRADED, но не блокирует запуск UART.
- Catalog commit/rollback сохраняет предыдущие данные при ошибке установки.
- Deferred ABORT использует уже существующий APPLICATION worker; отдельные задачи, очереди и polling не добавлены.

## Текущая работа и следующий этап

1. Интеграционная инфраструктура ScalePrinter с точным CT v1.0.0 SHA — выполнена и проверена CI на обеих платах.
2. Зафиксировать и далее сравнивать compile-time resource baseline только с той же конфигурацией toolchain/partition.
3. Проверить отдельное исправление UI обновления веса в ветке `fix/weight-ui-refresh`; существующий интервал обновления 1 секунда сохранён, дополнительные фоновые задачи не добавлены.
4. Дополнить подтверждённую пользователем работу весов и автопечати полным физическим чек-листом UART/парсеров на целевом ESP32-C3/MAX3232/CAS.
5. Проверить каталог, шаблоны, прерванную загрузку и восстановление на устройстве.
6. Провести физическую проверку HPRT HD600 по сохранённой последовательности трёх TCP-сессий.
7. Измерить runtime heap/minimum/largest block/stack/CPU и выполнить комплексные испытания.

Любая новая общая возможность сначала рассматривается в CT; её реализация не копируется в ScalePrinter.

## Критерии готовности

- Документация отражает фактический main и реальную совместимость.
- Native tests и APPLICATION-owned integration CI проходят.
- Есть воспроизводимые сборки обеих плат с точными CT/Application SHA.
- Flash и Static RAM записаны отдельно по target.
- Runtime и физические проверки не смешаны с CI.
- Проверенные протоколы и пользовательские сценарии сохранены.


## Дополнение от 2026-12-11 — UI обновление веса

- Основа исправления: `fix/weight-ui-refresh`, создана от PR #4 HEAD `d2813ea473980fe333c325ccec738250ca88f7c7`; PR #4 не изменён и не объединён.
- В `/application` добавлен `Cache-Control: no-store`, поскольку страница содержит динамическое состояние приложения.
- Запрос `/application/weight-status` получил deadline 5 секунд через `AbortController`; зависший запрос прерывается, таймер очищается после завершения, а существующий `finally` запускает следующий запрос через 1 секунду. Ранее зависший fetch мог оставить `busy=true` и остановить всю цепочку обновления.
- Существующий интервал опроса 1 секунда сохранён. Новые задачи контроллера, таймеры firmware, очереди и polling на стороне ESP32 не добавлялись.
- Добавлен тест `tests/native/test_weight_ui_refresh.js`: проверяет показание стабильного веса, no-store/credentials, установку и очистку 5-секундного AbortController timeout, а также повторный запуск после прерывания запроса. Добавлен в `native-tests.yml`.
- ScalePrinter native tests, включая UI regression test: PASS, run `48800251225`.
- Интеграционная сборка CT v1.0.0: PASS на ESP32-C3 и Classic ESP32, run `48800251242`; exact CT SHA `a3d1a04750645f57495f899e94c1abcf6bb525f2`, APPLICATION SHA `540f93ab3054d153a45f0dce0b928c12b1403390`.
- Compile-time resource profile для этого commit: ESP32-C3 Flash 1,353,817 B (68%), Static RAM 54,608 B (16%); Classic ESP32 Flash 1,254,080 B (63%), Static RAM 64,208 B (19%). Против baseline PR #4: +340 B Flash для C3, +316 B для Classic ESP32; Static RAM без изменений. Это compile-time показатели, не runtime heap/stack/CPU.
- Firmware artifacts: C3 `16529688308`, Classic ESP32 `16530262412`.
- Физическая проверка обновления страницы в браузере ожидает; CI compile не подтверждает выполнение JavaScript в реальном браузере/устройстве.
- Это устраняет зависание цикла при незавершающемся HTTP-запросе, но само по себе не доказывает, что именно этот сценарий был причиной наблюдавшегося сбоя на устройстве.


## Дополнение от 2026-12-14 — режим PR-II «По запросу»

- Проверка исходников ветки `fix/weight-ui-refresh` подтвердила, что режим уже имел базовую реализацию: кнопка «Считать вес», команда `0x05`, ожидание ACK `0x06`, команда `0x11`, приём 15-байтового ответа и deadline 5 секунд.
- Исправлено принятие корректного ответа с нулевым весом: ноль является новым измерением только если он фактически присутствует в ответном кадре PR-II. Отсутствие ответа по-прежнему не создаёт измерение и не меняет последнее принятое показание.
- Правило автопечати остаётся отдельным: печать выполняется только для стабильного ненулевого веса.
- Добавлены native regression assertions для полного автомата ACK → 0x11 → 15-byte frame, нулевого ответа и тайм-аута.
- Физическая проверка режима «По запросу» на весах PR-II остаётся обязательной; native tests и firmware compile не подтверждают электрический обмен с весами.

## Дополнение от 2026-12-14 — ограничение режимов передачи

- Удалён третий режим `CONTINUOUS` из допустимой конфигурации APPLICATION, редактора профилей и UI. Поддерживаются только `STABLE` и `REQUEST`; для PR-II режим `REQUEST` требует формат `PRII_REQUEST_15_BYTE`.
- Значение enum `CONTINUOUS` оставлено зарезервированным для сохранения числовой совместимости сериализованного формата профиля, но новые/сохранённые профили с ним отклоняются валидатором.
- Добавлены native assertions, проверяющие отказ от `CONTINUOUS` на уровне конфигурации и модели профиля.

## Дополнение от 2026-12-14 — контракт RS-обмена с весами

- Зафиксировано, что ScalePrinter поддерживает только два режима приложения: «По стабилизации веса» и «По запросу». Выбор соответствующего режима передачи выполняется в настройках самих весов.
- В обоих режимах приложение принимает и использует только фактически поступившие по RS и корректно разобранные значения. Не синтезировать ноль или новое измерение при отсутствии пакета либо по тайм-ауту.
- Для проверенного CAS PR-II в режиме стабилизации весы передают значение после стабилизации нагрузки после нулевого состояния. Переход с одного ненулевого веса на другой и возврат к нулю могут не сопровождаться RS-пакетом. Отсутствие пакета не является измерением нуля.
- В режиме «По запросу» ScalePrinter отправляет предусмотренную протоколом управляющую команду и ожидает ответ весов; без ответа новое значение не формируется.
- Существующее правило автопечати стабильного ненулевого фактически принятого веса сохраняется. Правило печати не должно ограничивать отображение фактически принятого нулевого значения.
- Подробный контракт и подтверждённая последовательность физических испытаний: [SCALE_RS_OPERATING_MODES.md](SCALE_RS_OPERATING_MODES.md).
- Это изменение документации APPLICATION. CT, физический UART API, команды и парсеры не менялись. Отдельная физическая проверка командного режима «По запросу» в рамках этой фиксации не заявляется.
