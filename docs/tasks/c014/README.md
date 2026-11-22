# C014 — live session lifecycle

Статус: **accepted — Linux core/native и проверенный реальный вход**, 2026-11-20.
[Решение пользователя](../../sv-stage-c014-acceptance.md) закрывает C014 и задачи001–011
в проверенных границах. [Evidence](../../sv-c014-evidence.md) сохраняет build/core/
native/visual результаты, ограничения поздних consumers и canonical registration.
Исторические scoped/planned/pending записи ниже относятся к своим датам; текущая
пользовательская приёмка состоялась.

Этап завершает переход от preparation к живой игре и управление жизненным циклом
сессии. Нормативно **4 outcomes / 12 obligations**:

| Outcome | Что получает пользователь | Задача-владелец |
|---|---|---|
| `session.enter-game` | Вход выбранным/созданным character: coherent identity/map/profile после PLAY, gameplay только после готовности | [006](SV-C014-006-enter-game-owner.md) |
| `session.reconnect` | Разрешённый повтор входа с новой session, authentication и character selection | [007](SV-C014-007-reconnect.md) |
| `session.portal-relogin` | Переход на target server/account/character по приватному server control | [008](SV-C014-008-portal-relogin.md) |
| `session.quit` | Ctrl-Q/window close, history save и корректный release либо возврат к login | [009](SV-C014-009-quit-close.md) |

[Source contract и вопросы](source-contract.md) фиксирует baseline и текущее
production состояние. Временные способы для 41 оставшегося входящего типа
заданы в [per-packet контракте](temporary-packet-handlers.md); проверка этого
последующего расширения фиксируется отдельно от прежнего scoped PASS.
[Coverage snapshot](coverage.json) сохраняет точные IDs,
conditions, prerequisites и obligations; canonical JSON/statuses не изменены.

## Обязательная сверка с макетом

[Visual acceptance C014](visual-acceptance.md) — обязательное условие завершения
visual частей 006–010 и общей evidence 011: реальные browser/native wide/small
пары, адресный UI150%, согласованные placements, state/lifecycle removal,
личный и независимый visual review и closure findings на final build.
001–004 проверяют видимый результат на том же consumer. Прежний scoped PASS005
и принятое C013 evidence сохраняются, но не принимают новые C014 изменения.
Согласование прототипа не заменяет production live проверку. Без сверки —
`visual pending`, без заявления полной готовности этапа.

## Полный набор задач

| Задача | Результат | Состояние |
|---|---|---|
| [001](SV-C014-001-exit-history-parent.md) | Account history, message-files binding и parent optional export | accepted — Linux history/close parent; export child остаётся C016/C029 |
| [002](SV-C014-002-preference-lifecycle.md) | Preference owners, handoff/retry, once-only effects | accepted — preference lifecycle; поздние recipients остаются своим этапам |
| [003](SV-C014-003-network-control-lifecycle.md) | Controls/deferred queues при close/relog, stale rejection | accepted — Linux production control lifecycle |
| [004](SV-C014-004-lua-runtime-lifecycle.md) | Lua application lifetime через sessions и session cleanup | accepted — Lua application/session lifetime |
| [005](SV-C014-005-live-map-activation.md) | Первая actual native live-map активация | accepted — first activation и integration в C014 owner |
| [006](SV-C014-006-enter-game-owner.md) | Устойчивый live owner, enter-game readiness и semantic exit result | accepted — Linux enter-game и проверенный реальный вход; полные macro flows позднее |
| [007](SV-C014-007-reconnect.md) | Permitted reconnect через production login | accepted — Linux reconnect; canonical C032 prerequisite сохраняется |
| [008](SV-C014-008-portal-relogin.md) | PKT_RELOGIN decode, target identity и неблокирующий delay | accepted — guarded TEST_SERVER target/cancel; public portal не проверен |
| [009](SV-C014-009-quit-close.md) | Единый quit/close, cancellation и resource release | accepted — Linux quit/close; export/final-review consumers позднее |
| [010](SV-C014-010-live-hud-acceptance.md) | C012-DA-01/06 на actual live HUD | accepted — scoped live HUD и C012-DA-01/06 |
| [011](SV-C014-011-evidence.md) | Сводка 4/12 и integrations, точные checked/pending границы | accepted — scoped evidence4/12; canonical registration отдельно |

Порядок реализации: 006 развивает existing 005; 002/003/004 подключаются к тому же
owner. Затем 009 + 001 задают общий close/history parent; 007 использует его для
reconnect, 008 — для portal. 010 выполняется при actual HUD consumer, 011 сводит
доступные результаты. Это порядок работ, не изменение canonical prerequisites.
Не переисполнять первую активацию как новый host и не дублировать suites.

## Границы и вопросы

