# C015 — сравнение глобальной карты с текущим SDL3

Дата: 2026-11-21. Статус: **source audit; исправления planned; runtime parity pending**.
Labels: bug, ready-for-agent

Последующее поручение пользователя2026-11-21 выполнено:
[007–010 реализованы и проверены](../../sv-c015-followup-evidence.md), включая
обязательную сверку с макетом и независимый review. Ниже сохранён исходный
source audit до реализации; его planned/pending относятся к тому проходу.

Основание: пользователь сообщил, что SV работает без падений, но глобальная карта
не сохраняет все возможности текущего SDL3, и поручил трём агентам найти пропуски
и записать задачи по владельцам. Это не приёмка C015 и не поручение реализовать
исправления. В этом проходе меняются только документы.

## Что сравнивалось

Нормативен behavior baseline текущего рабочего дерева: `c-cmd.c:cmd_mini_map`,
`cmd_locate`, `nclient.c:Receive_line_info`/`Receive_mini_map_pos`,
`c-util.c:inkey`/`request_command`, SDL3 event/render paths и server world sender.
Проверялся весь путь SV: native event → input/action → wire → model → native UI,
а также принадлежность ещё отсутствующих consumers поздним этапам.
HTML определяет согласованный внешний вид, но не полноту функций.

Это чтение production-кода и задач, а не новый runtime или screenshot PASS.
Исторические проверки 2026-11-20 остаются evidence только перечисленных тогда
сценариев. Их успешность не подтверждает отсутствие найденных ниже пропусков.
Исходные hashes зафиксированы в
[source snapshot](../../../.scratch/sv-c015-parity-2026-11-21/initial-source-hashes.json).

Подробные матрицы с branch-by-branch ссылками на текущие исходники:

- [Receive/model/render](../../../.scratch/sv-c015-parity-2026-11-21/render-audit.md).
- [Command/input/lifecycle](../../../.scratch/sv-c015-parity-2026-11-21/interaction-audit.md).
- [Chat/capture/macros/audio и поздние owners](../../../.scratch/sv-c015-parity-2026-11-21/integration-audit.md).

Каждая матрица различает найденный production path, реальный пропуск,
согласованное отличие и непроверенную runtime ветку. Отсутствие нового source
finding не является утверждением полного runtime PASS всех вариантов.

Критерии007/008 и финальный current-stage routing010 независимо сверены с
исходниками в [source/doc review](../../../.scratch/sv-c015-parity-2026-11-21/independent-review.md).
009 отдельно перепроверен автором integration audit. Подтверждены source findings
и полнота записанных критериев в рассмотренном scope; реализации и новой
runtime/image приёмки этих исправлений пока нет.

## Пропуски и задачи

| Пропуск текущего SV | Проверяемое основание | Владелец и исправление |
|---|---|---|
| Вне selector нет отдельного текущего сектора игрока; отсутствует полный цветной ключ местности большой карты | `nclient.c:4097–4204` добавляет `Your Sector` и big-map Legend; `ui/overview.c` показывает только `@ player`/selection и общий status | [C015-007](SV-C015-007-world-map-information.md) — восстановить клиентскую информацию и легенду |
| Marker, selector result и server-authored locate status обходят текущий effective colour path | `c-util.c:1003–1015`, SDL3 `term2attr`/`clr` против `ui/overview.c:169–173`; `overview.c:49–59,169–173,203–206` использует static/literal colours; обычные клетки SV уже используют `sv_map_effects_colour` | [C015-008](SV-C015-008-marker-effective-colours.md) — согласовать marker и semantic map text с текущими palette/options/effects |
| Нативный entry отсекает незавершённые command prefixes; удержание физических arrows/keypad не повторяет навигацию; invalid locate key не отбрасывает уже queued input tail | SDL3 `request_command`, event repeat и `cmd_locate` → `bell` → `flush` против `login/native-run.c:map_entry_event`, `input/native-input.c` и map interaction WAITING | [C015-009](SV-C015-009-native-map-input.md) — production routing, контекстный repeat и invalid-input queue boundary без закрытия locate |
| `:` в overview/locate только сообщает unavailable; нет принятого chat child с возвратом | `c-cmd.c:cmd_mini_map`/`cmd_locate` против `app.c` map-active branch | [C028-001](../c028/SV-C028-001-accepted-input-history.md) — явная интеграция с map parent |
| Ctrl-T в overview/locate только сообщает unavailable; нет сохранённого снимка текущей карты | Те же baseline loops и `xhtml_screenshot` против `app.c` notice | [C061-001](../c061/SV-C061-001-capture-publication.md) — actual capture и возврат к map parent |
| Горячие клавиши music/master из overview игнорируются; отсутствует применимый bell после неверного locate-ввода | `c-cmd.c:760–763`, `:821`, `c-util.c:toggle_music`/`toggle_master`/`bell` против текущего map input | [C055-001](../c055/SV-C055-001-map-audio-shortcuts.md) — map audio shortcuts и error bell; input flush остаётся009 |
| Полный macro runtime ещё отсутствует; конкретные overview/locate policy и nested-chat resume раньше не закреплялись у принимающего owner | `c-util.c:inkey`/macro gates, `c-cmd.c:cmd_locate` и текущий ограниченный SV router | [C053-001](../c053/SV-C053-001-preference-runtime.md) — explicit map caller regression |

