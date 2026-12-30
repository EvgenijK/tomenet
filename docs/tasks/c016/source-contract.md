# C016 — baseline и текущие production seams

Подготовка тремя агентами и сверка основным агентом, 2026-11-27. Код не менялся,
runtime проверки не выполнялись. Graphify помог найти связи документов; его
результаты смешивают current code и `.scratch/` snapshots, поэтому состояние
уточнено по текущим исходникам. Этот контракт не является runtime evidence.

Нормативны [CONTEXT](../../../CONTEXT.md), [архитектура](../../sv-architecture.md),
ADR [0001](../../adr/0001-separate-session-interactions-and-ui.md),
[0002](../../adr/0002-main-thread-state-ownership.md),
[0003](../../adr/0003-explicit-module-connections.md),
[0004](../../adr/0004-revision-based-ui-views.md),
[0005](../../adr/0005-session-scoped-work.md),
[0006](../../adr/0006-errors-and-overload.md). Применять актуальные правила
SV isolation и минимальных Linux проверок из [AGENTS](../../../AGENTS.md).

## Allocation и согласованные правила

[Snapshot](coverage.json) содержит неизменённые canonical C016 rows: **9/28**,
каждый с prerequisite `capability.messages.read-occurrences`. Это ранний outcome A,
а не дополнительная работа ownership C016. Учёт задач — в [индексе](README.md).

[Принятая retention policy Q2/Q5/Q7](../../../.scratch/single-window-sdl3-client/issues/26-define-bounded-working-retention-and-optional-capture.md)
задаёт четыре независимых bounded rings, relog recall без redispatch, обработку
при скрытых views и stable anchor при eviction. Не заменять её предложениями
из исторического [исследования](../../capabilities/inventories/history-retention-and-recorder-necessity.md).
Session-scoped delivery и process-level recall имеют разные lifetimes.

## Baseline, который нужно сохранить

| Источник | Требование |
|---|---|
| `src/client/nclient.c:3339`, `Receive_message` | Complete input до следующего decode; packet-specific private notes/lamp и disposition не выводятся из draw |
| `src/client/c-util.c:4829–4864`, `c_msg_print` | MAIN: всё со strip252/253 и retained254; chat:252/253; non-chat:всё кроме253; important:252/253/254. Clear-topline не очищает исторические rings |
| `src/client/c-util.c:4088–4425`, message rings | Самостоятельные pointer/byte bounds и baseline eviction; reuse text storage не объединяет occurrences |
| `src/client/c-xtra2.c:144,594`, normal/important recall | Read/navigation/search/close; normal display bundles repetitions, important не bundles; owner-specific filtering, line/page/ends/horizontal/goto, mark/search и applicable regex |
| `src/client/c-xtra2.c:1045–1058`, `dump_messages_aux(mode1)` | C029 important export фильтрует marked254 из MAIN, а important UI читает отдельный ring с chat. Эти sources не взаимозаменяемы |
| `src/client/c-files.c:1603–1622`, preference `#:` | Прямой local `c_msg_print`: history/clone сохраняются, packet-only notes/lamp автоматически не исполняются |
| `src/client/nclient.c:6649–6673,7255–7263` | Idle notice зависит от actual mute disposition; Martyr требует каждого применимого complete occurrence |
| `src/client/nclient.c:5588–5618`, `Receive_sound` | Lightning visual требует category/volume/options/context; полный audio owner C055 |

Полные bindings и поздние child flows перечислены в
[information reconciliation L60/L161](../../capabilities/information-reconciliation.md).
Ctrl-K copy имеет child seam с C042; chat `:` — C028, `f/F` dump —
C029, Ctrl-T capture — C061, полный macro runtime — C053. Для отсутствующего
child держать явный seam и pending, без fake success или обратного prerequisite.

## Текущее состояние и работа

