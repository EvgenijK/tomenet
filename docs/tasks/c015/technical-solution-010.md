# C015-010 — техническое решение совместимости графики

Статус: **реализовано; scoped Linux core/native и image review PASS**, 2026-11-21.
Код реализован в SV; сборки и evidence координирует root после общего freeze.

Задача: [SV-C015-010](SV-C015-010-graphics-version-compatibility.md).
Оба исправления — startup и существующий live resource path — принадлежат C015.
C011 принят и не переоткрывается; C044 позднее использует тот же исправленный owner.

## Правило и единый владелец

В существующий SV `protocol/visuals.h` добавлен небольшой pure version-aware
compatibility API рядом с `sv_visual_atleast`; protocol login не зависит от
resource/SDL graphics implementation:
startup разрешает effective mode, live проверяет допустимость candidate. Сравнение
лексикографическое по всем шести компонентам версии, с включённой границей:

| Peer | Startup | Live |
| --- | --- | --- |
| `< {4,8,1,0,0,0}` | любой requested → 0 | разрешён только 0 |
| `>= {4,8,1,0,0,0}`, `< {4,9,2,1,0,0}` | requested 2 → 1; остальные без изменения | разрешены 0 и 1 |
| `>= {4,9,2,1,0,0}` | requested без изменения | разрешены 0/1/2 |

Невалидные mode/version inputs возвращают ошибку. Startup downgrade не является
live fallback: неподдерживаемый live candidate отклоняется. Protocol owner
`sv_login_set_rendering` не должен молча менять только report.graphics:
полный stack подготовлен выше, здесь неподдерживаемый mode отклоняется как
несогласованный input. `sv_login_update_rendering` проверяет тот же gate до
сериализации и `append_output`, чтобы его прямой вызов также был безопасен.

Источники: `c-init.c:4256–4268`, `c-util.c:14201–14212`;
SV seams — `protocol/visuals.h`, `settings/graphics.[ch]`, `protocol/login.c`.
Никаких новых server gates в renderer/row decoder и изменений legacy/shared.

## Подготовка совместимого stack без повторения PRF effects

Сегодня native bootstrap готовит application graphics до знакомства с peer
(`login/native-run.c:1140–1178`). Просто вызвать graphics prepare с mode0
недостаточно: `settings/graphics.c:229–234` не удаляет уже графические R/K/F/U.
Перезагрузка всего bootstrap на каждом peer также повторяет messages/actions
и может заменить текущие пользовательские macro/option значения.

Минимальное дополнение resource bootstrap:

1. После production `sv_map_font_bootstrap`, перед graphics PRFs, сохранить
   font-only visual snapshot. После graphics stage запомнить индекс retained
   preference records. Сохранять только необходимые mappings/subtileset state
   или принадлежащий bootstrap неизменяемый snapshot с явным destroy.
2. Обычный application bootstrap заканчивается прежним `global-sv.opt`.
   Requested config, приложение, effects и acknowledgements сохраняют прежнего
   владельца. Snapshot не исполняет и не создаёт второе occurrence effects.
3. Для peer с effective0 подготовить отдельный candidate из application prefs.
   В нём заменить только visual families R/K/F/U/I/m и glyph-subtileset table
   из font snapshot; затем применить visual records после запомненного индекса
   в исходном порядке. Это восстанавливает `font → global-sv.opt` без graphics
   PRFs. Expanded records вложенных includes уже сохранены loader: `%` второй
   раз не исполняется, источники не открываются повторно.
4. Этот узкий helper расположен внутри SV preferences и вызывает существующий
   `mapping_record` с исходными source/line, graphics-disabled context и тем же
   ограничением длины строки. Только R/K/F/U/I/m; S относится к keymap, поэтому
   вместе с options/A/macros/messages/actions не переприменяется. Клонирование
   сохраняет исходные effects в одном экземпляре, индексы и порядок unchanged.
   Не нужен общий replay/runtime preference механизм.
5. Effective1 из requested2 не требует повторных PRFs: определения, sheets,
   subsets и raw geometry одинаковы. Нужен независимый prepared graphics owner
   с mode1, построенный из immutable текущего owner существующим механизмом
   `sv_graphics_reprepare`/его внутренним clone. В mode входит generation key;
   renderer caches не разделяются. Не менять mode application owner на месте.
6. Effective0 получает самостоятельный off owner existing prepare API поверх
   уже восстановленного font candidate; имя отчёта — `NO_GRAPHICS`.
   Font metrics/filter/outline/cache policy остаются действующими.

