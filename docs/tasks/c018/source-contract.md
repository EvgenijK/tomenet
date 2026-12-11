# C018 — baseline и production seams

Подготовлено 2026-12-01 по canonical manifest/native ledger и production
исходникам. Это контракт переноса, не evidence реализации или приёмки.
C018 содержит **8 outcomes / 20 obligations**; ownership, prerequisites,
conditions и pending statuses сохраняются в [snapshot](coverage.json).

## Источники и приоритет

- [Manifest](../../capabilities/manifest.json): `capability.target.*`.
- [Native ledger](../../capabilities/native-coverage.json): acceptanceStage C018.
- [Stage catalog](../../capabilities/stages.json): targeting and inspection.
- [Settings policy](../../capabilities/settings-policy.md), раздел OPT registry:
  meaningful display options сохраняются, отдельные терминалы не воспроизводятся.
- [AGENTS](../../../AGENTS.md): изоляция в SV, minimum core checks,
  [Linux scope](../../agents/platform-validation.md), без переоткрытия принятого B.
- [ADR-0001](../../adr/0001-separate-session-interactions-and-ui.md),
  [0002](../../adr/0002-main-thread-state-ownership.md),
  [0003](../../adr/0003-explicit-module-connections.md),
  [0004](../../adr/0004-revision-based-ui-views.md),
  [0005](../../adr/0005-session-scoped-work.md),
  [0006](../../adr/0006-errors-and-overload.md): semantic model/interaction,
  main-thread owner, explicit delivery, revision views, generation и bounded failure.

## Hostile target и manual position

Production baseline: [c-cmd.c](../../../src/client/c-cmd.c), `cmd_target`,
строки2040–2098; исходный command binding `*` — строка375.

1. Начало отправляет `Send_target(0)`, mode=hostile/candidate.
2. `p` переключает локальный `position`. **Каждое** переключение отправляет
   `Send_target(128)`, включая возврат из manual в candidate; нельзя заменять
   второй toggle отправкой0 по предположению о симметрии.
3. Направление берётся из `keymap_dirs[ch & 0x7f]`. В candidate отправляется `d`,
   в manual — `128+d`.
4. `t` или `5` завершает выбор и отправляет5 либо133 в зависимости от mode.
   Возвращается TRUE. Если `taciturn_messages` выключен, клиент показывает
   `Target selected.`. Это результат пользовательского submit, а не server ACK.
5. Escape, `q` или иной ненулевой немаппированный символ завершает FALSE и
   убирает текущий prompt. **Нет cancel packet**, дополнительного confirm или
   автоматического запуска другой gameplay action тем же жестом.
6. Нулевой input игнорируется. После завершения тот же SDL event/text event
   не должен попасть в восстановленный parent повторно.

Сервер остаётся авторитетом реального target, legality/visibility и rejection.
[target_set](../../../src/server/xtra2.c), строки14713–14965, строит собственный
список, обновляет координаты и при133 выставляет stationary target. Клиент не
восстанавливает список кандидатов из map glyphs и не выбирает server entity ID.
Отсутствие ответного description не означает потерю команды или необходимость
повторить её. В текущем сервере `flag = autotarget`, блоки description зависят
от него; часть старой directional-description логики находится в `#if0`
(строки14856–14885). Обычный explicit hostile flow может не присылать
`TARGET_INFO`. Это существующая server semantics/ограничение; C018 не вводит
ACK, не исправляет сервер и не обещает подтверждённый захват только по курсору.

## Friendly target

[c-cmd.c](../../../src/client/c-cmd.c), строки2101–2105, command `(` — строка376:
ровно `Send_target_friendly(0)` и немедленный TRUE. Это **одноразовая action**,
без hostile modal loop, дополнительных directions, confirm или искусственной
cancel capability. Входящий ответ при его наличии обрабатывается обычным
TARGET_INFO owner независимо от того, что action уже закончилась.

Production server branch — [xtra2.c](../../../src/server/xtra2.c),
`target_set_friendly`, строки15097–15199 (ветка после `#else`): наиболее раненый
доступный friendly player, иначе ближайший; сортировка и eligibility на сервере.
Историческая реализация до `#else` выключена через `#if0`; клиент не копирует её
как текущий выбор и не обещает произвольный выбор союзника.

