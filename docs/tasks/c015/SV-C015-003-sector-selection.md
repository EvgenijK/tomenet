# SV-C015-003 — выбор сектора и отмена

Статус: **accepted — Linux core/native в проверенных границах**, 2026-11-23.
Labels: enhancement

Владеет `capability.map.select-sector`, `capability.map.cancel-sector`
и result/lifecycle/allocation-checks обоих outcomes. Зависимости: 001/002.

## Работа и готовность

1. `s` переключает selector только для world overview. Directions двигают
   ограниченный selector, а не игрока. Повторный `s` и первый Esc снимают его;
   карта остаётся, второй Esc закрывает через 002. Center возвращает selector
   к marker, без лишнего MAP request в обычной bounded ветке. Предусмотренный
   макетом pointer выбор вызывает тот же semantic selector action с bounded
   coordinates; hover не выполняет action и не выдумывает metadata.
2. Вычислять world coordinates, offset и distance/colour thresholds из настоящих
   session position и MINI_MAP_POS. Сохранить baseline distance() semantics;
   не использовать Euclidean distance или demo biome metadata.
3. Source анализ Q2 выполнен: on-screen/offscreen marker, y_offset, normal/big geometry,
   pan и отсутствие marker до readiness. У активной сборки scrolling macro
   выключен: bounded selector не должен сам включать scrolling.
   Q2b закрыт пользователем: вести себя как текущий SDL3-клиент с учётом
   server versions. При выключенном scrolling macro использовать во всех
   поддерживаемых версиях `worldX = playerX + selectorX - markerX`,
   `worldY = playerY - selectorY + markerY`. Различия byte/u32/y_offset относятся
   к versioned decoder; y_offset с4.8.1.2 не включает другую selector formula.
   Сохранить baseline offset/distance/colour thresholds от этих coordinates.
   Известный offscreen случай54 вместо sender61 сохраняется как ограничение
   SDL3 baseline; исправление записано отдельно в SV-IMP-012 и не входит в C015.
   Не заменять его guessed pan/clamp tracker, новым unavailable или отдельным
   предупреждением без самостоятельного UX решения.
4. Selector — отдельный semantic overlay, не запись raster marker поверх cell:
   update клетки не сохраняет старый glyph и removal открывает актуальные данные.
   Новый MINI_MAP_POS сбрасывает прежний selector по baseline.
   Смена Local / World, semantic close, disconnect/relog отменяют selector;
   stale input не меняет новый mode/interaction или новую session.

Минимальная проверка production пути: bounded directions, `s` toggle,
center, two-step Esc, coordinates/distance и marker changes/version gates,
resize/focus/disconnect. Координаты сравнивать с активной SDL3 formula во всех
трёх marker layouts; offscreen пример проверяет сохранение baseline, а не
несогласованное исправление по sender origin. Общие случаи переиспользовать с 001/002, не расширять
suite повторением тех же проверок. Visual consumer — 005.

[Source contract и Q2](source-contract.md), [coverage](coverage.json).

## Обязательная сверка с макетом

[Visual acceptance C015](visual-acceptance.md) обязательна для обоих outcomes:
selector/marker различимы, coordinates/offset/distance читаемы, selection не
повреждает cell; toggle/center/новый marker/первый и второй Esc дают правильный
видимый результат. Проверка выполняется на actual native consumer005 в тех же
wide/small pairs и sequence; отдельную suite не создавать. Без сверки и closure
своих findings native часть003 остаётся visual pending.

## Comments

2026-11-20 — при реализации уточнено различие selector eligibility и wire kind:
сохраняется `mode1 || !PKT_DEPTH.town` текущего SDL3, включая dungeon с
`z != 0, town == 0` и floor overview. В этой ветке receive ожидает24 строки,
а не46; guard не исправляется. [Source contract](source-contract.md) фиксирует
точный случай. Это уточнение прежнего «world only», не новая formula или
включение selector scrolling.
Keyboard bounds y1..22/44 берутся из negotiated geometry, не24 floor rows;
toggle/recenter допускают actual border marker вне обычных bounds без clamp.
UI не выдумывает cells вне полученного floor grid; доступны semantic coords.

## Результат реализации — 2026-11-20

Production путь реализован. Core и actual native host проверки, обязательные
browser/native wide/small pairs, hashes и независимые reviews собраны в
[evidence C015](../../sv-c015-evidence.md). Software и OpenGL проверены невидимо
на Linux/Xvfb; canonical registration и пользовательская приёмка не выполнены.
Поздние C028/C061/C052–C054 consumers имеют явный pending scope в evidence;
их отсутствие не выдаётся за полный PASS всех21 obligations.

2026-11-23 — [принято пользователем в составе C015](../../sv-stage-c015-acceptance.md).
Исторические pending формулировки выше относятся к моменту соответствующих проверок;
точные поздние consumers и ограничения сохраняются согласно решению о приёмке.