C013 сохраняет semantic map/rendering; C015 — overview/locate, C016 — полный
message consumer, C020 — movement/actions, C029 — export child, C032 — death/final
review, C052/C053 — macro layers/runtime, C047 — отдельно отложенный self-highlight.
C014 использует их явные interfaces/continuations; поздние flows pending до
actual consumers, без новых обратных gates. Полная canonical enter-game готовность
не подменяется scoped результатом host/map без обязательных macro flows.

Размещение self AFK / extra / Probability Travel (C012-DA-06) согласовано
пользователем 2026-11-20 по варианту A прототипа: AFK справа в заголовке
STATUS EFFECTS, extra под сеткой, PbTrav в существующей строке Blows / Round.
[Задача 010](SV-C014-010-live-hud-acceptance.md) реализована и проверена через actual native peer/visual consumer;
пользовательская приёмка и полный game-server corpus отдельно. Новые Character блоки и неподтверждённые иконки
не разрешены. Остальные ownership/generation/retry решения следуют baseline/ADR.

Только минимально необходимые production-core Linux checks. Автоматические SDL
запуски невидимо по [инструкции](../../../tests/README.sv.md); расширение проверок
согласуется заранее. Windows/MinGW/Wine deferred. Реализация и необходимые Linux проверки выполнены в указанном scope; состояние
зафиксировано в [evidence C014](../../sv-c014-evidence.md). Полный runtime PASS
и пользовательская приёмка не следуют из готовности плана.

## Ранее закреплённые обязательства

Следующие разделы сохраняют историю интеграционных решений; прежние оговорки
«не полный план» относятся к исходным follow-up, полный scope задан выше.

### Обязательная интеграция файловой основы

Статус: planned, 2026-11-09.

Это компактный план follow-up по решению пользователя 2026-11-09, не полный
исчерпывающий план outcomes C014. Canonical allocation и порядок этапов
сохраняются; реализация и пользовательская приёмка не выполнены.

| Задача | Результат | Связка |
|---|---|---|
| [SV-C014-001](SV-C014-001-exit-history-parent.md) | Exit/relog: history и родитель export interaction | FI-06 |

Начинать с указанной задачи при реализации соответствующего consumer; внутри
записаны зависимости, production путь, критерии готовности, минимальные Linux
проверки и возврат evidence C003. Не возвращаться к общему списку ради уточнения
обязательств и не повторять файловые алгоритмы C003. Проверенный production core
C003 является инфраструктурой; его незавершённые flow rows не получают PASS
автоматически. C003 принят пользователем 2026-11-09; эти связки остаются задачами поздних
этапов и не блокируют/не переоткрывают C003 автоматически.

## Приёмка C003 — уточнение 2026-11-09

Пользователь явно принял C003 и задачи 001–006 без ожидания поздних проверок.
Требования этого документа остаются обязательствами своего этапа; его реализация
и приёмка не заявлены. Непроверенные flows остаются непроверенными. Проблемы
функционала C003, найденные здесь, исправляются в рамках этого этапа; они не
блокируют и не переоткрывают C003 автоматически. Evidence можно добавить в
сводку C003 для трассировки, но это не prerequisite уже состоявшейся приёмки.
Canonical runtime registration C003 остаётся отдельным workflow.

## Обязательная интеграция C004 — 2026-11-09

Статус связки: planned. Существующие задачи и обязательства C003 выше сохраняются.

| Задача | Результат | Основа |
|---|---|---|
| [SV-C014-002](SV-C014-002-preference-lifecycle.md) | Preferences: handoff, retry и once-only effects | C004 preference core |

C004 принят и завершён решением пользователя 2026-11-09; поздние delivery/flow
checks и необходимые исправления обязательны этому этапу, не переоткрывают C004
автоматически. Подробные source seams, минимальные Linux checks и условия
завершения находятся непосредственно в задаче. Возврат evidence в C004 optional
для трассировки; canonical allocation/conditions/obligations не меняются.

## Lifecycle controls C008

| Задача | Результат |
|---|---|
| [SV-C014-003](SV-C014-003-network-control-lifecycle.md) | Actual handoff/relog/teardown и deferred incoming caller queues |

Actual live owner использует [production controls C008](../c008/README.md).
Close/relog отменяет pause, deadlines и confirmation ownership; старые SDL events,
ack и callbacks не меняют новое generation. Если caller откладывает входящие
packets, pause resume запускает их обработку по baseline `Flush_queue`, а не
очищает outgoing bytes. Этот настоящий caller flow остаётся integration evidence;
core callback сам по себе его не подтверждает. Canonical obligations C008 остаются
у C008. Core C008 принят; самостоятельная обязательная работа закреплена в
[SV-C014-003](SV-C014-003-network-control-lifecycle.md). Она не блокирует и не
переоткрывает C008 автоматически; backlink evidence служит трассировке.


