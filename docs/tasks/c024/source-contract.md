# C024 — Контракт baseline и точки подключения SV

Дата:2026-12-09. Проверка исходников тремя агентами; production-код не менялся,
runtime не запускался. Graphify queries дали широкий усечённый контекст;
следующие выводы проверены по исходникам, а не только по графу.

Authority: [stage catalog](../../capabilities/stages.json),
[manifest](../../capabilities/manifest.json),
[native ledger](../../capabilities/native-coverage.json),
[item reconciliation](../../capabilities/item-reconciliation.md).
Точный local-only snapshot — [coverage.json](coverage.json):34 outcomes,
137 obligations (34 result,34 lifecycle,34 input,32 wire,3 option regressions).
Применяются CONTEXT, ADR0001–0006 и приоритет изоляции SV в AGENTS.md.

<a id="metadata"></a>
## Получение и хранение метаданных

[Receive_spell_info](../../../src/client/nclient.c#L3958):
`%c%d%d%d%hu%hu%hu%s` — opcode,3×i32 bitsets, realm/book/line u16,
raw attributed string. Строки и биты сохраняются, SPELL_INFO подтверждает
ACTIVATE_SKILL. [POWERS_INFO](../../../src/client/nclient.c#L3979) содержит
4×i32 RF4/5/6/0 и тоже подтверждает ACTIVATE_SKILL;
[TECHNIQUE_INFO](../../../src/client/nclient.c#L3998) —2×i32 melee/ranged,
без этого confirmation. Биты не заменяются буквами видимого списка.

В SV [temporary-passive](../../../src/client/sv/protocol/temporary-passive.c#L49)
сейчас потребляет SPELL_INFO без сохранения. TECHNIQUE_INFO/POWERS_INFO —
[receive-only stubs](../../../src/client/sv/protocol/protocol.c#L258).
[startup-prefix](../../../src/client/sv/protocol/startup-prefix.c) умеет framing,
но не заменяет consumer.001 сохраняет и pre-live/startup metadata, и live
updates, атомарность/fragmentation, raw bytes, generation/revision и reset.

<a id="dispatch"></a>
## Выбор C023, dispatch и wire

Вход gameplay `m` → `do_cmd_activate_skill` → selector C023 →
[do_activate_skill](../../../src/client/skills.c#L971).
Порядок: HARDCODE → MKEY_SCHOOL → MKEY_SPELL → generic ITEM/DIRECTION.
Hardcoded branches: mimic3, trap10, mycorrhiza20, stop21, runecraft12,
stance13, melee5, ranged6, breath18, pick-breath19. Unknown hardcoded mkey
сообщает о необходимости нового клиента без пакета.

Generic ITEM использует skill tval/inventory/equipment/UNPREFER_SUBINVEN,
затем optional direction. Итог `(mkey,item,0,dir,0,0)`, initial dir0;
cancel требуемого шага — no-send.

[ACTIVATE_SKILL sender](../../../src/client/nclient.c#L7862):
`%c%c%hd%hd%c%hd%hd` = opcode155,u8 mkey,i16be book,i16be spell,
byte dir,i16be item,i16be aux — **11 bytes**, без version branch serializer.
Dir−1 должен остаться FF, signed sentinel и rune bit patterns не clamp.
[Server receiver](../../../src/server/nserver.c#L12398) проверяет входы,
может откладывать команду по energy и нормализует некоторые dir−1→5 сам.
Send acceptance не означает успешного игрового результата.

[Свежий C023 result](../../../src/client/sv/input/skills.h#L10) содержит
kind/generation/sequence/id/mkey. Live expiration уже превращает SELECTED в
NONE без нового sequence; consumer обязан проверять актуальные ID/mkey и
learned-state. [skills_complete](../../../src/client/sv/app.c#L849) пока
очищает macro tail при chosen.002/012 подключают continuation **до этой
очистки**, потребляют выбор один раз и заменяют unavailable response.

<a id="lua"></a>
## Lua gameplay bridge

[Текущий runtime](../../../src/client/sv/lua/runtime.h) — startup data owner,
а не готовая игровая модель spell rules. Реальные Lua function bodies уже
загружаются, но player/school/get_level/stat/item/UI bindings ещё не готовы.
Static SvLuaSpell fields не заменяют вычисленные eligibility/mana/fail/info.

003 адаптирует только необходимое внутри SV: player-derived inputs из session
model, item view и typed protected calls с C-owned результатами. Не читать
legacy p_ptr/inventory/Term, не подключать весь generated w_play/lua_bind,
не добавлять успешные no-op callbacks. Локальное дублирование необходимых
C bindings допустимо ради изоляции.

Минимальные real rules: book_spells_num2/spell_x2, is_ok_spell/is_ok_spell2,
get_level/get_mana/get_power/spell_chance, info и descriptions; skill/stat/stun/
icky_wield/race/class/mana/piety inputs, фактически читаемые этими функциями.
[lua_get_level/lua_spell_chance](../../../src/client/lua_bind.c#L67) учитывают
level limit и failure corrections; wield book даёт +1 level/−5 fail.
Custom tome нуждается в xtra1…9; Telekinesis — в weight×number.
Отсутствующее обязательное значение нельзя молча заменить нулём.

[pre_exec functions](../../../lib/scpt/s_aux.lua#L1094) задают direction
(bool или function), extra и item callback. Нужен C-owned staged request/result,
который вызывает реальные rules и позволяет обычному native loop обслуживать
network/children. В загруженном shipped наборе extra Greater Identify —
[get_check2 default FALSE](../../../lib/scpt/s_divin.lua#L12), Telekinesis —
[Lua item tester](../../../lib/scpt/s_convey.lua#L146).
Current shipped def_hack boolean1/nil сравнивается с numeric0 в s_convey:
активная Telekinesis использует server PKT_ITEM и не имеет client get_item.
Настоящая альтернативная table/tester форма поддержана и проверена через
ресурсный overlay. LIMIT_SPELLS local formula compile gate включён только
под TEST_SERVER; обычный build сохраняет фактическую формулу, отдельно
передавая #/aux limit серверу. Shared guards не исправлены (SV-IMP-050).
`s_mind.lua` содержит другие формы, но сейчас не загружается c-init; анализ
этого файла не разрешает добавлять новую обязательную загрузку.
Поддерживаемые overlay functions проверяются, неподдерживаемая форма получает
явную диагностику без случайной активации. Lua pointers не переживают reload.

Chat lines формируются по print_spell_chat/print_spell_desc_chat с исходными
bytes/цветом/escaping, затем передаются явному SV sender, без legacy Send_msg
из renderer. Для описаний длиннее255 payload bytes legacy `%S` может
передать malformed frame без NUL. SV сохраняет полный текст в корректных
bounded chunks, не разрывает FF/code и восстанавливает цвет продолжения;
preflight всей очереди до первого send, retry exact-once. Legacy отдельно
SV-IMP-051. Runecraft grammar читается через typed calls/data; terminal
rcraft_prt не становится screen-scrape API.

<a id="school"></a>
## School selection и cast

[get_school_spell](../../../src/client/c-spell.c#L1062): carried/equipped
TV_BOOK, USE_EXTRA/NO_FAIL_MSG/UNPREFER_SUBINVEN; USE_LIMIT только с
SFLG1_LIMIT_SPELLS. Books из bag не обещать: server school path их запрещает.
Lua book_spells_num2/spell_x2 определяют identities. Lowercase выбирает через
is_ok_spell; uppercase описывает и продолжает выбор; Space/*/? toggle list.
Name E79 измеряется в bytes игровой кодировки, с отдельным terminator storage.

DISCRETE_SPELL_SYSTEM: suffix I…VI exact case-insensitive; без suffix prefix
и доступная старшая версия; ALLOW_DUPLICATE_NAMES сохраняет is_ok_spell2
priority. Не менять исходный порядок carried/equipped обхода UI sorting.
Disabled compile branch не считается автоматически проверенным enabled branch.
`#` level limit0…99, cancel/negative→0, без отмены всей книги; выбор возвращает
spell+1000*level и отдельно item_book.

[School execution](../../../src/client/skills.c#L1013):

- Book/spell cancel прекращает cast; flush при parse_macro&&safe_macros.
- Encoded limit сначала становится aux, spell%=1000; dir initially−1.
- Required direction cancel прекращает cast без пакета.
- Если extra callback существует, его результат **заменяет aux**, включая
  FALSE/0. Предыдущий limit может быть перезаписан — это baseline.
- Item callback cancel/no eligible item оставляет item_obj−1 и **не отменяет
  отправку**. Успешный callback задаёт настоящий slot identity.
- Итог ровно `(11,item_book,spell,dir,item_obj,aux)` один раз.

Не унифицировать эти границы в универсальную политику Esc=no-send.
Greater Identify aux0 позволяет серверу запросить item; Telekinesis item−1
имеет свой серверный результат. Полный incoming PKT_SPELL reply остаётся C025.

<a id="browse"></a>
## Просмотр книги

[cmd_browse](../../../src/client/c-cmd.c#L8969),
[browse_school_spell](../../../src/client/c-spell.c#L1257),
[store book caller](../../../src/client/c-store.c#L297).
School lowercase показывает локальное описание; uppercase **отправляет entry/
description в чат**, не вызывая локальный print_spell_desc. Space/*/? в этом
browse — invalid/retry, а не toggle списка. Empty/invalid book имеет свой feedback.
Custom tome100–102 использует xtra1…9 (stored spell+1), single-spell sval255 —
pval. Negative store identity = −(stock_index+1); empty custom store tome
сохраняет disposition STORE_EXAMINE. API/book model C024 не принимает C027
бизнес-flow. После просмотра восстановить реальный inventory/gameplay/store
caller, selection/scroll/focus, без Term_save/load. Canonical realm browse
сохраняется, но текущий is_realm_book в src/common/defines.h всегда FALSE:
эта ветка dormant, не требуется искусственно включать её или заявлять PASS.

<a id="legacy"></a>
## Realm spells и ghost

[get_spell](../../../src/client/c-spell.c#L238): server formatted line usable,
если непустая и без literal unknown; максимум9, исходный порядок сохраняется.
Lowercase index; uppercase **index+64**, реальная команда. Нет usable→−2,
cancel→−1, no-send. Realm ветка выбирает skill tval book, отправляет
(action_mkey,book,spell,0,0,0).

[Ghost](../../../src/client/c-spell.c#L857) `U` доступен ghost state,
REALM_GHOST использует тот же chooser/case. Sender GHOST113+i16 =3 bytes;
переход смерти/в ghost принадлежит другому lifecycle outcome.

<a id="mimic"></a>
## Mimic powers, form, immunity

[Selector](../../../src/client/c-spell.c#L412),
[execution](../../../src/client/c-spell.c#L663): fixed0…3 и RF4/5/6/0
bit+4/+36/+68/+100 correspondence. @ E79 — exact case-insensitive только
available innate name; safe_input/abort_prompt и fixed polymorph confirmation
сохраняются. Для server>4.4.5.10.0.0 ordinary spell-- и direction metadata;
MIMIC_LUA не означает другую selector vocabulary.

Form E40: name через реальный r_info или numeric0…2767→20000+race,
0 player,−1 previous→32767. Возврат boolean get_string игнорируется:
Esc с непустым редактированием не означает гарантированный no-send.
Missing data/name — feedback. Q1: native field имени/номера без выдуманного
learned form list.

Immunity только server>4.4.9.1.0.0: a…h→1…8
check/none/electricity/cold/fire/acid/poison/water; @ E49 ordered substring
Ch/No/El/Co/Fi/Ac/Po/Wa. Esc name выходит целиком.
Итог `(3,0,25000,c,0,0)`, не breath preference codes.

<a id="techniques"></a>
## Стойки и техники

[Stance](../../../src/client/c-spell.c#L1360): a/b/c→0/1/2,
минус→−1 previous. `(13,stance,0,0,0,0)`; Esc no-send.
[Melee](../../../src/client/c-spell.c#L1499)/
[ranged](../../../src/client/c-spell.c#L1679): correspondence32 mask bits,
даже если legacy printer показывает16; отправляется исходный bit index.
Name tables реально имеют16 entries (externs.h:139–140), а legacy @ lookup
индексирует их по всем32 bits и может читать за границами. В SV lookup bounded,
raw high bits/numeric identity сохраняются, неизвестное имя — «—» по Q1.
Legacy исправление отдельно SV-IMP-049.
@ E79 exact case-insensitive available name, defaults Sprint/Flare Missile,
name Esc выходит из flow. `(5/6,0,index,0,0,0)`.
Не применять дополнительный melee server compatibility shift поверх receiver.
Mimic-specific safe_input loop в этих selectors отсутствует: policy сохраняется
по действительному caller. Demo rank/loadout/effects не определяют доступность.

<a id="runes"></a>
## Runecraft

[do_runecraft](../../../src/client/c-spell.c#L1862),
[shipped grammar](../../../lib/scpt/runecraft.lua#L220): u32 четыре шага
rune1/rune2/mode/type, actual rcraft_max/bit/end/dir. u_prev хранит pre-choice
state, Backspace откатывает один шаг, на step0 выходит без пакета. List state
отдельно каждого шага. Required direction отменена→no-send; без неё dir−1,
STRM/SURG исключения задаёт shipped grammar.
Итог `(12,low16(u),high16(u),dir,0,0)` с точными bit patterns.

<a id="breath"></a>
## Дыхание и preference

[get_breath/do_pick_breath](../../../src/client/c-spell.c#L1992):
TRAIT_MULTI/POWER,7/13 letter choices. @ E49 source priority
Ch кроме Cha,No,Li,Fr,Fi,Ac,Po,Co,In,So,Sh,Cha,Di.
Name Esc возвращает selector, outer Esc отменяет. `(19,br,0,0,0,0)`.
Ordinary breath direction/target→`(18,0,0,dir,0,0)`, cancel no-send.

**Неопределённая legacy ветка:** для TRAIT_MULTI extended @ names читают
неинициализированные corresp[7…12]. Random value не является контрактом.
По решению [Q2](questions.md#q2--расширенные-имена-элементов-дыхания)
extended names у MULTI сохраняются с явными кодами: confusion7/inertia8/
sound9/shards10/chaos11/disenchantment12. Substring priority и прежние7/13
letter choices сохраняются; server определяет результат применения.
Legacy исправление отдельно SV-IMP-046.

<a id="items"></a>
## Trap и mycorrhiza

[Trap](../../../src/client/skills.c#L890): kit inventory/eligible bag,
затем matching load inventory/equipment/eligible bag/UNPREFER_SUBINVEN.
Bow→arrow,xbow→bolt,sling→shot,potion→POTION/POTION2/FLASK,
scroll/rune→SCROLL/RUNE,device→ROD/STAFF/WAND/CHARGE (не MSTAFF,
без проверки заряда). `(10,item_kit,item_load,0,0,0)` с encoded bag identity.
No kit/load/cancel→no-send и caller-specific safe macro flush.
Unknown subtype legacy пишет ошибку, но продолжает со старым tester:
[Q3](questions.md#q3--неизвестный-тип-набора-ловушки) фиксирует решение пользователя сохранить продолжение без фильтра типа:
inventory/equipment/eligible bag, обычная отправка slots и server validation.
Штатный legacy kit selector очищает tester (c-inven.c:2021–2025); SV задаёт
пустой filter явно. Early abort не согласован; legacy отдельно SV-IMP-047.

[Mycorrhiza](../../../src/client/skills.c#L831): FOOD mushrooms,
unknown flavour255 только is_mushroom, slime mold/прочие mushroom svals по
baseline. `(20,0,0,0,item,0)`; no fungus/cancel no-send/flush по caller.
Stop dispatch21 вызывает `(20,0,0,0,−1,0)`, без item selector.

<a id="lifecycle"></a>
## Parent ownership и scoped macros

Все flows — C-owned interaction states, не blocking UI loops. Поколение сессии,
identity и revision актуализируются перед consume/send. Busy deferral,
REQUEST_ABORT/kick, disconnect, Lua reload и backpressure не повторяют effects.
Network ingress продолжается при любом выборе; C017 child прерывает и
возобновляет нужный шаг, C018/C019 target/direction и C021 item selection
сохраняют actual caller. Resize/focus/redraw не являются новой командой.

Scoped PRF continuation идёт через002/012, включая safe_macros и реальные
cancel boundaries. Arbitrary chains/WAIT/XWAIT C053 не включаются целиком,
но их граница не освобождает текущие C024 callers от macro policy.
Late regressions: cast-school/rogue-like-commands,cast-school/safe-macros,
mimic-form/load-form-macros. Terminal icky/save-load defects не переносятся;
SV native parent восстанавливается корректно (legacy SV-IMP-048 отдельно).

<a id="ui"></a>
## Native UI и решения

Reference: `/home/svechnik/Projects/github_site/tomenet_interface/`:
`js/features/spellbook-window.js`, `mimic-powers-window.js`,
`combat-stances-window.js`, `melee-techniques-window.js`,
`ranged-techniques-window.js`, `runecraft-window.js`,
`dragon-breath-window.js`, `ghost-powers.js`, `mycorrhiza.js`, `trapping.js`,
соответствующие CSS/data/index. Используется подтверждённая композиция,
не demo facts, authorization или optimistic local outcomes.

По [Q1](questions.md#q1--отсутствующие-данные-ux-prototype-и-mimic-form)
поля без реальных данных сохраняются с «—», mimic form — имя/номер.
UI-kit общий, styles/layout в widget-settings.json; данные/поведение/ввод C.
Prototype modulo navigation уступает правилу2026-12-09: во всех списках
Up/Down press/hold/release, Left/Right при горизонтальном layout,
stop на обоих краях без wrap; навигация не повторяет CAST/APPLY/USE.

<a id="evidence"></a>
## Проверки и границы

Необходимый scoped Linux core минимум вызывает production SV path, а не
дублирует rules в тестах. Evidence137 obligations группируется по реальному
покрытию и ограничениям;137 зеркальных тестов/новая suite не требуются.
Автоматические native SDL checks невидимо по tests/README.sv.md;
Windows/MinGW/Wine deferred. Runtime при анализе не запускался.

C025: item activation/Use и incoming PKT_SPELL answer/cancel;
C026: combat actions; C027: магазинный business caller; C028: полный chat;
C041: Guide; C053: arbitrary playback. C024 реализует свои adapters/return
и не переносит найденные текущие пробелы в принятые этапы.
Canonical allocation/statuses не меняются автоматически по core PASS.

## Реализация и scoped evidence

Контракт выше сохранён как source-анализ перед реализацией. Текущие SV owners,
результаты Linux production core/native и ограничения находятся в
[отчёте C024](../../sv-c024-evidence.md) и [реестре34/137](implementation-evidence.json).
LIMIT_SPELLS читается из server_flags[1], ARCADE — из server_flags[0].
Current load_form_macros caller реализован через Receive_various и owned overlay;
общий C053 playback не объявляется завершённым. Legacy/shared scripts не менялись.