## Look / inspection

[c-cmd.c](../../../src/client/c-cmd.c), `cmd_look`, строки2109–2200.
Normal command `l`; roguelike command `x` преобразуется в `l` через
[c-util.c](../../../src/client/c-util.c), строка1799. Это command-level
mapping; внутри look сохраняются собственные semantic bindings.

- Вход: сохранить старый `inkey_msg`, отправить `Send_look(0)`.
- Направления: тот же `keymap_dirs[ch & 0x7f]`; candidate отправляет `d`, manual
  `128+d`. Они перемещают просмотр, **не player**.
- `p`: toggle position, каждый раз `Send_look(128)`.
- В manual `l` (normal) либо `x` (roguelike) отправляет133 для actual inspection
  выбранной клетки. Эта кнопка не закрывает look. В candidate соответствующая
  команда ничего не отправляет. В roguelike `l` остаётся direction-right.
- Невалидный символ вызывает bell/retry, **не закрывает**, в отличие от target.
  Автоматические проверки остаются без звука; это не отменяет semantic retry.
- Escape/`q`: убрать prompt и восстановить сохранённый `inkey_msg`, без wire
  close packet. Закрытие не стирает messages/history и не подменяет gameplay.
- `:`: nested chat, после возвращения `inkey_msg=TRUE` до выхода из look.
  `Ctrl+T`: capture и возврат в тот же look. Современная capture policy —
  PNG/BMP по settings policy, XHTML не возвращается.

[cmd3.c](../../../src/server/cmd3.c), `do_cmd_look`, строки4541–4995:
server-owned interesting cells, line of sight, blind/image rejection и
entity/ground description. Manual128 устанавливает клетку игрока;
manual directions передвигают cursor с server LOS/in-bounds rules;
133 запрашивает содержимое без завершения режима. Клиент не подставляет
описания, которых не получил. Information/lore полные surfaces этим не приняты.

## Wire и TARGET_INFO

| Путь | Baseline wire | Источник |
|---|---|---|
| Hostile | type90 + signed16 direction | `nclient.c:7798`, `nserver.c:13272` |
| Friendly | type117 + signed16 direction | `nclient.c:7806`, `nserver.c:13298` |
| Look | type78 + signed16, если server **строго новее4.4.9.3**; иначе type78 + один direction byte | `nclient.c:7814`; server reader `nserver.c:12358` использует client-version boundary4.4.9.4 |
| TARGET_INFO | type53 + x byte + y byte + NUL-terminated `%S` при server>=4.9.0.1, иначе `%s` | `nclient.c:5515`, `nserver.c:9981` |

Types заданы в [pack.h](../../../src/common/pack.h):53/78/90/117.
`MAX_CHARS=80`, `MSG_LEN=256` в [defines.h](../../../src/common/defines.h),
строки235/275: пределы строковых полей включают NUL (обычно79/255 payload bytes).
Сервер дополнительно ограничивает вывод по visible width с учётом colour codes
(`nserver.c:10014`); транспортный предел не превращается в предел Unicode chars.
Сохраняются исходные text bytes и colour/control markers; decoding/display
делают bounded projection, без изменения исходного packet для будущих consumers.

TARGET_INFO — самостоятельный push без request ID и ACK-признака.
Decoder применяет **полный** packet атомарно: split/truncated packet не меняет
координаты/description/history. Два raw coordinate bytes сохраняются без
ошибочного signed-char sign extension. Server отправляет legacy panel-coordinate
space: x=world_x-panel_col_prt, y=world_y-panel_row_prt;
[xtra2.c](../../../src/server/xtra2.c), строки13758/13761, использует
`panel_col_prt=panel_col_min-SCREEN_PAD_LEFT`, аналогично y.
`SCREEN_PAD_LEFT=13`, `SCREEN_PAD_TOP=1` — `defines.h:366/368`.
Для current main map эти padding надо снять на semantic projection, сохранив
оригинальные x/y. Не превращать wire coordinates в pixel positions или world
coordinates без контекста. Вне viewport не clamp к валидной клетке; исходное
значение сохраняется, indicator скрывается/ограничивается безопасно.

`Receive_target_info` в `nclient.c:5515–5548`:

