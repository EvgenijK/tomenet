# C024 — Заклинания и специальные способности

Статус: принят пользователем в проверенных границах Linux,2026-12-10.
Labels: enhancement

[Решение о приёмке](../../sv-stage-c024-acceptance.md) · задачи001–019.

Результаты ручного просмотра: [первое исправление](SV-C024-015-manual-feedback.md),
[поиск, фокус и общий стандарт](SV-C024-016-input-layout.md),
[утверждённый Mimic и быстрый выбор заклинания](SV-C024-017-mimic-search-books.md),
[Draw a Rune: макет и переход вправо](SV-C024-018-rune-layout-navigation.md),
[единый стиль подсказок и выбор дыхания](SV-C024-019-ability-help.md).

Игрок применяет заклинания из книг и активные способности, просматривает
описания, выбирает форму/иммунитет mimic, стойки и техники, составляет руны,
использует дыхание, ловушки и mycorrhiza. Каждый сценарий сохраняет собственные
правила выбора, отмены, макросов и возврата к предыдущему взаимодействию.
C023 уже выбирает Abilities; **выполнение выбранного действия — C024**.

Три агента независимо сверили canonical scope, legacy и текущий SV:
[сводный контракт с источниками](source-contract.md),
[вопросы и решения](questions.md), [planning snapshot](coverage.json).
В снимке **34 возможности /137 обязательств**; primary owner назначен каждой
возможности ровно один раз. Поддерживающие003/012–014 не добавляют новых IDs.
Canonical manifest/allocation/prerequisites/statuses не изменены.

## Что входит

Все строки ниже имеют префикс `capability.spells.`. Отдельные `cancel-*`
проверяют отмену на всех шагах соответствующего сценария, а не только Esc
в первом списке.

| Группа | Возможности | Основные задачи |
|---|---|---|
| Данные | `read-metadata` | [001](SV-C024-001-metadata.md) |
| Generic skills | `activate-generic`, `cancel-activate-generic` | [002](SV-C024-002-ability-dispatch.md) |
| School spells | `choose-school`, `cast-school`, `cancel-cast-school` | [004](SV-C024-004-school-casting.md) |
| Просмотр книг | `browse-book` | [005](SV-C024-005-browse-books.md) |
| Realm spells и ghost | `cast-legacy`, `ghost`, их `cancel-*` | [006](SV-C024-006-legacy-ghost.md) |
| Mimic | `mimic-power`, `mimic-form`, `mimic-immunity`, их `cancel-*` | [007](SV-C024-007-mimic.md) |
| Стойки и техники | `stance`, `melee-technique`, `ranged-technique`, их `cancel-*` | [008](SV-C024-008-stances-techniques.md) |
| Руны | `runecraft`, `cancel-runecraft` | [009](SV-C024-009-runecraft.md) |
| Дыхание | `breath-preference`, `breath`, их `cancel-*` | [010](SV-C024-010-dragon-breath.md) |
| Ловушки и mycorrhiza | `trap`, `mycorrhiza`, их `cancel-*`, `stop-mycorrhiza` | [011](SV-C024-011-traps-mycorrhiza.md) |

## Задачи реализации