## Lifecycle Lua runtime C009

| Задача | Результат |
|---|---|
| [SV-C014-004](SV-C014-004-lua-runtime-lifecycle.md) | Actual Lua owner adoption/handoff, close/relog generation и cleanup |

[C009 и задачи 001–003 приняты пользователем](../../sv-stage-c009-acceptance.md)
2026-11-10 в границах Linux core. Самостоятельная обязательная интеграция
закреплена в [SV-C014-004](SV-C014-004-lua-runtime-lifecycle.md): actual live
consumer принимает production Lua owner C009 и результаты preparation C011,
отзывает session bindings при close/relog и отклоняет stale callbacks.
Process-sticky audio/Guide flags сохраняются между sessions; shared script files
не удаляются. Владение runtime и metadata не заменяется заимствованием из
уничтоженного pregame caller.

Минимальные actual lifecycle Linux checks и критерии готовности находятся в
задаче. Прямой core test C009 не подтверждает этот consumer flow; непроверенные
flows не получают PASS. Работа и необходимые исправления обязательны C014,
не блокируют и не переоткрывают C009 автоматически. Canonical allocation,
prerequisites/obligations и pending registry statuses сохранены; evidence backlink
служит трассировке, не gate уже состоявшейся приёмки C009. Windows/MinGW/Wine deferred.


## Отложенная приёмка C012 — 2026-11-13

Статус: deferred acceptance, не выполнена. Связки **C012-DA-01, C012-DA-06** из [реестра C012](../c012/deferred-acceptance.md).

При actual live handoff выполнить отложенную пользовательскую приёмку HUD: stat colours, выбранная нагрузка, Sanity/XP и применимая temporal реакция/снятие critical tile; проверить базовую доступность в small. Размещение self AFK/extra/Probability Travel согласовано 2026-11-20 в задаче 010; реализовать и проверить его в живом игровом окне. Для этих placements нет доказанного другого позднего владельца: это явный follow-up при C014, без новых блоков Character и без переноса всего status scope C012.

Это отложенная приёмка результата C012 при consumer этого этапа, не изменение canonical ownership/allocation/prerequisites и не полный план этапа. Evidence и необходимые исправления фиксировать здесь с обратной ссылкой в реестр. Техническая часть C012 не ждёт этой проверки; её собственные core/semantic обязательства сохраняются. Реализация/PASS этой связки не заявлены. Только scoped Linux проверки; расширение suite отдельно согласуется, Windows/MinGW/Wine deferred.


## Совместная actual активация карты C013 — 2026-11-13

| Задача | Результат |
|---|---|
| [SV-C014-005](SV-C014-005-live-map-activation.md) | Once-only preparation adoption → единый production host → actual native map C013 |

Это integration slice `session.enter-game`, не полный план/приёмка C014.
Зависит от core C013-002–004, а не от полной приёмки read-map. Combined evidence
возвращается в C013-005; full enter-game/reconnect/quit остаются своими outcomes.
Нового runtime PASS или изменения canonical allocation эта запись не создаёт.


## Comments

2026-11-20 — пользователь явно согласовал временную заглушку приёма
`PKT_PARTY` для продолжения настоящего входа. Она атомарно читает три
ограниченные строки и намеренно не сохраняет и не применяет данные группы.
Это исключение из прежнего запрета success no-op только для PARTY; GUILD
и другие поздние пакеты этим решением не разрешены. Полное поведение группы
остаётся в [C043](../c043/README.md); canonical acceptance не повышается.
[Реализация и проверка](../../../.scratch/sv-c014/real-login-2026-11-20/party-stub/report.md).

2026-11-20 — пользователь отдельно согласовал такую же временную заглушку для
`PKT_GUILD` (153). PARTY и GUILD атомарно фреймируются и намеренно не применяются;
полноценные данные группы/гильдии остаются C043. GUILD_CFG и прочие пакеты не
охвачены разрешением. [Реализация и проверка GUILD](../../../.scratch/sv-c014/real-login-2026-11-20/guild-stub/report.md).


2026-11-20 — пользователь отдельно согласовал временную receive-only заглушку
`PKT_GUILD_CFG` (132). Она полностью фреймирует семь int32 и counted strings
существующим production decoder, затем намеренно не применяет данные до C043.
Partial/error сохраняются. [Отчёт](../../../.scratch/sv-c014/real-login-2026-11-20/guildcfg-stub/report.md).

2026-11-20 — пользователь согласовал единый batch19 из инвентаризации startup:
16 временных receive-only типов, настоящий INVENTORY_REV ACK и semantic TITLE/STATE.
[Контракт и будущие владельцы](startup-receive-exceptions.md). Это путь проверки
входа/карты; inventory/skills/social/audio и полная приёмка этапов не объявлены готовыми.