Полный C016 message consumer также ещё отсутствует: приём сообщений в
`session/session.c:282–303` не прекращается из-за карты, но current HUD не
потребляет `view.messages`. [C016-001](../c016/SV-C016-001-recall-file-effects.md)
закрепляет incoming messages при overview/locate, без захвата map owner и потери
recall/effects. Это существующий общий C016 gap, не новый доказанный сброс
сообщений самим map owner.

Кроме того, graphics negotiation SV не понижает неподдерживаемые выбранные
режимы по версии peer. SDL3 `c-init.c:4256–4268` делает startup downgrade,
`c-util.c:14201–14212` отвергает неподдерживаемую live смену; SV
`login/flow.c:409–413`, `protocol/login.c:355–364` и
`login/preparation.c:80–96` сохраняют requested mode как effective.
[C015-010](SV-C015-010-graphics-version-compatibility.md) исправляет текущие
startup и live adoption. По решению пользователя2026-11-21 новые работы в
принятый C011 не добавляются: весь fix остаётся в текущем C015.
[C044-002](../c044/SV-C044-002-product-font-settings.md) позднее проверяет
подключение того же исправленного поведения к продуктовому Settings UI.
Canonical ownership и приёмка C007/C011 не меняются.

007–009 исправляют собственные пропуски карты C015,010 — найденный здесь
пропуск интеграции принятых resource/preparation owners. Поздние consumers
реализуются своими владельцами, с обратной ссылкой на этот аудит. Общая запись
«будет в другом этапе» не заменяет конкретные критерии принимающей задачи.
Новые capability IDs, canonical ownership, prerequisites и snapshot 7/21 не вводятся.
007–010 поддерживают существующие outcomes, а не дублируют их allocation.

## Сохранённые решения и границы

- Local / World внутри Mini-map — согласованный entry вместо ожидания полного
  Knowledge menu. Полный Knowledge остаётся своим этапам; отсутствие его меню
  не является новым дефектом открытия world map.
- Активные SDL3 формула selector, versioned marker, исторические северные
  диагонали и выключенный `WILDMAP_ALLOW_SELECTOR_SCROLLING` сохраняются.
  [SV-IMP-011/012](../../sv-improvements.md#sv-imp-011--согласовать-северные-диагонали-overview)
  не превращаются в обязательные parity fixes.
- Orange blinking X SDL3 и утверждённая рамка selector SV могут различаться
  по рисунку при сохранении идентичности, видимости и lifecycle. Pixel-perfect
  SDL3 не является требованием. Маркер текущего сектора, selector и hover должны
  оставаться различимыми.
- Серверные terrain/staircase symbols и их видимость сохраняются из wire.
  Статический baseline Legend не является выдуманной metadata. Не добавляются
  prototype biome names, маршруты/travel, числовые оси или сведения о секторе,
  которых действующий baseline/protocol не предоставляет.
- Normal/big negotiated geometry и wide/small native layout — разные оси.
  Легенда в SDL3 включается по big-map, а не по ширине окна. Optional trailer
  не становится новым обязательным readiness gate ради клиентских подписей.
- Настройки ресурсов/отображения остаются C044–C049; C052/C054 не получают
  дублирующие задачи исполнения macro, которым владеет C053.

## Условие завершения follow-up

Проверка гипотезы graphics2 + old single-mask wire завершена source-анализом:
штатный SDL3 запрещает такой effective mode через startup downgrade/live reject.
Переносить его неинициализированный background attr как baseline не требуется.
В SV обнаружено отсутствие самих version gates; это подтверждённый integration
finding [C015-010](SV-C015-010-graphics-version-compatibility.md), а не decoder fix001.
C044-002 — поздняя продуктовая интеграция этого уже исправленного gate.
Нужны проверки границ поддерживаемых режимов на существующем production пути,
без автоматического расширения до полной old-server suite.

007–010 должны быть реализованы SV-local и проверены через production пути.
Только минимально необходимые проверки самого core; расширение suite требует
отдельного согласования. Для видимых изменений обязательна
[сверка с макетом](visual-acceptance.md), с явной фиксацией baseline-дополнений,
которых нет в HTML, и независимый просмотр финальных кадров. Linux обязателен;
автоматический SDL только невидимо через `tests/sv_test_display.py`, без звука;
Windows/MinGW/Wine отложены.

Новый итоговый evidence должен отдельно закрыть каждый finding и перечислить
поздние pending integrations. Старые captures и core PASS не закрывают новые
критерии автоматически. До этого полная функциональная/визуальная готовность
глобальной карты C015 не заявляется.
