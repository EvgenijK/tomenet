# C025 — Предметные действия, связанные с заклинаниями

Статус: принят пользователем в проверенных границах Linux, 2026-12-11.
Labels: enhancement

Игрок активирует предметы и использует общий Use: клиент определяет нужное
действие по типу и расположению выбранного предмета, при необходимости
открывает выбор заклинания, материала или направления и возвращает к исходной
поверхности. Отдельный сценарий — ответ на серверный запрос выбора заклинания.

[Каталог этапов](../../capabilities/stages.json#L30) закрепляет ровно
**6 возможностей / 24 обязательства** из `capability.items.*`.
Три агента сверили canonical scope, legacy и production SV:
[контракт с источниками](source-contract.md), [вопросы](questions.md),
[локальный planning snapshot](coverage.json). Canonical allocation, prerequisites
и статусы не изменены; snapshot не является runtime evidence.

[Решение о приёмке](../../sv-stage-c025-acceptance.md) · задачи001–005.

## Что входит

| Возможности | Сценарий | Задача |
|---|---|---|
| `activate`, `cancel-activate` | Активация предмета и отмена на выборе предмета или направления. | [001](SV-C025-001-activate.md) |
| `use-selected`, `cancel-use-selected` | Общий Use `/`: dispatch по типу, слоту и feature gates; отмена по контракту конкретного child. | [002](SV-C025-002-use-selected.md) |
| `server-spell-answer`, `server-spell-cancel` | Сервер просит выбрать заклинание; клиент отвечает `PKT_SPELL` либо отменяет без ответа. | [003](SV-C025-003-server-spell.md) |

Use включает зелья, свитки/пергаменты, палочки/посохи/жезлы, свет и масло,
еду/firestone, надевание экипировки и боеприпасов, шипы, ловушки, руны,
химикаты, бутылки, просмотр сумок и книги/skill dispatch. Это отдельный caller,
а не синоним Activate или Use Staff. Equipped предмет, bag rod и bag default
имеют собственные правила; [полная таблица](source-contract.md#use).

## Задачи реализации

| Задача | Результат и зависимости |
|---|---|
| [001 — Activation](SV-C025-001-activate.md) | `A`, satchel `a`, slot/uses_dir, ACTIVATE/ACTIVATE_DIR, chemical child и отмена; C018/C019/C021 |
| [002 — Общий Use](SV-C025-002-use-selected.md) | `/` и явный Use выбранного предмета; C020–C024,001; supplied item→book/skill/trap |
| [003 — Серверный выбор заклинания](SV-C025-003-server-spell.md) | Choose-only input/result, отдельный sender и request owner; C024 school rules, C021,004 |
| [004 — UI, parent и scoped macros](SV-C025-004-integration.md) | Поддержка001–003 без новых capability IDs; делается вместе с первыми flows |
| [005 — Linux evidence](SV-C025-005-evidence.md) | Минимальные production core проверки и адресная проверка новых входов; честная граница серверного SPELL |

Рекомендуемый порядок:001 →002;003 можно вести отдельным срезом после
проверки C024 seam.004 подключается сразу к001–003,005 собирает результат.
Это пять задач, а не требование пяти новых модулей или отдельной suite.

## Результат реализации

[Общий отчёт](../../sv-c025-evidence.md) · [Реестр6/24](implementation-evidence.json) ·
[Native UI](visual-review.md). Linux build и существующие production core
map-ingress/spells checks прошли; итоговые local-server journeys — normal/software
r9 и roguelike/OpenGL r8. Source/object/resource freshness и остановка временных
server processes проверены. Перед UI реализацией отдельные агенты проработали
Activation, Use и server SELECT. Пользователь принял этап 2026-12-11; [решение](../../sv-stage-c025-acceptance.md).

## Исходное состояние SV

Есть предметная модель с uses_dir/revisions/bags, selector C021, прямые
consumers C022, C020 spike и C024 spells/traps. Но Activate и общий Use
отсутствуют в actions/bindings/menu/senders. Существующая функция
`sv_item_use_selected` обслуживает typed C022 actions и не реализует общий Use.
`PKT_SPELL` декодируется, но остаётся cancel-only заглушкой; choose-only API и
ответа нет. Generic request сейчас блокирует spell input собственным pending
состоянием — это нужно решить в003, сохранив защиту от чужих запросов.

## Вопросы и границы

Текущий сервер не запускает игровой `PKT_SPELL` flow и не применяет ответ:
оба места оставлены TODO. Обычный cast C024 идёт другим путём.
По [решению Q1](questions.md#q1) PKT_SPELL самостоятельно не доделываем:
SV сохраняет поведение старого клиента. Приёмка003 проверяет существующие
выбор/ответ/отмену и busy deferral; незавершённый сервер не блокирует эту
клиентскую совместимость. Штатный игровой roundtrip не объявляется проверенным.
Открытых вопросов по границе PKT_SPELL нет.

C026 fire/throw/attacks, C027 магазинные операции, C028 полный chat и C053
произвольный macro playback остаются своими этапами. Use(ammo/equipment)
вызывает WIELD из C021, не подтягивает combat C026. Сохраняются уже принятый
Browse book и собственные child cancel rules C024.

Изменения по возможности только в SV. Общий UI-kit и JSON layout обязательны;
стрелки и Num4/8/6/2: press/hold/release, остановка на обеих границах без wrap.
Ability children сохраняют верхние help/search, `abilityHelp` и действие внизу
справа по текущему AGENTS.md. Demo cooldown/успех из HTML не являются gameplay.

Только необходимый минимум core через production-путь; новая suite/harness и
расширение проверок требуют предварительного согласования. Linux обязателен,
Windows/MinGW/Wine deferred. Автоматические SDL проверки невидимо по
`tests/README.sv.md`. При подготовке плана runtime/тесты не запускались.

## Материалы анализа

- [Legacy contract](../../../.scratch/sv-c025-analysis/legacy.md).
- [Текущее SV и пробелы](../../../.scratch/sv-c025-analysis/sv-gap.md).
- [Canonical scope и UX](../../../.scratch/sv-c025-analysis/scope.md).

2026-12-04 отмена активации перенесена из C022 по решению пользователя.
[Решение](../c022/questions.md#отмена-активации-предмета)
