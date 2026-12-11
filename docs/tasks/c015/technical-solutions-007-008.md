# C015-007/008 — техническое решение

Статус: **реализовано; scoped Linux core/native и image review PASS**, 2026-11-21.
Задачи: [007](SV-C015-007-world-map-information.md),
[008](SV-C015-008-marker-effective-colours.md).
Это исправления текущего C015; принятые этапы не получают новую работу.
Canonical allocation и игровые правила не меняются.

## Проверенные production seams

Graphify query `sv overview marker effective colours legend world position`
выполнен перед source search; из-за широкого результата выводы сверены
непосредственно с исходниками.

- `src/client/sv/ui/overview.c`: `geometry`, `sv_overview_ui_draw`, `glyph`,
  `source_text`, `sv_overview_ui_locate` — вся новая компоновка и исправляемые
  потребители цвета находятся здесь.
- `src/client/sv/ui/overview.h`: `SvOverviewLayout` и объявления UI API.
- `src/client/sv/ui/native-map.c:foreground` — actual caller обеих поверхностей;
  передаёт app и view, effects берётся из `sv_app_map_effects(app)`.
- `SvAppView.hud` содержит actual `SvHudDepth.x/y`; наличие поля проверяется
  `sv_hud_has(&view.hud, SV_HUD_DEPTH)`, а не ненулевыми координатами.
  `(0,0)` может быть допустимым значением.
- `SvOverviewView` уже содержит world/ready/open/rows/marker и принадлежность
  generation; `sv_overview_request_sent` очищает marker и cells нового запроса.
  `sv_overview_apply` заканчивает readiness по числу строк, trailer необязателен.
- `src/client/sv/session/map-effects.c:sv_map_effects_colour` — единственный
  production owner effective RGB; поддерживает base palette, runtime palette,
  extended/animated attrs, use_colour, scopes и применимые effects.
  `sv_map_effects_palette` уже обрабатывает option gate и refresh127/128.

Новых wire-полей, sender changes, legacy includes, глобального UI store или
копирования данных overview в отдельную модель не нужно. Изменения SV-local.
UI читает coherent presentation state на главном потоке; drawing остаётся
read-only и не посылает команды.

## 007: данные и компоновка

Ввести маленькое production-derived представление информации карты у UI owner:
флаги `current_sector_available`/`full_key`, actual player `x/y`. Оно строится
из текущего `SvOverviewView` и `SvHud`, используется непосредственно draw.
Для пригодности к одному focused core case допустима чистая функция в
`ui/overview.[ch]`; это production путь, не параллельная тестовая модель.

Информация доступна при открытой готовой world map с валидным доступным marker
и известном `SV_HUD_DEPTH`; никакой server-version cutoff или ожидания trailer.
`full_key` дополнительно требует `rows == SV_OVERVIEW_BIG_ROWS` (46).
Нельзя заменять этот gate native small/wide, текущим размером SDL window или
глобальным requested graphics mode. При mode0/wilderness это тоже world.

`Your Sector (x, y)` выводить отдельной строкой под картой; брать player coords,
не `interaction.world_x/world_y` выбранной клетки. Строка selector/hover/status
остаётся отдельной. При pan/recenter новый request может временно убрать
information до actual ready/marker; старые подписи не сохраняются как актуальные.
Marker absence/invalid marker/нет depth не блокирует карту и не создаёт `(0,0)`.

Статический key состоит ровно из 16 entries baseline. Глиф окрашивается ролью
из таблицы, объяснение — актуальной TERM_WHITE; идентичность знаков сохраняется.

| Glyph | Label | Attr |
| --- | --- | --- |
| @ | You | 1 / white |
| T | Town | 11 / yellow |
| > | Dungeon | 1 / white |
| < | Tower | 1 / white |
| . | Waste | 7 / umber |
| . | Grass | 5 / green |
| * | Woods | 5 / green |
| # | Thick woods | 5 / green |
| % | Swamp | 10 / violet |
| ~ | Lake/river | 14 / light blue |
| , | Coast | 15 / light umber |
| % | Ocean | 6 / blue |
| ^ | Mountain | 8 / light dark |
| ^ | Volcano | 4 / red |
| . | Desert | 11 / yellow |
| . | Icy waste | 1 / white |

Lake/river14 намеренно сохраняет legend SDL3, несмотря на attr6 у terrain sender.
Не добавлять clone C, combined stairs X, biome names, metadata или travel.

