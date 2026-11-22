# C013 — обязательная сверка native карты с HTML-макетом

Статус: **accepted — scoped Linux/Xvfb**, 2026-11-17.
[Решение пользователя](../../sv-stage-c013-acceptance.md); сохранённые отсрочки
и ограничения сравнения ниже остаются действующими.

По прямому запросу пользователя сверка обязательна для задач
[004](SV-C013-004-native-map.md) и [005](SV-C013-005-evidence.md). Это адресная
Linux visual acceptance C013; дополнительная broad suite/provider matrix не
назначается. Ни ссылки на CSS, ни core PASS, ни F6 projection её не заменяют.
Критерии ниже сохраняются; [итоговое evidence](../../sv-c013-evidence.md) содержит
реальные пары, лично просмотренные кадры, final hashes и branch limits.

## Эталон и воспроизводимость

Основной UX reference: `/home/svechnik/Projects/github_site/tomenet_interface/`:
`index.html`, `css/foundation.css`, `css/theme.css`, `css/hud.css`,
`css/cursors.css`, `app.js`, `js/features/map.js`, `map-data.js` и применимые
загружаемые dependencies/assets. До сравнения зафиксировать commit при наличии
и SHA256 реально использованных sources/assets, theme и сохранённые UI settings.
При смене эталона перепроверяется затронутый результат; старые кадры не получают
новый source SHA задним числом.

Эталон смотреть в реальном браузере, результат — в настоящем Linux native SV.
Для каждой пары записать browser/native logical client viewport (без window
chrome), physical output, OS/DPR scale, user UI scale, panel widths/visibility,
normal/big map, map font/tiles и effective resource selection. Сопоставлять
одинаковые viewport, theme и применимые настройки; если scale systems различаются,
описать соответствие logical units, а не растягивать готовый screenshot.
Fonts/assets (включая atlas и `document.fonts.ready`) должны быть загружены,
размеры — стабилизированы до capture. Сохранить применимые localStorage values
(panel widths/visibility, viewport, grid/follow, cursor theme) и закрыть demo
controls/чужие overlays. Учитывать computed theme overrides и vignette, а не
считать голый foundation.css конечным appearance.

HTML задаёт внешний вид и компоновку, behavior baseline — игровую семантику.
Демонстрационные карта/данные, движения камеры и bindings HTML не становятся
требованиями протокола. Использовать documented state mapping: static UI/map
geometry сравнивается при одинаковых настройках, показанные visual roles —
при сопоставимых данных. Не подменять native server-derived state HTML demo и
не требовать одинакового расположения случайных monsters/items или particles.
Для каждого capture записать actual map/effects state и clock/effect phase
(или явное остановленное состояние animations), чтобы разные фазы не выдавались
за appearance regression либо совпадение. Управление временем должно вызывать
тот же production effects owner; отдельное поведение только для кадров запрещено.
При отсутствии состояния в эталоне явно описать gap; не создавать approved UX
из предположения. Изменение согласованного UX/behavior вынести пользователю.
HTML map.js растягивает atlas canvas; SV сохраняет approved final-size raster
pipeline/integer cells. Не копировать CSS scaling, demo20px player @, camera
follow/pan, blocked-move timeout, viewport sliders или bindings ради похожести.
MapGrid/cell-info/map-chat/target actions не становятся новыми C013 features.

## Ограниченный обязательный набор

| Сценарий | Обязательное сопоставление |
|---|---|
| Wide + normal 66×22, UI100% | Whole client и map crop: положение/размер карты, центрирование, окружение и клеточная геометрия |
| Wide + big 66×44, UI100% | Полная сетка, пропорции и fit, нижняя половина карты, отсутствие clip/stretch |
| Small + normal 66×22, UI100% | Ручная small layout по approved policy, right hidden, границы карты с existing HUD/feed, без перекрытий |
| Один из этих сценариев при UI150% | Парные кадры при том же client viewport, recompute map fit и отсутствие clipping/размытия от растяжения старого кадра |

Конкретные wide/small размеры и их выбор записать до capture: например
1932×1208 и1024×768 logical units, если они совместимы с текущим approved layout.
Normal/big — серверный viewport по PLAY; approved small использует normal map
по CONTEXT и [решению layout](../../../.scratch/single-window-sdl3-client/issues/21-specify-surface-layouts-and-responsive-rules.md).
Согласованный explicit layout choice и его wire projection относятся к owner
настроек/сессии; простой resize или map fit сами viewport не переключают.
Small+big не является обязательным/утверждённым UX сочетанием C013.
Набор не является декартовой product/provider
matrix; другие themes/backends/scales не получают PASS без своего evidence.