| Current production source | Состояние / принимающая задача |
|---|---|
| `session/session.c:282–302`, `app.c`, `sv_app_take_message` | Шесть live строк и pending64 существуют; ordinary native loop не drains очередь. Нужен явный обязательный consumer/ack, continuing burst не должен штатно переполнять очередь — 001/004 |
| `login/preparation.c:47–57`, `login/native-run.c:478–480` | C014 уже подключил message-files sink и notices; старое LIVE_HANDOFF-only описание 001 историческое. Продолжить owner, не создавать второй sink — 001 |
| `ui/message-text.c:36`, `ui/native-map.c:107–138`, `login/native-run.c:451–458` | Helper projection есть, ordinary feed/recall rendering и Messages entry ещё отсутствуют — 004/005/006/008 |
| `login/native-run.c:1229–1237,1607–1612`, `login/flow.c:903`, `settings/preferences.c:145–153` | Load messages retained/cancelled без actual recipient; batch clear затрагивает чужие action/options — 002 |
| `session/session.c:214–261` | Body/idle имеют FIFO, Martyr latest payload не хранит все occurrences. Consumer должен успеть до следующего decode либо удержать их bounded — 007 |
| `protocol/temporary-passive.c`, `protocol/startup-prefix.c`, `session/map-effects.[ch]` | SOUND пока skipped, effects primitives не подтверждают actual trigger. Lamp привязать к message consumer; SOUND branch согласовать с C055 и оставить pending до actual decoder/recipient — 003 |

Пути `session/`, `login/`, `ui/`, `protocol/`, `settings/` в таблице относятся к
`src/client/sv/`. Строки — ориентиры текущего дерева, не immutable revision.
Технический выбор owner/recipient и C055 seams делается в реализации по ADR;
он не требует повторного продуктового решения о baseline.

## Открытые вопросы и границы

При подготовке prototype `/home/svechnik/Projects/github_site/tomenet_interface/`
содержал только All/Chat и Ctrl+O→chat-only. **Решение пользователя 2026-11-30**
уточняет его для native клиента: одна постоянная панель с четырьмя режимами **All / Chat / No chat / Chat + important**;
**Ctrl+P** — история всех, **Ctrl+O** — история чата и важных по legacy.
Истории используют оформление окон макета в existing single-window shell.
Постоянный режим и выбранная по клавише история независимы. Последующим решением
пользователя все четыре retained sources доступны по ЛКМ в обоих заголовках;
отдельные хоткеи Chat/No chat и несколько постоянных панелей не назначены. [Q1 закрыт](questions.md).
[Q2 закрыт](questions.md#q2--представление-поиска) последующим решением2026-11-30:
логику поиска legacy сохранить и встроить в окно обеих историй нового интерфейса.
Find/Mark, applicable regex, case/direction, подсветка целой строки и cancel
сохраняют исходную семантику; детали фиксируются в006/008.

Messages при overview/locate не отменяют map parent и не отправляют MAP/LOCATE;
request/pause сохраняют раздельное input acknowledgement. Постоянный feed поверх
overview без подтверждённого source не требуется. C016 предоставляет raw
historical source/continuation для C029/C032; их actual callers остаются поздним
owners. Idle audio и SOUND branches не получают PASS из silent no-op.

Минимальные проверки описаны в задачах и используют production путь. Новых
harness, recorder или broad suites этот план не вводит; расширение согласуется
отдельно. Linux обязателен, Windows deferred; SDL automation только невидимо.

## Дополнение source review2026-11-30

[Распределение этапов и closure findings](stage-distribution.md) — итог трёх агентов.
Панель выделена в010,008 собирает две истории/поиск и общий native input.
005 фиксирует legacy core paging; последующее уточнение пользователя заменяет
его в native UI выбором All/Chat + important по Ctrl+P/Ctrl+O также внутри истории.
006 содержит exact raw matching, regex/mode/empty/cancel и query lifetime;
в частности Esc Mark очищает mark, Esc Find/r сохраняет mark/mode/position.
Текущий Linux baseline включает REGEX_SEARCH. Input-history SV_EDIT_SEARCH
имеет другую семантику и не заменяет Find/Mark. Message option policies004
связаны с C045/C047/C049, Settings UI — C044, audio recipient — C055002.
Новых продуктовых вопросов, canonical allocation changes или runtime PASS нет.