Компоновка сохраняет HTML appearance: overlay/surface/title, Local/World,
чёрное поле карты, компактный key, status/help, прежние border и focus roles.
Вместо фиксированных26 units для key в `geometry` заранее измерить entries
выбранным text font на9pt и текущем UI scale; переносить полные entry по
доступной ширине, резервировать все полученные строки. В них glyph рисуется
map font с его aspect, объяснение — text font. Глифы не заменяются цветными
квадратами/emoji или prototype biome icons.

Разместить key в собственной полосе **после полной сетки**, затем current sector,
затем существующие status/help. Из общей доступной высоты вычесть header,
кнопки, все key/current/status/help rows и только остаток отдать map fit.
Все80×24/46 cells и server border сохраняются, сетка равномерно уменьшается.
Не скрывать big key в small layout и не накладывать его на нижние map rows.
Размеры полос учитывать в `SvOverviewLayout`, hit testing берёт обновлённые
`cells` и не включает key/current/status. Верхние кнопки остаются прежними.

Легенда использует тот же map-font raster путь, что и cells. Если её glyph
размер отличается от cell size, держать отдельный маленький cache для legend
или разделить существующий glyph cache по назначению: иначе текущий single-size
cache очищался бы дважды за каждый кадр. Renderer/font/filter/geometry reset
инвалидирует оба. Это локальное расширение существующего UI owner, без нового
общего renderer framework.

## 008: единый источник effective colour

В `overview.c` добавить небольшой adapter `effect_colour(effects, attr,x,y,scope)`
для преобразования `SvMapColour` в SDL_Color; алгоритмы attrs/палитры туда
не копируются. Existing terrain/foreground можно направить через него.

- Marker: blink cadence остаётся `(SDL_GetTicks()/100)%6 < 3`; в первой фазе
  `glyph='@', attr=1`, во второй исходные marker glyph/полный attr. В обеих фазах
  RGB вычисляется existing owner с marker x/y и `SV_EFFECT_AUXILIARY` — точно
  той же областью, что и ordinary overview cells. Не применять `%16` и не
  подавлять явный @ blink по no_flicker.
- Current sector, key glyph/labels, selector coords/offset/Dist label и distance
  number: `SV_EFFECT_AUXILIARY`; роли1 и actual `distance_attribute` сохраняются.
  Только distance number получает threshold colour; status chrome не меняется.
- `source_text` сохраняет actual parser `sv_message_text` и его runs; каждый run
  передаёт полный attr в owner с `SV_EFFECT_MESSAGE`. `x/y` для colour query —
  документированный стабильный индекс run/строки текста, не screen pixel;
  это не main-map searchlight geometry. Default white проходит тем же путём.
- `sv_overview_ui_locate` получает borrowed `SvMapEffects *` от actual native
  caller, либо app как уже делает overview draw. Предпочтительно явный effects
  аргумент: только необходимая зависимость, отсутствие нового app coupling.
  Удалить ненужный static palette аргумент C015 UI; native-map palette остаётся
  для других потребителей. Все реальные call sites сверить поиском.

В draw не хранить RGB между кадрами и не переустанавливать base palette:
следующий кадр отражает runtime change без MAP/marker/status packet.
Existing glyph texture содержит белую coverage и current color mod на draw,
поэтому palette update не требует пересоздания glyph raster. Explicit resource
reset очищает оба cache. Scope policy C007, HUD/message общие consumers,
outline/hover и декоративные literal colours не изменяются.

## Минимальная проверка и обязательная сверка

После root review реализации использовать существующие focused entry points;
не создавать новую suite или копию поведения.

1. В существующий overview core check добавить один компактный production-info
   case: world big/normal, известные `(0,0)`/обычные coords, отсутствие/invalid
   marker, ready без trailer, новый request/close. Проверяется production-derived
   информация, которую реально использует draw; существующие protocol cases
   readiness/optional marker сохраняются.
2. Existing C015 native host sequence адресно дополнить состояниями для actual
   consumer: base custom white, runtime palette decode/model для marker attr и
   selector white/threshold number; locate status с двумя authored runs после
   palette update. Зафиксировать phase и effect state в capture metadata;
   дождаться обеих marker phases в обычном production clock без test-only API
   изменения blink. Не удовлетворяться отдельным вызовом colour helper.
3. Не расширять общую colour suite: существующий production core gate проверки
   disabled palette updates/127/128 переиспользовать. Consumer evidence должно
   показать current RGB, а source review — отсутствие обходного palette path.
