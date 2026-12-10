# C024 — реализация и проверки Linux

[Этап принят пользователем на Linux,2026-12-10](sv-stage-c024-acceptance.md).
Исторические результаты ниже сохраняются с исходными границами evidence.

Последние исправления от2026-12-10: [единые подсказки и выбор дыхания](tasks/c024/SV-C024-019-ability-help.md).
Предыдущее исправление: [Draw a Rune](tasks/c024/rune-layout-navigation-evidence.md).
Предыдущая переработка: [утверждённый Mimic, поиск и выбор книги](tasks/c024/mimic-search-books-evidence.md).
Предыдущая переработка: [поиск, CAST и общий стандарт окон](tasks/c024/input-layout-evidence.md).


Последующие исправления по ручной проверке: [C024 follow-up](tasks/c024/manual-feedback-evidence.md).
Этот исходный отчёт сохраняет evidence прежней сборки r10/r11.

Дата: 2026-12-09. Изменения находятся в рабочем дереве. На дату этого исходного отчёта пользовательская приёмка не выполнялась.
Текущая приёмка записана отдельно выше; canonical acceptance statuses сохранены.

## Реализация

SV принимает SPELL_INFO, POWERS_INFO и TECHNIQUE_INFO в собственную модель
сессии. Выбор Abilities из C023 запускает production C024 flow: generic skill,
school/realm/ghost, mimic power/form/immunity, stance/melee/ranged technique,
четырёхшаговую композицию рун, дыхание/предпочтение элемента, ловушку,
mycorrhiza и stop. Каждый flow сохраняет свои wire поля и правила отмены.
Метаданные декодируются атомарно, фрагментированный пакет не публикуется частично.

Школьная магия использует настоящие shipped Lua rules через SV-local bridge:
книги и custom tomes, eligibility, level/mana/fail/info, описание, extra/item
callbacks, runes и mimic. В Lua передаётся снимок данных персонажа, предметов,
skills и HUD. Вычисления не подменены демонстрационными таблицами. Перезагрузка
Lua меняет epoch; старое открытое действие не отправляется.

Native UI использует UI-kit и `widget-settings.json`; данные и ввод остаются
в C. Есть source pane книг, описание/применение/share, специализированные
mimic/immunity/stance/technique/rune/dragon surfaces, клавиатура и мышь.
Недоступные показатели показываются как «—»; форму mimic можно ввести по
имени/номеру. Списки ограничивают стрелочную навигацию на краях.

Дочерние item/direction/target/server prompts используют существующих owners.
Отмена возвращает действительного caller, stale slot/container/Lua generation
прерывает старый выбор. Backpressure сохраняет команду для однократной отправки.
Длинные описания делятся на допустимые chat packets без потери текста,
разрыва цветовой пары или повторной отправки уже принятого префикса.

`load_form_macros` обрабатывает настоящий Receive_various: при изменении имени
формы загружается `character^body.prf`, для Player — `character.prf`.
Эффективные определения накладываются кумулятивно, исходный borrowed профиль
не меняется; сохраняются shared user/bundled fallback, includes и guard `?`.
Исполняемые эффекты ожидают live ownership. Поддерживаемые C024 macro chains
используют существующий bounded player; общие цепочки/WAIT относятся к C053.

Вся реализация размещена в SV и его UI-конфиге. Legacy, shared Lua scripts
и серверный production-код не изменены. Дополнительные legacy улучшения
зафиксированы отдельно как SV-IMP-046–052 в [списке улучшений](sv-improvements.md).

## Решения пользователя

- Q1: недоступные показатели — «—»; mimic form — имя/номер.
- Q2: для multi-hued также доступны шесть расширенных имён дыхания с явными
  кодами7–12. Буквенный список остаётся baseline-списком.
- Q3: неизвестный тип trap kit выводит ошибку и продолжает выбор наполнителя
  без фильтра типа, включая допустимые источники C021. Выбранные слоты
  отправляются обычным путём; окончательное решение принимает сервер.

## Проверки

Итог: production core C024, Lua core, map-ingress и map-interaction прошли.
Повтор итогового C024 core с ASan/UBSan/LeakSanitizer прошёл без диагностики.

| Запуск настоящего сервера | Конфигурация | Результат |
|---|---|---|
| [r10](../.scratch/sv-c024/live/r10/command.json) | wide/software, normal, form macros on |104 шага, client exit0 |
| [r11](../.scratch/sv-c024/live/r11/command.json) | small/OpenGL, roguelike, form macros off |104 шага, client exit0 |