- координаты обновляются при **любой** строке, включая пустую;
- непустая строка идёт через `c_msg_print`, если `target_history=TRUE`;
- иначе immediate target description заменяет текущую topline; при
  `targetinfo_msg=TRUE` дополнительно используется `c_message_add`;
- пустая строка не производит сообщение и сама по себе не стирает предыдущий
  видимый текст; это особенно важно при stationary confirm133;
- description поступает и во время других interactions: сетевой ingress не
  останавливается ради input child, обновление не завершает этот child.

SV model должен различать исходный latest payload, сохранённый presentation
text и lifecycle visibility. Не сохранять borrowed packet pointer. Выход из
interaction убирает prompt/interaction cursor по owner policy, не стирает уже
созданные message occurrences. Disconnect/relog полностью сбрасывает target
session state; late packets/actions старой generation не относятся к новой.

## Опции и интеграционные границы

Текущие defaults/slots уже есть в `sv/settings/options.c`:
`target_history`38=FALSE, `targetinfo_msg`114=FALSE,
`taciturn_messages`39=FALSE, `use_old_target`64=TRUE, `auto_target`68=FALSE.
C018 подключает реальные consumers target/description; полный option editor,
Save/reload/Preview и server sync остаются C045/C047. Для TARGET_INFO сохранить
обе BOOL-ветви routing и source occurrence semantics по settings policy130;
не дублировать событие для имитации второго терминала.
`use_old_target`/`auto_target` применяет серверный `get_aim_dir`
(`xtra2.c:15213/15220`), а не произвольное локальное угадывание цели из glyphs.

`get_dir` (`c-util.c:3672–3713`) использует `*` как target child: TRUE даёт
parent direction5, FALSE отменяет выбор. `-`→10 и `+`→11 принадлежат direction
семантике C019. Сам C018 предоставляет typed completed/cancelled continuation,
не реализует вместо C019 весь direction owner.

- **C019/C020:** direction request owner, move/world actions и их combined
  flows; не считать их PASS из standalone target или look.
- **C022/C024/C025/C026:** item/aimed spell/fire/throw parents принимают свои
  exact enclosing action bytes, отмену и macros на своих этапах. Их отсутствие
  сейчас не повод для fake parent или переноса gameplay в C018.
- **C017:** generic server requests должны приостановить/восстановить живой
  target/look parent, сохраняя mode, cursor data и input fencing. REQUEST_ABORT
  остаётся primitive-specific generic owner, не становится target cancel.
- **C028/C053/C061:** nested chat, macro runtime и capture используют explicit
  continuation seam. C018 сохраняет baseline entry/return/input policy; полные
  поздние children и macro command/hybrid expansion принимаются у своих owners.
- **C013/C007:** использовать существующие map geometry/indicator primitives;
  hit testing, resize и draw не отправляют direction/confirm и не меняют viewport.
- **C015:** overview — отдельная data/interaction surface; не рисовать target
  cursor по её координатам и не смешивать locate с ground look.

На момент подготовки SV временно декодировал TARGET_INFO в `SV_TEMP_TEXT`, пропуская x/y:
[temporary-passive.c](../../../src/client/sv/protocol/temporary-passive.c),
строки73–80. Эта ветка в реализации уступила typed C018 ingress, без второго
параллельного сообщения через временный handler. В C007/C013 уже существуют
`SV_MAP_TARGET` и общий map transform; наличие enum само по себе не принимает
live target interaction. Последующий результат и проверки —
в [итоговом отчёте](../../sv-c018-evidence.md).

## Вопросы и проверяемый результат

Wire, отмена, keysets, friendly one-shot, text limits и option routing определены
источниками; отдельного продуктового выбора этих правил не требуется.
Новые pointer shortcuts не выводятся из baseline: UI может использовать
существующие semantic actions, но map-click command/confirm без подтверждённого
UX решения не назначается обязательным поведением.

Достаточный план core-проверок — адресные cases существующего production-path
harness для атомарного ingress/версий, exact output bytes, разных cancel/retry
правил, continuation/generation и отсутствия duplicate output при backpressure.
Это не новая broad suite. Runtime/native evidence фиксируется после реализации
на Linux, SDL запуски невидимо по `tests/README.sv.md`. Подготовка документа
не заявляет ни test PASS, ни software/OpenGL evidence.