Новый helper должен атомарно вернуть preference candidate, graphics owner и
`SvMapFont` с definitions; failure уничтожает candidate целиком. Supported mode
может пользоваться существующим stack без лишнего clone. Если выбранный font
не дал usable font snapshot, применять существующую явную resource error policy,
а не создавать guessed glyphs или принимать mixed stack.

## Attempt и preparation ownership

Добавить явный attempt-owned compatible resource state в `SvLoginAttempt`.
Он хранит эффективные preferences/map-font/graphics, ownership flags и короткую
диагностику compatibility. Исходные `flow->options` продолжают обозначать
application requested stack: их нельзя перезаписывать fallback pointers.

При создании login после contact version (`flow.c:409–413`), до PLAY/setup/report:

1. Разрешить compatibility из фактически подготовленного application mode.
   Requested profile остаётся отдельно в `client_config`; ранее resource-failed
   graphics0 не включается заново лишь потому, что профиль просил graphics2.
2. Подготовить attempt stack описанным ресурсным seam и проверить результат
   `sv_login_set_rendering`. Нынешнее игнорирование возвращаемого результата
   убрать. Никакой публикации половины candidate.
3. `sv_preferences_character` (`flow.c:469`) получает effective application base;
   character overlay выполняется один раз поверх него в прежнем порядке.
   Из полученных definitions обновляется login перед PLAY и birth continuation.
4. `sv_preparation_create` копирует effective map-font/mode/name из attempt,
   application effects snapshot получает совместимые visual mappings без новых
   occurrences; character prefs уже согласованы. Report, transfer width,
   `play_wire`, startup decoder, effects mode и `p->graphics` описывают один stack.
   Requested resources snapshot по-прежнему берётся из исходного config.
5. Actual native binding использует `p->graphics` и реально выбранный map font
   (шрифт не меняется от mode downgrade), без нового вычисления compatibility.
   В move-once handoff нельзя слепо перезаписать `retained->graphics` application
   requested owner, как сейчас делает `native-run.c` при adoption.

Attempt owner живёт до освобождения preparation: retained preparation удерживает
flow. Application-owned live цикл сначала уничтожает native map/preparation,
затем attempt resources. Для retained-handle teardown также обеспечить порядок
`native consumer → attempt graphics/preferences → flow`, без double-free
application owner, заимствованных ресурсов и resources при failed setup.
Новая generation всегда стартует с application requested stack. CFG/autosave
и пользовательские resource references не меняются.

## Текущий live путь

`apply_map_font` в `native-run.c` готовит fresh font candidate. Explicit
requested graphics candidate проверяется на совместимость до resource loads,
публикации и wire; direct `sv_login_update_rendering` проверяет тот же gate.
Функция зарегистрирована callback у font selection; current host вызывает
`sv_font_editor_event` только в endpoint loop. Contact и post-PLAY live loops
не показывают этот editor. Поэтому post-PLAY font-only preview не объявляется
ныне доступным или проверенным пользовательским сценарием. Подключение такого
продуктового editor и сохранение actual effective mode при font-only preview
остаются существующей интеграционной задачей C044. Текущие startup downgrade,
callback/direct live compatibility guards реализуются сейчас в C015.

Unsupported candidate возвращает ясный error text, оставляя прежние preferences,
definitions/report, graphics pointer/generation, decoder/effects, map rows,
selector, parent/focus неизменными. После ошибки editor остаётся usable.
Cancel восстанавливает подготовленный исходный stack без повторного PRF load.
Font Save не превращает session compatibility fallback в сохранённый profile
graphics choice. C044 использует этот же gate и resource owner, не копирует его.

## Минимальные проверки и обязательная сверка с макетом

Адресно расширить existing `tests/sv/graphics.c` и необходимый существующий
preparation/handoff case, без новой полной suite или нового server simulator:

- Production resource candidate + report/prefix: peer непосредственно ниже
  4.8.1 → font definitions/off, ровно 4.8.1 → standard; непосредственно ниже
  4.9.2.1 → standard, ровно 4.9.2.1 → dual. Проверить также ненулевые 5/6
  компоненты около границ, unchanged requested config и next supported attempt.
- Font snapshot + global overlay + character overlay сохраняют final glyph
  precedence, индексы one-shot effects и counts не дублируются. Это вызов
  production resource seam, не отдельная модель поведения в тесте.
- Direct live unsupported API: отсутствие новых output bytes и прежние
  definitions/report/prefix; supported font/resource update остаётся рабочим.
- Existing native handoff реально использует effective owner и off/standard
  font/tile result, а не только число в report. Failure/cleanup не оставляют
  pointers на уничтоженный attempt.