В текущем основном HTML не обнаружены отдельные small-layout/UI-scale режимы.
Для small/UI150 сохранить браузерный эталон при том же client viewport и
сопоставить доступные общие appearance roles; normal-small geometry и native
UI scale дополнительно проверить по approved policy. Зафиксировать отсутствующий
counterpart и scope различий, а не объявлять режимы одинаковыми или изображать
native UI scale через недоказанный browser zoom. Кадры остаются обязательными;
нет прямого HTML oracle для отсутствующего режима. Если policy не определяет
нужное решение, affected criterion остаётся pending до уточнения пользователя.

## Что проверяется

1. Map area, её рамки/фон, отступы до соседних surfaces, центрирование/letterbox,
   полный maximum fit и пропорции клеток. Нет crop, скрытых рядов/столбцов,
   двойного scaling или наложения HUD на карту. Новые C013 layout defects
   исправляются здесь; существующие deferred C012 content findings сохраняют
   своих owners и не маскируют map geometry regression.
2. Numeric glyph identity и source colour roles сохраняются; visual density,
   map font/tiles, terrain/foreground/overlay ordering, self indicator и
   применимые map cursor/hover/focus visuals сверяются с утверждённым reference.
   Согласованный CascadiaMono UI допустим; map font независим и не подменяется
   UI font ради сходства. Legacy не pixel oracle; pixel-perfect совпадение,
   одинаковый RNG и буквальная копия demo scene не требуются.
   Проверить спокойный, focused и hover состояния, затем pointer leave/снятие
   focus: рамки/подсветка не остаются и не накапливают alpha. Визуальные target
   primitives сравнивать только если уже применимы C007; полноценный C018 flow
   не требуется. Vignette/рамка не скрывают крайние authoritative glyphs.
   Исключение17.11 по прямому решению пользователя: отдельный включаемый
   [self-highlight отложен](deferred-acceptance.md) до UX-решения и не получает
   PASS. Это не отменяет обязательный server-derived символ/позицию игрока.
3. Индикаторы привязаны к той же клетке, что draw/hit testing. Коротко проверить
   реальные pointer/focus/resize события на production consumer: центральную и
   крайние клетки, границу letterbox (не map hit), повторный fit. Не посылать
   движение/target action ради проверки read-only geometry; C018 interaction
   сюда не переносится. После resize/repaint state и one-shot effects не replay.
4. Для применимого C013 transient визуального состояния сохранить краткую
   before/during/after последовательность: промежуточная PAUSE/FLUSH submission
   видна; actual production cell update проходит под активным overlay/эффектом,
   затем снятие открывает именно обновлённый terrain/foreground. Простое
   совпадение before/after без такого update недостаточно. Static
   screenshot не доказывает temporal order; использовать existing control-path
   observation и кадры/короткую запись без нового simulator. Late C016 triggers
   и C055 audio при этом не получают PASS.

## Evidence и условие завершения

005 сохраняет реальные browser/native пары (whole frame + map detail там, где
нужно), настройки/state mapping, команды запуска, source/build/artifact hashes
и список findings с file/selector/native owner, ожидаемым/фактическим результатом
и disposition. Кадры сравниваются визуально агентом, который сообщает что лично
просмотрел; source-only или численный анализ не заменяет просмотр. Независимый
reviewer повторно смотрит финальные пары и подтверждает closure замечаний.

Native captures идут через production decoder→app/model→тот же native map
consumer 004. Сохранить lineage exact input bytes/hash → consumed order →
semantic map generation/revision/state → native submission → capture, а также
argv/binary hash и происхождение capture. Один source hash не доказывает
выполнение, картинка не доказывает ingress. Для temporal/no-replay claims нужна
отдельная bounded occurrence/submission trace, не только latest frame.
Bounded packet-fed path годится для scoped visual результата,
но явно отличается от actual connection evidence C014-005. После actual
activation подтвердить использование того же consumer/build/resources; если
handoff меняет результат, повторить затронутые пары. Готовая картинка/отдельная
test-only карта не принимаются.

004/005 нельзя закрывать как завершённые в собственной native/visual части до
сверки и исправления C013 findings на финальном source/build. После исправлений
повторить затронутые пары; failure/непросмотренные кадры остаются pending.
Отдельный core milestone допускается с явным `visual pending`, без общей
готовности 004/005. Deferred surfaces C012/C015/C018/C020/C030/C044 остаются
описанными scope differences, не new PASS и не повод заполнить их demo-данными.
Принять отклонение от утверждённого UX может пользователь; агент не объявляет
дефект согласованным исключением. Пользовательская приёмка и canonical runtime
registration остаются отдельными действиями.
