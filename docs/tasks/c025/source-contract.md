# C025 — Контракт baseline и точки подключения SV

Дата: 2026-12-10. Три независимых source-analysis: [legacy](../../../.scratch/sv-c025-analysis/legacy.md),
[production SV](../../../.scratch/sv-c025-analysis/sv-gap.md),
[canonical scope/UX](../../../.scratch/sv-c025-analysis/scope.md).
Graphify использован до поиска исходников; широкий query дал усечённый контекст,
все значимые выводы проверены по исходникам. Runtime/тесты при исходном анализе
не запускались. Это planning snapshot до реализации; текущие результаты
находятся в [отчёте](../../sv-c025-evidence.md) и [реестре6/24](implementation-evidence.json).

Authority: [stages](../../capabilities/stages.json#L30),
[manifest](../../capabilities/manifest.json),
[native ledger](../../capabilities/native-coverage.json),
[item reconciliation](../../capabilities/item-reconciliation.md).
Planning snapshot [coverage.json](coverage.json) содержит ровно6 outcomes и24
obligations: по result/lifecycle/wire/input у каждого.001–003 владеют парами
outcomes;004/005 поддерживают их без новых IDs. Canonical файлы не изменены.
Применяются CONTEXT, ADR0001–0006 и приоритет изоляции SV из AGENTS.md.

<a id="activation"></a>
## Активация и отмена

Gameplay `A` → [cmd_activate](../../../src/client/c-cmd.c#L1986);
satchel contextual `a` → тот же caller
([ветка](../../../src/client/c-cmd.c#L1224)). Uppercase `A` в satchel относится
к вставке предмета в чат, не перехватывается.

Selector разрешает inventory/equipment/eligible bags, extra/name search без
whitelist activatable. Custom books/Book of the Dead/golem scrolls/runes
остаются доступны серверной validation. Slot сохраняется независимо от UI row;
bag code `(bag_slot+1)*100+inner_slot`.

`uses_dir=0` → ACTIVATE, иначе C018/C019 direction/target → ACTIVATE_DIR.
[Senders](../../../src/client/nclient.c#L7784): opcode93+i16be slot (3 bytes)
или opcode127+i16be slot+dir byte (4 bytes), без version branch сериализатора.
Version-dependent uses_dir приходит из item model; отсутствующее старое поле
не заменяется данными UI. Legacy equip uninitialized flags уже зарегистрированы
в [SV-IMP-034](../../sv-improvements.md#sv-imp-034--инициализировать-флаги-старых-пакетов-экипировки-в-legacy).

Initial/verification/direction cancel не отправляет **пакет активации**.
Target UI мог уже отправить TARGET, поэтому запрет всех исходящих packets
неверен. No-send/parent restoration и cleanup проверяются по каждому шагу.

Ненаправленная activation из bag сохраняет chemical context
([using_subinven_item](../../../src/client/c-cmd.c#L2018)); child ITEM может
выбрать второй материал, несмотря на занятую bag surface
([Receive_item](../../../src/client/nclient.c#L3841)). Directed activation метку
не устанавливает. SV уже имеет `sv_app_item_chemical_bag`
([app](../../../src/client/sv/app.c#L2515)), но нет настоящего activation caller.
Добавить owned continuation после успешного send, не переносить globals.

<a id="use"></a>
## Общий Use и отмена

Gameplay `/` → [cmd_all_in_one](../../../src/client/c-cmd.c#L66)
([binding](../../../src/client/c-cmd.c#L459)) в обоих keysets. Selector:
inventory/equipment/bags + extra/name/tag + CHECK_CHARGED + UNPREFER_SUBINVEN.
CHECK_CHARGED влияет на name/tag resolution и поиск готовой замены, а не
означает новый общий запрет ручного выбора неготового устройства.

Порядок equipped branch до общей type-таблицы существенен:
WIELD_BOOKS book → первый matching learned skill;
WIELD_DEVICES wand/staff/rod → соответствующее устройство;
прочее → ACTIVATE/ACTIVATE_DIR по uses_dir. Equipped weapon/light не WIELD.
[Исходник](../../../src/client/c-cmd.c#L84).

Для inventory/bag, [switch](../../../src/client/c-cmd.c#L136):

| Тип | Действие | Источник c-cmd.c |
|---|---|---|
| POTION/POTION2 | QUAFF | [137](../../../src/client/c-cmd.c#L137) |
| SCROLL/PARCHMENT | READ | [141](../../../src/client/c-cmd.c#L141) |
| WAND / STAFF | direction→AIM / USE | [145](../../../src/client/c-cmd.c#L145) |
| ROD | bag всегда ZAP; inventory ZAP/ZAP_DIR по uses_dir | [152](../../../src/client/c-cmd.c#L152) |
| LITE | equipped light есть → FILL; иначе WIELD | [166](../../../src/client/c-cmd.c#L166) |
| FLASK | bag→return; inventory oil→FILL; прочие→no-op | [172](../../../src/client/c-cmd.c#L172) |
| FOOD/FIRESTONE | EAT | [178](../../../src/client/c-cmd.c#L178) |
| SHOT/ARROW/BOLT, weapons/armor/accessories/tools/instruments | WIELD | [182](../../../src/client/c-cmd.c#L182) |
| SPIKE | direction→SPIKE, без item в packet | [187](../../../src/client/c-cmd.c#L187) |
| TRAPKIT | C024 trap с выбранным kit | [215](../../../src/client/c-cmd.c#L215) |
| RUNE/CHEMICAL/BOTTLE | ACTIVATE | [218](../../../src/client/c-cmd.c#L218) |
| SUBINVEN | Browse конкретной bag | [223](../../../src/client/c-cmd.c#L223) |
| SPECIAL | no-op | [227](../../../src/client/c-cmd.c#L227) |
| BOOK/default | bag→return; matching skill, иначе ACTIVATE/ACTIVATE_DIR | [237](../../../src/client/c-cmd.c#L237) |

Skill определяется первым ID1…MAX_SKILLS-1 с совпавшим tval, ненулевыми
action_mkey и learned value; порядок UI не влияет. Выбранный item передаётся
в [do_activate_skill](../../../src/client/skills.c#L971) или do_trap, не выбирается
повторно. School/realm/generic/trap branches используют настоящие C024 rules.

Use — новый business caller над C020 spike, C021 wield/bags, C022 items и
C024 abilities. Не переоткрывать их приёмку и не повторять реализацию без нужды;
проверять передачу исходного item и возврат. C026 fire/throw/attacks здесь нет.

Initial cancel — без конечного действия; required direction cancel — без
назначенного terminal packet (target packets возможны). Child cancel сохраняет
собственную семантику: [C024 school](../c024/source-contract.md#school) Lua item
cancel может отправить ACTIVATE_SKILL с item=-1, extra false — aux=0.
Не применять универсальное правило Esc=no-wire.

Use chemical напрямую Send_activate, без legacy using_subinven_item, тогда
как explicit Activation ставит метку. Bag rod Use всегда ZAP, хотя отдельный
Zap имеет другой dispatch. Эти ветки не выравнивать молча; chemical различие
зафиксировано отдельно [SV-IMP-054](../../sv-improvements.md#sv-imp-054--сверить-дочерний-выбор-химиката-при-общем-use-из-сумки).

<a id="server-spell"></a>
## Серверный выбор заклинания: отдельный choose-only flow

[Receive_spell_request](../../../src/client/nclient.c#L3941): opcode79+i32be
book/item. item>=0 — заданная книга; item<0 — её выбор. В занятости исходный
request откладывается целиком. get_school_spell("choose", &item) использует
настоящие book_spells_num2/spell_x2/is_ok_spell, name lookup и uppercase
description; применим SFLG1_LIMIT_SPELLS. Недопустимый server index проверять
безопасно до доступа к массиву. Не предлагать неподдержанные bag books.

[get_school_spell](../../../src/client/c-spell.c#L1062) возвращает
`spell+1000*level`, выбранный item отдельно. [Send_spell](../../../src/client/nclient.c#L7855)
передаёт opcode79+i16be item+i16be spell (5 bytes), без aux/version gate.
SV сохраняет исходные wire bits с определённым преобразованием к16 битам,
не придумывает новый id/level протокол. Полный смысл больших encoded level
для незавершённого серверного consumer отдельно требует исследования.

Успешный выбор **не вызывает** cast, direction или Lua extra/item callbacks,
не отправляет ACTIVATE_SKILL. Esc/canceled book/spell consumed локально без
любого ответа; PKT_ITEM/key0/sentinel не применяются.

В текущем SV [decoder](../../../src/client/sv/protocol/server-request.c#L41)
читает item, но задаёт unavailable prompt; reply encoder не имеет SPELL case.
[C024 API](../../../src/client/sv/input/spells.h#L104) умеет supplied book browse,
но не supplied cast и server choose-only. Нужен небольшой явный result mode,
переиспользующий production school rules, без подделки C023 choice.

`PKT_SPELL` сейчас занимает generic request slot; pending блокирует
[spell pump/access](../../../src/client/sv/input/spell-application.inc#L169)
и item access, включая собственных детей.003 сохраняет request occurrence
в отдельном ограниченном owner/очереди либо явном suspend-контракте. Возможный
минимальный вариант — отдельная FIFO по образцу C021 item_requests, app token
generation/request_sequence/spell_sequence. Точный интерфейс выбирается при
реализации; глобальное снятие request guards недопустимо. Request завершается
после enqueue reply либо local cancel, не при открытии UI.

### Ограничение штатного сервера

[Send_spell_request](../../../src/server/nserver.c#L8320) существует, но вызов
в [tome_creation_aux](../../../src/server/spells2.c#L10037) — TODO.
DSS_EXPANDED_SCROLLS выключен и помечен implementation not yet done
([defines-features.h](../../../src/common/defines-features.h#L220)).
[Receive_spell](../../../src/server/nserver.c#L13997) читает ответ, проверяет и
replay'ит item, но business continuation tome_creation/mstaff_absorb — TODO.
Обычный cast C024 к этому запросу не относится.

Это уже известная [граница C022](../c022/questions.md#дочерние-запросы-read-и-use-staff).
Client decode→choose→reply/cancel можно проверить; штатный игровой эффект
не подтверждён. По [решению Q1](questions.md#q1) PKT_SPELL самостоятельно
не доделываем; SV соответствует старому клиенту. Приёмка003 проверяет эту
клиентскую совместимость, без требования завершить server continuation.
Не называть injected request полноценным server roundtrip.
Незавершённый server/level contract записан в
[SV-IMP-053](../../sv-improvements.md#sv-imp-053--определить-полный-серверный-контракт-выбора-заклинания).

<a id="integration"></a>
## Production SV, UI и lifecycle

[SvItemAction](../../../src/client/sv/input/item-action.h#L7) и
[item menu](../../../src/client/sv/ui/item-lists.c#L423) пока не имеют
Activate/generic Use. [sv_item_use_selected](../../../src/client/sv/input/item-use.c#L198)
обслуживает известный typed action C022, не all-in-one dispatch.
Добавить новые caller/sender paths внутри SV, не подключать legacy UI/globals.

Готовы C021 selector/revisions/bag generation, C018/C019 direction/target,
C022 atomic item send/backpressure, C024 Lua rules и input, C017 child prompts.
Недостают supplied-item execution entries C024 и C025 parent ownership.
Одно semantic действие для mouse/key/macro, generation и live identity
проверяются до consume/send. Backpressure удерживает подготовленный результат;
redraw/focus/resize не повторяют effects. Network/model/FILE живут во время
ввода; abort/kick/disconnect/reconnect очищают только соответствующий owner.

Scoped macro executor пока принимает главным образом G/m skill chains:
[app](../../../src/client/sv/app.c#L3255). A/... paths добавляются адресно,
с сохранением command identity, safe_macros, tail и чужих child pauses.
Arbitrary playback C053 не объявляется готовым, но текущие C025 callers не
освобождаются от своей macro policy.

UX reference: `/home/svechnik/Projects/github_site/tomenet_interface/`,
`js/features/items.js`43–50/96/410/807 и `item-use.js`. Items selector,
activation context/direction дают композицию; demo cooldown/локальный success
не подтверждают данные персонажа. Для generic Use отдельный макет не требуется:
принятый item selector и подходящие C024 children. Browse book сохраняется.

UI-kit/JSON, C data/input, no-wrap press/hold/release и Num4/8/6/2 обязательны.
Ability children сохраняют текущий стандарт help/search/abilityHelp, действие
снизу справа, book→spell focus и немедленное описание из AGENTS.md.

<a id="evidence"></a>
## Проверки и scope

Необходимый минимум существующих core checks вызывает production SV flow,
не копирует behavior в test implementation.24 obligations — не24 новых теста.
Новая suite/harness/broad matrix без предварительного согласования не нужна.
Linux — текущая платформа; Windows/MinGW/Wine deferred. Автоматический SDL
невидимо по tests/README.sv.md. Все сведения выше — source analysis, без PASS.

Для доступных activation/Use gameplay flows результат подтверждает сервер;
enqueue/send недостаточно. Для server-spell отдельно фиксируются client path,
точные wire bytes, cancel и недоступный штатный business roundtrip.
Canonical statuses не менять автоматически. C026 combat, C027 stores,
C028 chat и C053 arbitrary macros сохраняют свои owners.