4. Targeted captures: software wide big world с current+selected+полным key;
   software small **при negotiated big** с тем же полным key; normal world
   показывает current без full key. Actual small+normal отдельно не заменяет
   small+big. OpenGL — затронутые world/key/marker/semantic-text состояния,
   оба marker phases. Request prompt над new key/current полосами остаётся
   доступным; existing real host request/pause capture переиспользовать/обновить
   в затронутом состоянии. Layout result сверяется на final source/build.
5. HTML reference берётся из актуального
   `/home/svechnik/Projects/github_site/tomenet_interface/` (mini-map/locate CSS,
   JS, actual fonts). Существующие browser frames/hash можно переиспользовать,
   если source не изменился; root проверяет provenance. Новый baseline key и
   current-sector row — требуемое дополнение, которого HTML в таком виде не
   содержит. Отдельно указать эту delta и не удалять её ради сходства. Общие
   поверхности/title/buttons/status/help сравнивать с макетом непосредственно.
6. Root и независимый агент **просматривают изображения**; таблица evidence
   связывает final hashes, generation/epoch/normal-big/native layout/palette,
   phase, renderer и artifact. После visual correction переснять affected пары.
   Исторический default-palette PASS не закрывает007/008.

Автоматический SDL только invisible dummy/Xvfb по `tests/README.sv.md`, audio
только dummy, профиль временный. Linux обязателен; Windows/MinGW/Wine deferred.
Общий graph update делает root после интеграции кода, параллельно агенты его
не обновляют. Этот документ не означает runtime/visual PASS.

## Риски и граница готовности

Главные риски: ошибочно использовать small-layout вместо negotiated gate;
перепутать current/selected coordinates; потерять map border при добавлении
key; получить cache churn; исправить только marker, оставив static colours
selector/locate; тестировать helper без production consumer. Решение выше
прямо закрывает эти случаи. Полные поздние chat/audio/macros/capture consumers
остаются их будущим owner; новые баги принятого этапа попадут в текущий C015.
Открытых продуктовых вопросов по007/008 нет. До новых runtime checks и image review
их статус остаётся verification pending.

## Реализация и воспроизведение

Внесены изменения `ui/overview.[ch]`, минимальный caller `ui/native-map.c`;
existing `tests/sv/overview.c` production-info case; existing
`tests/sv/c015-native.inc` actual peer/observer и два локальных блока
`tests/sv/first-session.c`. Root добавляет existing-harness link flag
`-Wl,--wrap=sv_native_map_create`.

Root runner `.scratch/sv-c015-followup-2026-11-21/run-native.py` сохраняет новые
artifacts отдельно от исторических. Применимые варианты:

- `SV_C015_PARITY=1`, argument `wide`, software: normal local + big world,
  custom/runtime marker phases, selected/current, locate colour runs,
  prompt889 поверх готовой big карты.
- Те же env, argument `small`: normal negotiated world24, full key отсутствует.
- Дополнительно `SV_C015_SMALL_BIG=1`, argument `small`: controlled stress,
  profile остаётся wide для фактического PLAY negotiation44/overview46,
  existing-harness wrapper передаёт production `sv_native_map_create` копию
  native config с layout small. Это injected consumer configuration,
  **не** независимая продуктовая настройка и не реальный серверный сценарий.
  Actual same app/decoder/model/map effects и полный production draw сохраняются.
- `SV_C015_RENDERER=opengl`, первый и stress варианты — affected raster branch.

Все через invisible wrapper `tests/sv_test_display.py --mode virtual -- ...`,
с временным профилем/audio dummy. Runner сам строит existing first-session binary;
focused core build/run координирует root отдельно. Эти команды ещё не запускались.

`SV_C015_PARITY` задаёт CFG custom white80c0e0. После готовой centered world map
peer отправляет actual PKT_PALETTE white=e0a0c0, green=30d0b0, orange=f09848,
затем request889, без повторного MAP/marker. Observer записывает обе **фактически
отрисованные** marker phases из layout (не вычисляет ожидаемую фазу для кадра),
с source/model/effective RGB metadata. Locate status содержит default white и
inline yellow runs; второй actual palette update меняет white88ddcc/yellowee9955
без нового status и observer снимает тот же status повторно. Phase ожидание
ограничено общей существующей host timeout, новая suite не создаётся.

## Итог реализации

Техническое решение реализовано и проверено после root review. Исходный
план и комментарии ниже/выше сохраняют историю; актуальные результаты,
closure замечаний и границы — в [follow-up evidence](../../sv-c015-followup-evidence.md).