| Задача | Результат и зависимости |
|---|---|
| [001 — Metadata](SV-C024-001-metadata.md) | Полноценные SPELL_INFO/POWERS_INFO/TECHNIQUE_INFO и startup→live state |
| [002 — Dispatch](SV-C024-002-ability-dispatch.md) | C023 choice→consumer, generic branches, exact ACTIVATE_SKILL sender;001 |
| [003 — Lua bridge](SV-C024-003-lua-gameplay-bridge.md) | Реальные player-derived rules и C-owned callbacks;001/002 и Lua C009 |
| [004 — School cast](SV-C024-004-school-casting.md) | Книга/spell/name/level/direction/extra/item;001–003 |
| [005 — Browse](SV-C024-005-browse-books.md) | Описания/paste/custom tome/store identity/parent;001/003 |
| [006 — Realm/ghost](SV-C024-006-legacy-ghost.md) | Server lines, uppercase alternate, ghost wire;001/002 |
| [007 — Mimic](SV-C024-007-mimic.md) | Power/form/immunity и version/cancel rules;001/002/применимый003 |
| [008 — Stances/techniques](SV-C024-008-stances-techniques.md) | Битовые identities, names, previous stance;001/002 |
| [009 — Runecraft](SV-C024-009-runecraft.md) | Четыре шага, Backspace, low/high16;001–003 |
| [010 — Breath](SV-C024-010-dragon-breath.md) | Direction и preference;001/002; Q2: extended names с explicit codes7–12 |
| [011 — Trap/mycorrhiza](SV-C024-011-traps-mycorrhiza.md) | Kit/load/bags, mushroom, stop sentinel;001/002, Q3: продолжение без фильтра типа |
| [012 — Lifecycle/macros](SV-C024-012-parent-lifecycle.md) | Parent/child/resume/abort/generation и scoped PRF; вместе с002 и первыми consumers |
| [013 — Native UI](SV-C024-013-native-surfaces.md) | Специализированные surfaces, UI-kit/JSON, press/hold/release/no-wrap; по мере готовности001–012 |
| [014 — Evidence](SV-C024-014-evidence.md) | Необходимый Linux production core/native минимум, честные границы137 obligations |

Рекомендуемый порядок:001 →002/003 вместе с012 →004–011;
013 подключается по готовности typed models/flows,014 собирает результаты.
Не нужно сначала заканчивать все flows и только потом разбирать ownership.
Точные C-интерфейсы и число файлов определяются реализацией; этап не требует
14 отдельных архитектурных модулей.

## Исходные пробелы и результат

C024 подключён к существующим C021 item selector, C018/C019 target/direction,
C017 server prompts и C023 skill choice. Вместо discard/receive-only добавлены
spell state и typed decoder; вместо одного Lua startup появились настоящие
player-derived gameplay callbacks. Выбор Abilities исполняется до очистки
scoped macro tail. Native UI и current form-macro caller подключены к app.

[Отчёт о реализации и проверках](../../sv-c024-evidence.md) ·
[Реестр34 возможностей /137 scoped obligations](implementation-evidence.json) ·
[Native UI review](visual-review.md).
Planning snapshot ниже сохраняет исходное состояние; он не является итоговым
acceptance реестром и намеренно остаётся planned.

## Границы этапа и проверок

Item activation/Use и серверный `PKT_SPELL` answer/cancel — C025; combat
fire/throw/attacks — C026; магазинный бизнес-flow — C027; полный chat — C028;
Guide — C041; arbitrary macro chains/WAIT/XWAIT — C053. Их явные принимающие
интерфейсы и C024 parent return сохраняются, но чужая полная приёмка не
объявляется. Не переоткрывать принятые C001–C023.

UI использует специализированный UX reference и общий UI-kit; поведение и
данные — C, styles/layout — `lib/xtra/sv/ui/widget-settings.json`.
По Q1 недоступные показатели остаются с «—», mimic form — имя/номер.
Любой selectable list поддерживает стрелки, одиночный/удерживаемый ввод,
остановку на отпускании и обеих границах без wrap.

[Linux — обязательная платформа](../../agents/platform-validation.md),
Windows/MinGW/Wine deferred. Проверки — необходимый минимум core, вызывающий
production-путь;137 obligations не означают137 новых тестов. SDL checks
невидимо по `tests/README.sv.md`. Новая suite/harness или broad matrix требуют
предварительного согласования. При подготовке плана runtime не запускался; последующая реализация проверена
production core и настоящим локальным сервером в невидимом режиме.

## Материалы анализа

- [Legacy spells/books/runes и Lua seam](../../../.scratch/sv-c024-analysis/legacy-spells.md).
- [Legacy abilities/versions/packets](../../../.scratch/sv-c024-analysis/legacy-abilities.md).
- [Canonical scope, текущий SV и UX reference](../../../.scratch/sv-c024-analysis/scope-sv.md).

Неопределённые legacy ветки и terminal cleanup зарегистрированы отдельно в
[SV-IMP-046–049](../../sv-improvements.md#sv-imp-046--определить-расширенный-поиск-элемента-дыхания-в-legacy).
Эти записи не включают legacy refactoring в реализацию C024.
Q1–Q3 решены; unknown trap продолжает выбор с явной политикой без фильтра
типа, окончательная validation остаётся серверу.
