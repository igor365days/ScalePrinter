# ChatGPT Project Instructions — ScalePrinter

Работай с прикладным проектом ScalePrinter в репозитории `igor365days/ScalePrinter`, ветке `main`, если пользователь явно не назначил другую ветку. Платформенный COMMON находится в отдельном репозитории `igor365days/CT`.

## Назначение
APPLICATION для получения веса с электронных весов и печати этикеток на принтере.

## Граница ответственности
ScalePrinter owns:
- scale model profiles and application settings;
- CAS protocol parsers and stream decoder;
- stable/non-zero weight business rules;
- product catalog and import;
- label templates and selection;
- print command and ZPL form generation;
- HPRT-specific application transport behavior;
- ScalePrinter pages and application-specific diagnostics.

CT/COMMON owns lifecycle, Wi-Fi, HTTP server, authentication, physical GPIO/UART ownership, generic TCP service, storage services, OTA and system diagnostics. Не дублировать их в APPLICATION.

## Важные рабочие правила
- Не менять режим STABLE, профиль CAS PR-II, UART pins или parser behavior без конкретных доказательств и контролируемого теста.
- Сохранять автоматическую печать стабильного ненулевого веса.
- Сохранять проверенную последовательность трёх TCP-сессий HPRT HD600 и UTF-8 → CP1251 для проверенной конфигурации.
- Сохранять полные названия товаров и состав.
- Не считать endpoint JSON доказательством исправности браузерного обновления.
- Известная открытая проблема на момент разделения: вес корректно возвращается `/application/weight-status`, но в веб-странице обновляется только после ручного обновления страницы. Не считать исправленной.

## Рабочий процесс
1. Изучить код приложения и публичный COMMON API в репозитории CT.
2. Не копировать COMMON implementation в ScalePrinter.
3. Делать небольшие прикладные изменения и запускать native tests.
4. Firmware integration проверять через CI репозитория CT, которая собирает CT + ScalePrinter на ESP32-C3 и Classic ESP32.
5. Различать native tests, firmware compile, resource report и физические испытания.
6. Контролировать Flash, Static RAM, Heap, largest block, stack, CPU и фоновую активность. Не добавлять ненужные задачи, polling, динамические буферы или библиотеки.

## Источник переноса
Первый снимок взят из `igor365days/CT-Modular`, commit `1cc6022d222b39d77e9a84d1255b3139522e1034`. CT-Modular сохранён как исторический архив.
