# C026 — Behavior baseline и production seams

Дата: 2026-12-11. Три независимых анализа:
[legacy](../../../.scratch/sv-c026-analysis/legacy-combat.md),
[SV](../../../.scratch/sv-c026-analysis/sv-gap.md),
[scope](../../../.scratch/sv-c026-analysis/scope.md).
Graphify использован перед поиском, конкретные выводы сверены с исходниками.
Это исходный planning snapshot до реализации; текущие результаты находятся
в [evidence](../../sv-c026-evidence.md) и [реестре 11/45](implementation-evidence.json).

Authority: [каталог](../../capabilities/stages.json#L31),
[manifest](../../capabilities/manifest.json),
[native ledger](../../capabilities/native-coverage.json#L12172),
[item reconciliation](../../capabilities/item-reconciliation.md#L100).
Действуют CONTEXT.md, ADR0001–0006 и приоритет изоляции SV из AGENTS.md.

## Allocation

Ровно 11 capabilities / 45 obligations в [snapshot](coverage.json):
Fire и его отмена — 001; Throw и отмена — 002; Steal/Spike и их отмены — 003;
Sip/Telekinesis/Cloak — 004. 005/006 поддерживают их без новых IDs.
Каждый outcome имеет result/lifecycle/wire/input; Fire дополнительно
`obligation.combat.fire.option-regression-no-defense-sfx`.
Snapshot сохраняет исходные conditions/prerequisites/pending status.

Связанные `surface.combat`, `state.combat.view`, `action.combat.*`,
`binding.combat.*`, rogue bindings Fire/Steal и четыре `context.combat.*`
обозначают семантику, а не обязательный большой экран Combat.
Общие prerequisites quantity/confirm/select-slot не разрешают добавлять
отсутствующий у конкретного caller prompt.

## Входы и wire

| Action | Normal / roguelike | Payload после opcode | Opcode |
|---|---|---|---|
| Fire | `f` / `t` | dir byte | 75 |
| Throw | `v` / `v` | dir byte, signed i16be item | 87 |
| Steal | `j` / Ctrl+A | dir byte | 115 |
| Spike | Ctrl+S / Ctrl+S | dir byte | 152 |
| Sip | `_` / `_` | нет | 167 |
| Telekinesis | `p` / `p` | нет | 168 |
| Cloak | `V` / `V` | нет | 171 |

[Gameplay table](../../../src/client/c-cmd.c#L348) ·
[Roguelike remap](../../../src/client/c-util.c#L1787) ·
[Packet constants](../../../src/common/pack.h#L104).
Нормальный `f` означает Fire, roguelike `f` — Bash; не смешивать keysets.
Raw bypass сохраняет командный byte, а не выполняет повторный rogue remap.

Сериализаторы [Steal](../../../src/client/nclient.c#L7721),
[Fire/Throw](../../../src/client/nclient.c#L7833),
[Spike](../../../src/client/nclient.c#L8100),
[Sip/Telekinesis](../../../src/client/nclient.c#L8987),
[Cloak](../../../src/client/nclient.c#L9017) не имеют server-version ветвей.
Не добавлять предполагаемые gates. Направление не зависит от UI row,
а signed item нельзя переставлять перед dir.

<a id="direction"></a>
## Fire, Steal и Spike: направление и отмена

[Fire](../../../src/client/c-cmd.c#L8925),
[Steal](../../../src/client/c-cmd.c#L1793) и Throw всегда вызывают новый
`get_dir`. [Spike](../../../src/client/c-cmd.c#L10573) сначала берёт
`command_dir` и спрашивает только при нуле. Сохранить готовое направление
Spike, а не распространять его на остальные три команды.

[get_dir](../../../src/client/c-util.c#L3672) читает один ввод:
keymap direction `1..9`; `*` запускает target и возвращает `5` при успехе;
`-` возвращает `10`, `+` — `11`. Escape/invalid возвращает отмену.
Target не определяется по локальной карте или TARGET_INFO.

Fire не спрашивает ammo: выбор `INVEN_AMMO`, launcher, возможность выстрела,
расход/попадание и ограничения находятся на сервере
([receiver](../../../src/server/nserver.c#L12133),
[gameplay](../../../src/server/cmd2.c#L6863)).

Fire/Throw используют `bad_dir1`: `10` требует имеющейся цели, `11` допускает
server manual continuation; при наличии цели сервер нормализует их в `5`.
[bad_dir1](../../../src/server/nserver.c#L119) ·
[Fire manual](../../../src/server/cmd2.c#L6930) ·
[Throw manual](../../../src/server/cmd2.c#L8710) ·
[Handle_direction](../../../src/server/nserver.c#L15312).
Steal/Spike используют `bad_dir`: legacy способен передать `10/11`, но
текущий сервер их отвергает; не менять это на локальное успешное действие.
[Steal receiver](../../../src/server/nserver.c#L14325) ·
[Spike receiver](../../../src/server/nserver.c#L15565).

До первого combat intent отмена не отправляет финальный FIRE/THROW/STEAL/SPIKE.
Вложенный target мог отправить TARGET init/navigation/confirm — это допустимо.
После выбора `+` исходный intent с `11` уже на wire. Серверный `PKT_DIRECTION`
после него — отдельное вхождение C019; его local cancel без ответа не означает
откат первого intent и не требует нового cancel sentinel.
[Контракт C019](../c019/source-contract.md).

Spike не выбирает шип и не передаёт item. Его существующий Use(TV_SPIKE)-путь
сохраняется, C026 добавляет прямой вход и caller-specific evidence.

<a id="throw"></a>
## Throw: предмет, затем направление

[cmd_throw](../../../src/client/c-cmd.c#L8934): без tester-фильтра,
`get_item_hook_find_obj`, prompt `Item name?`, flags
`INVEN_FIRST | USE_INVEN | USE_EQUIP | USE_EXTRA | UNPREFER_SUBINVEN`.
Quantity и floor prompts отсутствуют. Inventory-first существенно при
одинаковых name/tags в inventory/equipment. Сохраняются буквы, `@v1`, имя,
newest `+`, uppercase verification и отмена через C021 production selector.

`UNPREFER_SUBINVEN` не запрещает bags
([selector](../../../src/client/c-inven.c#L1377),
[name](../../../src/client/c-inven.c#L1887),
[newest/verify](../../../src/client/c-inven.c#L1935)).
Но [Receive_throw](../../../src/server/nserver.c#L13082) отвергает
item>=INVEN_TOTAL, затем проверяет direction/replays inventory changes.
Не подменять bag ID другим slot и не обещать успешный bag throw.
Это отдельное наблюдение [SV-IMP-055](../../sv-improvements.md#sv-imp-055--сверить-выбор-предметов-из-сумки-для-legacy-throw).
В [cmd_inven](../../../src/client/c-cmd.c#L1052) контекстного Throw нет,
а bag menu `v` находится под `#if 0`
([satchel](../../../src/client/c-cmd.c#L1237)). Новый native context action
в Inventory/Bag не является обязательством baseline.

После выбора `get_dir`, затем `Send_throw(item,dir)` → opcode87/dir/i16be item.
Signed wire сохраняется, но не расширяет разрешённые selector sources.
Сервер решает, что можно бросить, включая экипировку, curses и ограничения
([gameplay](../../../src/server/cmd2.c#L8704)). Не уменьшать стек локально.
Проверять исходные slot revision, bag generation и session generation до send;
изменившийся предмет не должен молча замениться новым содержимым слота.

<a id="immediate"></a>
## Sip, Telekinesis и Cloak

[Callers](../../../src/client/c-cmd.c#L10590) напрямую вызывают senders,
без item/direction/confirm UI и без отдельного cancel outcome.

Sip → [Receive_sip](../../../src/server/nserver.c#L15732) → fountain gameplay.
Это питьё из фонтана на своей клетке, не выбор зелья/бутылки.

Telekinesis — историческое имя intent. Активная ветка
[Receive_telekinesis](../../../src/server/nserver.c#L15758) делегирует
[Receive_mind](../../../src/server/nserver.c#L12760) →
[change_mind](../../../src/server/nserver.c#L15924): open/close mind либо
управление текущей mind link. Старую неактивную ветку и заклинание C024 с
похожим названием не включать в этот action. Формулировка manifest «server
may request an item/target» не требует нового локального выбора; реально
пришедшие запросы обслуживают существующие typed owners.

Cloak → [Receive_cloak](../../../src/server/nserver.c#L15899) →
[do_cmd_cloak](../../../src/server/cmd2.c#L10302). Доступность, cloak state и
сообщения принадлежат серверу. UI отражает авторитетные presentation updates.

<a id="sv"></a>
## Состояние SV и интеграция

Срез исходников до реализации C026:

- [Native host](../../../src/client/sv/login/native-run.c#L366) использует
  `map_entry_only=true`; [native input](../../../src/client/sv/input/native-input.c#L49)
  идёт через [app admission](../../../src/client/sv/app.c#L3131).
  Keymap уже распознаёт команды, но полноценного combat consumer нет.
  Проверять живой вход, не только encoder.
- [C019 start/take](../../../src/client/sv/app.c#L1243),
  [target completion](../../../src/client/sv/app.c#L388),
  [server direction queue](../../../src/client/sv/app.c#L441) дают готовые seams.
  Новый combat owner должен участвовать в busy/context/release, не обходить
  приоритет C017 и независимых server children.
- [C021 selector policy](../../../src/client/sv/input/item-selector.h#L29)
  задаёт sources/priority/tag/name/safe macros;
  [live updates](../../../src/client/sv/input/item-selector.c#L424) и
  [navigation](../../../src/client/sv/input/item-selector.c#L574) уже есть.
- [Owned item action](../../../src/client/sv/app.c#L2072) — образец revision/
  generation проверки, direction continuation и retained send при backpressure.
  Интерфейс выбирается по минимальному изменению; общий framework не требуется.
- [Use SPIKE](../../../src/client/sv/input/item-use.c#L228) и
  [sender](../../../src/client/sv/protocol/protocol.c#L981) уже реализуют wire.
  Остальные шесть senders отсутствуют. Generic item sender пишет slot раньше
  direction и отвергает negative slot, поэтому не подходит для THROW без
  отдельной явной ветки формата.
- [Scoped admission](../../../src/client/sv/app.c#L3425) пока обслуживает
  skills/spells/Activation/Use. Добавить bounded combat consumers, сохранить
  cancel/failure tail policy; WAIT/XWAIT и arbitrary chains остаются C053.

UI-kit и `widget-settings.json` обязательны для новых контролов.
Достаточно готовых selector/direction/target и явных actions; отдельного нового
Combat primary baseline не требует. В списках arrows/Num press/hold/release и
clamped bounds; не допускать повторной обработки одного нажатия и утечки
held activation/парного SDL_TEXT_INPUT из закрытого prompt. Разрешённые
baseline/router повторы команд при удержании сохраняются. Text/number/game movement сохраняют
свою семантику. Parent, сетевые обновления, server rejection, backpressure,
session generation и no-duplicate обязательны для каждого настоящего caller.

<a id="evidence"></a>
## Проверки и границы

[Существующий core](../../../tests/sv/map-ingress.c#L1081) содержит direction,
[item actions](../../../tests/sv/map-ingress.c#L2038),
[Use](../../../tests/sv/map-ingress.c#L2277) и
[SPIKE](../../../tests/sv/map-ingress.c#L2303).
Добавлять только необходимый минимум production core; новый harness/suite
или расширение матрицы — после отдельного согласования по AGENTS.md.

Fire option regression: `no_defense_sfx`, slot95, а не `no_combat_sfx`.
[SV option](../../../src/client/sv/settings/options.c#L108),
[server inversion](../../../src/server/nserver.c#L2862),
[projectile block/parry](../../../src/server/cmd2.c#L7696).
Оба значения через реальный Fire caller и серверный consumer; parser PASS
и synthetic sample не подтверждают эту строку. Рабочие аудиоустройства не
используются в автоматических проверках.

Проверять own normal/rogue/raw/scoped macro входы; готовые primitive tests
не принимают C026. Для исходящих combat intents нет нового входящего формата;
общие fragmentation/sentinel обязательства применяются к фактическим incoming
target/direction/item/result owners, а не к выдуманному combat ACK.

Linux обязателен, Windows/MinGW/Wine deferred. Автоматические SDL проверки
только невидимо по tests/README.sv.md. 45 IDs требуют поимённого результата
и ограничений; они не означают 45 новых тестов или автоматический PASS.

Движение/melee C020, item state/selection C021, прямые item commands C022,
spells/stances/techniques C024, Activate/Use C025, stores C027, full chat C028,
option editor C049 и общий macro runtime C053 сохраняют свои границы.
Прежняя приёмка не переоткрывается; канонические IDs/allocation не меняются.