Сверка с [visual contract](visual-acceptance.md) обязательна: адресные wide/small
native кадры affected effective mode и fallback/reject feedback; карта, selection
и focus остаются читаемыми. Макет задаёт внешний вид текущей surface/editor.
Compatibility-specific состояния в HTML отсутствуют: отмечаются как baseline
дополнение, а не фиктивно совпавшая browser пара. Не добавлять новый Settings UI
или новый широкий screenshot harness ради проверки.

Linux; автоматический SDL только invisible dummy/Xvfb через существующие entry
points/[обвязку](../../../tests/README.sv.md), audio dummy, отдельный test profile.
Source/core/native evidence разделять; simulated boundary inputs не объявлять
реальным old-peer round trip. Финальная реализация требует root review,
независимого просмотра affected captures и обновления существующего графа.

## Реализованные seams и запуск проверок

- `sv_visual_graphics_mode/supported` — один version gate.
- `SvGraphicsBootstrap.font_base/tail_record` — immutable font snapshot и
  граница уже expanded post-resource records.
- `sv_preferences_font_visuals` — only-visual projection без файлов/новых effects.
- `SvGraphicsSession` — независимый compatible owner с atomic prepare/dispose.
- `SvLoginAttempt.rendering` и `sv_login_flow_render_*` — attempt ownership и
  общий доступ из preparation; teardown сбрасывает textures до native renderer.
- Native move больше не заменяет compatible pointer application requested owner.
- Existing `tests/sv/graphics.c` дополнен четырьмя boundary cases; supported
  последующий mode2 проверяет отсутствие переноса предыдущего downgrade.
- Existing first-session `c011-preparation` с `SV_C015_GRAPHICS_COMPAT=1`
  использует controlled peer4.9.2.0: requested2/effective1, двухбайтный LOGIN,
  прежний 16-bit identity mode и старый audio report. Этот вариант не гоняет
  unrelated modern deferred-prefix/file sequence. Это C015 regression existing
  harness, не новая работа в принятом C011.

Runtime команды и актуальные результаты после freeze записываются root в C015
 evidence. Direct invocation first-session binary с isolated profile/library и
case `c011-preparation` обязательно проходит через `tests/sv_test_display.py`;
общий Python `--case c011-preparation` раскрывает весь прежний набор и здесь
не требуется. Broad suites и проверки рабочего экрана не запускаются.

2026-11-21 — root сообщил PASS production build и focused graphics core.
Первый actual compatibility peer case подтвердил 4.9.2.0, requested2/effective1,
но затем capture ошибочно вызывал map-only live runner для identity preparation
surface. Проверка исправлена: existing native-controls wrapper вызывает
привязанный production `draw_preparation` с настоящим handoff view и existing
RenderPresent capture. Это не old-peer world-map round trip; повтор native
case и независимый image review остаются обязательными. Исходный failed artifact
сохраняется как неуспешная попытка, не переписывается в PASS.

## Адресная native проверка effective raster и сохранения selection

После review identity-only capture признан недостаточным для map resource
consumer. Подготовлен дополнительный вариант **того же существующего C015
host sequence**, без нового simulator/harness/UI:

`SV_C015_GRAPHICS_COMPAT=1 SV_C015_NATIVE=1`, existing case `c013-live`.
Peer advertises4.9.2.0; requested graphics2 действительно проходит startup
compatibility до effective1. C015 fixture использует 16-bit старый identity
mode, single-mask rows, существующую peer-negotiated transfer width и old audio
report. На основной карте добавлен небольшой блок shipped tile306 через
настоящий wire glyph; game-initial ждёт его получения. World rows сохраняют
baseline ASCII. Это controlled peer, не настоящий legacy server process.

На actual world selector60,10 consecutive production native frames дают
`graphics-before-reject` и `graphics-after-reject`. Между ними direct production
`sv_login_update_rendering(...mode2...)` возвращает UNSUPPORTED. Проверяются
unchanged app generation/context, interaction epoch/selection/result, все world
cells (digest), rows/revision, main-map revision, focus, actual graphics pointer
и resource generation, prefix graphics/transfer width, pending login/app output
и прежний local notice. Никакое отсутствующее продуктовое reject UI не
инсценируется. Final exact command counts прежние:10 MAP/3 LOCATE, профиль
сохраняет requested graphics2.

План адресных actual captures: software wide/small и доступный существующий
OpenGL consumer. Подготовка проверки не означает её PASS: сборку, запуски,
привязку hashes и независимый image review координирует root.

## Итог реализации

Техническое решение реализовано и проверено после root review. Исходный
план и комментарии ниже/выше сохраняют историю; актуальные результаты,
closure замечаний и границы — в [follow-up evidence](../../sv-c015-followup-evidence.md).