Оба используют одну итоговую production сборку и observer, source/resource drift
отсутствует. Завершение — штатное fixture disconnect. Server process после
завершения сценария останавливается обвязкой, его SIGTERM не является ошибкой
клиента.

На стороне настоящего сервера подтверждены stance2→0, mycorrhiza2→0 и расход
маны school cast551→529. При form macros on физический `;` даёт stance
0→1→1→0→2→0 для base/form/same-body/Player/new-form/Player. При off та же
последовательность остаётся stance0. Файл формы действительно меняется на диске
между переходами; PRF hashes до/после записаны в command.json.


Итоговые команды, результаты, hashes и ссылки на локальные запуски приведены
в [реестре реализации](tasks/c024/implementation-evidence.json).
Независимые source reviews: [engine/protocol](../.scratch/sv-c024-analysis/final-engine-review.md),
[Lua/form macros](../.scratch/sv-c024-analysis/final-lua-form-review.md).
Отдельная [проверка native UI](tasks/c024/visual-review.md) содержит кадры,
сопоставление с UX source и явные ограничения visual evidence.

Минимальный core проверяет production decoder/model/engine/Lua/app/sender:
fragmentation, masks/bit identity, exact bytes/sentinels, отмены и version
gates, Q2/Q3, реальные school callbacks, stale identities/reload,
chat backpressure и границы, настоящие PRF chains и смену формы.
Существующие map-ingress/map-interaction checks адаптированы к выполнению
Abilities вместо прежнего сообщения о недоступности C024.

Native scenario использует настоящий сервер и SDL input loop. Изолированный
network namespace содержит только loopback; рабочие сохранения не копируются.
Учётная запись и персонаж — одноразовый fixture. Server observer только
подготавливает данные и фиксирует вход в настоящие обработчики. Подтверждения
игрового результата берутся из реальных state/message packets; запись
outgoing bytes сама по себе не считается подтверждением применения.
Повторные записи серверного обработчика при ожидании энергии не считаются
повторной отправкой клиента: точное число пакетов проверяется на стороне wire.

Все автоматические SDL-проверки проходят через `tests/sv_test_display.py`:
dummy либо отдельный Xvfb, звук dummy, без рабочего экрана. Запуски, которым
sandbox запрещает локальные sockets/netlink/LSan, повторяются вне sandbox
с сохранением невидимого режима.

## Границы evidence

Реализованы34 возможности.137 canonical obligations содержат более широкие
комбинации окружений и поздних callers, чем согласованный необходимый минимум
проверок core. Реестр сохраняет каждое obligation ID и указывает scoped
evidence; он не объявляет137 полностью принятых требований.

Linux — текущая обязательная платформа; Windows/MinGW/Wine отложены по
правилу пользователя. Исторические peers/build gates проверены адресно core
и сверкой исходников, полный парк серверов не запускался. Не заявлены все
комбинации focus/resize/hold/abort для каждой поверхности, browser/native
pixel pairs, desktop WM/DPI/Wayland и общие arbitrary macro chains C053.
Текущий локальный peer не включает LIMIT_SPELLS; эта ветка проверяется
production core с корректным `server_flags[1]`.

Полная бизнес-логика item activation C025, combat C026, store C027, chat C028,
Guide C041 и general macros C053 не включена в C024. Принимающие интерфейсы
и возврат к caller сохранены; проверка stock book использует supplied immutable
copy, но не заявляет завершение магазина C027. Shipped Telekinesis item branch
дополнительно вызывается через изолированный data overlay: текущий Lua guard
с числовым0 иначе не включает её; shared script не менялся.

Ошибка повторного frame после частично выведенного длинного PRF `#:` отдельно
описана в SV-IMP-052; штатного retryable backpressure в этом пути нет.

План и исходная ownership mapping сохранены в
[coverage.json](tasks/c024/coverage.json); canonical manifest/allocation/statuses
не изменяются этим локальным отчётом.

Граф кодовой базы обновлён командой `.graphify-venv/bin/graphify update .`:16788
узлов/52898 связей. CLI выполнил code/AST update; semantic doc extraction
не запускался. Его предупреждения о частичном разборе legacy исходников
сохранены в [логе](../.scratch/sv-c024/final/graph-update.log); исходники и
production checks остаются основным evidence. `git diff --check` прошёл.
