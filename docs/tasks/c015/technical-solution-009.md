# C015-009 — техническое решение native map input

Статус: **реализовано; scoped Linux core/native и image review PASS**, 2026-11-21.
Задача: [SV-C015-009](SV-C015-009-native-map-input.md).

Решение уточнено по production sources после Graphify query. Нормативны
AGENTS.md, CONTEXT.md, ADR0001–0006 и [source contract](source-contract.md).
При подготовке решения код/проверки/captures не менялись. После review root
описанные изменения внесены; сборка, runtime и visual evidence ещё pending.
Все исправления остаются в текущем C015; принятые этапы не переоткрываются.

## Один resolver, ограниченный consumer входа

`login/native-run.c:map_entry_event` сейчас вызывает query
`app.c:sv_app_map_entry_key` на копии keymap. Prefix возвращает WAITING и
теряется до настоящего `gameplay_key`. Просто разрешить любой следующий key
после prefix недостаточно: существующий `gameplay_key` может исполнить другую
local command или raw gameplay command, которые live host пока не принимает.

Ввести ограниченный application entry `sv_app_map_entry_physical` рядом с
`sv_app_physical`, использующий общий внутренний production путь physical
resolution и `sv_keymap_key`. Внутреннему dispatch передавать признак
`map_entry_only`; общедоступный gameplay API сохраняет прежнюю семантику.
В ограниченном режиме GAME:

- physical binding разрешается существующим `sv_input_physical` ровно один раз;
- C005 keymap владеет настоящим continuation `\`, `^`, `\^` и сохраняется при
  WAITING; никакой второй prefix state machine в host не появляется;
- завершённые M/L передаются существующему `sv_app_map_action`;
- прежний явно разрешённый direct Ctrl-R сохраняется только при key18,
  resolved command18 и отсутствии prefix; custom remap/prefixed completion
  не расширяет разрешённый набор команд;
- Escape завершает/отменяет continuation; прочий окончательный результат
  потребляет prefix и возвращает WAITING без local-command pending/raw send;
- BACKPRESSURE/BUSY до принятия occurrence сохраняют before-state для retry;
  действие, уже принятое map owner с pending retry, повторно не разрешается.

`sv_app_map_entry_key` остаётся query: true для доступного prefix start,
continuation при непустом настоящем prefix или завершённого M/L. Он только
решает, следует ли доставить SDL occurrence, и не мутирует keymap. Его
физическая preflight resolution не исполняет actions. Unsupported continuation
намеренно доставляется ограниченному consumer, чтобы prefix был потреблён.

Native adapter должен выбрать ограниченный consumer только для GAME в actual
live host. Практичный небольшой seam — `SvNativeInput.map_entry_only`, default
false после begin, устанавливаемый в `live_native_input` непосредственно перед
вызовом обычного `sv_native_input`. Так существующий production adapter и его
instrumentation сохраняются; pregame/request/general-core callers не меняются.
Для map/request/quantity/temporary contexts флаг ничего не ограничивает:
приоритет их существующих владельцев остаётся прежним.

Prefix принадлежит действующему GAME input owner. Существующие pause/session
reset уже очищают его. Дополнительно очищать при фактической передаче input
request/quantity/map/temporary owner и на потере native focus; suspend/resume
самого map interaction не отменяет карту. Для focus host вызывает маленький
application cancel-prefix API, не меняет private keymap из UI. Смена owner
не должна внезапно завершить старый prefix после возврата к GAME. Свежий prefix
после возврата работает. Принятый command prefix сам по себе не меняет map epoch
и не требует нового SDL timestamp boundary.

## Повтор direction после binding resolution

Фильтра два: `input/native-input.c` отбрасывает repeat до encoding, а
`input/key-encoding.c:sv_physical_key` тоже возвращает false для repeat. Снять
только первый фильтр недостаточно. Глобальное включение repeat encoder не нужно.

В native adapter repeat допускается только при действующем несuspended
OVERVIEW/LOCATE owner, без pause/request/quantity/temporary child. Для такого
кандидата создать локальную копию KeyboardEvent с repeat=false и передать
существующему encoder; исходный occurrence остаётся repeat. Никакого изменения
общего encoder для остальных consumers.

Повтор направить в отдельный application consumer `sv_app_map_repeat_physical`,
разделяющий с обычным `sv_app_physical` binding resolution, backquote
normalization и существующий fallback стрелок/keypad. Разрешение использует
тот же prompt=true macro policy; command macro не обходится fallback. Сейчас
WAITING не различает unmatched trigger и запрещённый command binding, поэтому
общий physical resolver должен также сообщать matched/blocked disposition:
добавить узкий detailed resolver с этим output в input/input.[ch], оставив
existing wrappers с прежними result semantics. Fallback разрешён только для
unmatched unmodified special trigger, а не для matched-but-disabled macro.
Этим же detailed path пользуются обычные map keys и repeat keys; алгоритм
поиска binding не копируется в app. После
resolution разрешается только semantic DIRECTION по текущему map context.
Не распознавать направление только по hardware scancode: пользовательский
binding может превратить стрелку в close, а иной trigger в direction.

Чтобы не скопировать rules из map-interaction, выделить внутри этого модуля
side-effect-free классификацию key→action/argument. И обычный key consumer, и
repeat consumer используют её. В locate применяются keymap.directions и
приоритет close/M, в overview прежние digit/vi directions; center/toggle/close
остаются отдельными actions. Обычный invalid locate key отмечается отдельно,
а отфильтрованный недопустимый repeat не создаёт bell/flush.

Printable KEY_DOWN без Ctrl/Alt остаётся подавленным до dispatch: printable
повтор приходит через TEXT_INPUT. Для numpad с NumLock и парным TEXT_INPUT
сохраняется тот же выбор единственного пути, что при первом нажатии.
Не разрешать repeat Escape, M/L, selector toggle, center, entry или lifecycle.
Парный printable repeat KEY_DOWN/TEXT_INPUT помечается в live host даже до
restrictive GAME gate; его TEXT_INPUT проходит direction-only consumer.
Классификация сохраняется при BP/retry. NumLock keypad pair потребляется
только в том же window/context/map epoch; новый keydown/owner/pause/focus
не оставляет подавление чужого текста.
`ui/overview.c:sv_overview_ui_event` обрабатывает Tab/Return раньше adapter:
там повтор этих controls поглощается без смены focus/activation. Direction
KEY_DOWN с repeat не должен быть съеден этим guard.

Map owner продолжает владеть одной принятой pending action; native pending
хранит одну ещё не принятую occurrence с generation/context/request/pause/
map epoch/timestamp. При BUSY/BP она повторяется без rebind в новый owner.
Новый queue, debounce interval или искусственные повторные sends не вводятся.

## Invalid locate — явная граница keyboard tail

В `sv_map_interaction_key` unknown locate key сейчас возвращает WAITING.
Baseline bell безусловно вызывает flush даже при выключенном SOUND. Возврат
WAITING не выражает flush, поэтому нужен явный application-visible результат.

Добавить generation-scoped монотонный `input_discard_sequence` в
SvMapInteractionView. Увеличивать только когда actual locate owner принимает
неизвестный разрешённый key без direction после child/close/M precedence.
Обновить revision и view через существующий app publish. Overview unknown key
не меняет sequence. В pointer/repeat candidate queries sequence не изменяется.

`sv_native_input` сравнивает sequence до/после собственной доставки. При новом
значении в той же generation и актуальном locate owner он:

1. Очищает SDL KEY_DOWN/KEY_UP и TEXT_INPUT из уже накопленной очереди;
2. Сбрасывает sticky latch и устанавливает новый since_ns;
3. Завершает текущую occurrence без retained retry.

Mouse/window/network events не очищаются. Map epoch и active locate не
меняются, LOCATE0/MAP/WALK не отправляются. Проверка generation/context и
request precedence происходит до доставки, поэтому stale/paused/request input
не может очистить очередь чужого owner. Новый свежий key после boundary
исполняется. Ранее отложенное событие native pending не должно пережить эту
же input epoch; существующая проверка since_ns это обеспечивает.

Нынешние single-byte binding actions исполняются атомарно и отдельного macro
tail не содержат. Full macro queue abort принадлежит C053, audible bell —
C055; новый sequence предоставляет им явную причину для дальнейшей интеграции.
Нельзя заменять flush условием ring_bell или звуковым вызовом.

## Файлы и порядок реализации

| Файлы | Изменение |
|---|---|
| input/input.[ch] | Подробный physical resolution disposition при сохранении existing API wrappers |
| input/map-interaction.[ch] | Общая классификация map key; discard sequence; direction-only consumer |
| app.[ch] | Общая physical resolution; restricted entry/repeat APIs; prefix cancel/reset по owner |
| input/native-input.[ch] | Ограниченный GAME consumer; контекстный repeat; сравнение discard sequence и SDL keyboard boundary |
| login/native-run.c | Prefix reachability query; restricted live dispatch; focus cancellation |
| ui/overview.c | Только repeat guard Tab/activation после окончания изменений автора007/008 |
| tests/sv/map-interaction.c, tests/sv/c015-native.inc и одна Hero.opt fixture line first-session.c | Минимальные случаи в существующих production checks |

Legacy/shared sources, canonical allocation7/21, selector formula, северные
wire diagonal masks, выключенный WILDMAP_ALLOW_SELECTOR_SCROLLING не меняются.

## Минимальные проверки и обязательный visual gate

Адресно расширить existing map-interaction core и actual C015 native sequence;
не создавать suite/отдельный test-only resolver. Перед SDL run прочитать
[инструкцию](../../../tests/README.sv.md); Linux, dummy/Xvfb и dummy audio,
изолированный профиль. Дополнительная широкая matrix не требуется.

- Native roguelike `\L` и `^W` проходят настоящий host gate и отправляют
  LOCATE98+5; close даёт98+0. Обычные M/L/Ctrl-W сохраняются. Unsupported
  continuation не отправляет raw/local command; cancel/owner reset не оставляет
  prefix. Core-only вызов sv_keymap_key не заменяет native evidence.
- Physical arrow/keypad first+repeat occurrences дают точное число selector
  шагов и LOCATE bytes. Overview pan проверяет bounded in-flight policy:
  один принятый action, один retained occurrence, без duplicate MAP. Явный
  binding direction→close не повторяет close, command macro не оживает.
- Printable KEY_DOWN+TEXT_INPUT даёт один action; Escape/Tab/Return/entry
  повтор не активирует новый context. Минимально переиспользовать существующие
  BP/stale owners checks, без новой lifecycle suite.
- Invalid locate key и уже queued direction не посылают LOCATE и не закрывают
  режим; свежий следующий direction работает. Marker/status/viewport не
  подменяются. Invalid overview key не очищает следующий допустимый input.

[Сверка с макетом](visual-acceptance.md) обязательна: actual locate entry через
prefix, несколько direction steps и exit→parent/focus снять на существующем
native consumer; сопоставить с действующим browser reference, personally
просмотреть images и передать независимому агенту final affected frames.
Bindings/repeats не имеют отдельного HTML состояния: их доказывает trace этого
же flow, а shell/layout/focus — изображения. Не объявлять имитацию screenshot
или C028/C053/C055 integration выполненной. Final evidence связывает inputs,
wire bytes, generation/epoch, source/build hashes и реально открытые картинки.

## Review boundaries

Новых вопросов пользователю не найдено: это перенос уже согласованного
behavior baseline. Два особенно опасных shortcuts запрещены: пропуск
произвольного continuation в общий raw gameplay dispatch и разрешение всех
repeat до определения semantic action. Runtime/visual PASS пока отсутствует.

## Выполненные изменения после review

Production seams реализованы без изменения legacy/shared или encoder.
Focused core включает prefix/cancel/Ctrl-R, arrow/keypad повтор и отсутствие
дублирования, macro policy, invalid-locate keyboard tail и bounded pan retry.
Actual native sequence расширен только с `SV_C015_INPUT_PARITY=1`: настоящий
roguelike профиль, `\\L` и `^W` через host gate, selector +3 от first/repeat/
printable pair, repeat Tab/Return/Esc без action, focus-prefix cancellation,
invalid+queued-left discard и свежий Right. Ожидаемые LOCATE bytes directions:
`5,6,6,6,0,5,6,0`; прежние 10 MAP bytes сохранены. Final capture names начинаются
с `input-`. Runtime/capture PASS не заявлен до coordinated build/run root.

## Итог реализации

Техническое решение реализовано и проверено после root review. Исходный
план и комментарии ниже/выше сохраняют историю; актуальные результаты,
closure замечаний и границы — в [follow-up evidence](../../sv-c015-followup-evidence.md).
