# C013 — основная live-карта

Статус: **accepted — scoped Linux core/native**, 2026-11-17.
[Решение о приёмке](sv-stage-c013-acceptance.md), [evidence](sv-c013-evidence.md).
Canonical runtime registration — отдельный workflow; late flows/branch limits сохраняются. [Задачи](tasks/c013/README.md),
[source contract](tasks/c013/source-contract.md), [snapshot](tasks/c013/coverage.json).

C013 получает и показывает авторитетную основную игровую карту:
`capability.world.read-map`, 1 outcome / 3 obligations. Capability manifest,
native coverage и stages остаются authority; planning snapshot не меняет их
allocation, prerequisites, conditions или pending runtime statuses.

## Результат

Version-aware production decoder принимает отдельные клетки и compressed rows,
публикует только полные updates в session presentation model. Native surface
использует semantic map state, existing map renderer и эффективные resources;
UI не читает wire packets, legacy globals или Term. Сохраняются numeric glyphs,
terrain/foreground, player position, применимые overlays, clear/redraw и frame
boundaries. Обычный routed CHAR и CHAR_DIRECT различаются по baseline semantics.

Карта полностью вписывается в доступное место: normal 66×22 / big 66×44,
независимый map font, единый logical→physical transform для draw/hit testing,
integer output cells. Resize/UI scale меняют presentation и map fit, но не
изобретают world movement или server viewport negotiation. Политика map fit и
canonical raster pipeline уже согласована; нового выбора zoom/cursor не нужно.

Порядок map updates, palette/weather/status и network controls сохраняется.
PAUSE/FLUSH submit требуемого промежуточного состояния выполняется до следующего
значимого эффекта. Partial packet не меняет модель или UI; backpressure bounded,
mandatory changes не теряются молча. Repaint/read-only view не повторяет effects.

## Зависимости и границы

Canonical prerequisites: `session.read-identity`, `rendering.glyph-identity`,
`rendering.terrain-stack`, `rendering.palette`, `rendering.resize`,
`rendering.weather`. C008 controls и C011 preparation — существующие integration
contracts; они не получают новые canonical IDs. C012 HUD сохраняется при
совместной normal/big-map компоновке, его deferred acceptance не переносится сюда.

C013 создаёт собственный native map consumer production decoder/model/rendering,
который пригоден для единого session owner C014. F6 map projection и инъекция
готовой картинки не принимают этот результат. Actual connection adoption,
close/relog/full transport lifecycle принадлежат C014: перенос socket/retained
app и минимальный вызов map consumer связываются с ним без второго runtime.
Если actual handoff ещё отсутствует, bounded packet-derived consumer доказывает
только собственный путь; полный live flow и combined lifecycle остаются pending.
Результат core нельзя назвать полной приёмкой `world.read-map`.
Actual activation закреплена за [C014-005](tasks/c014/SV-C014-005-live-map-activation.md),
а не оставлена без исполнителя. Последовательность: C013 core → совместная
активация → C013 live evidence. Full C014 outcome не prerequisite core C013.
Negotiated viewport определяется отправленным PLAY и сохраняется в model;
wire bounds, presentation geometry и borrowed resource lifetimes различаются.

Existing rendering adapters подключаются к тому же ordered app ingress в003;
clock/sound-intent drain — в004. Server-projected lighting сохраняется в attrs,
local effects применяются своим owner. Late message/SOUND triggers явно
остаются [C016-003](tasks/c016/SV-C016-003-map-effect-triggers.md), audio playback —
C055: их отсутствие не даёт blanket PASS этим branches.

Overview/locate (C015), targeting interaction (C018), movement/actions (C020),
full Character (C030), полные settings editors и macro/audio recipients остаются
у своих этапов. Семантика routed updates для временно перекрытой карты сохраняется
без воссоздания legacy terminal topology. Известный неподдержанный packet другого
owner не становится no-op или unknown recovery ради прохождения map проверки.

## Проверка и готовность

По запросу пользователя обязательна [сверка с HTML-макетом](tasks/c013/visual-acceptance.md)
в 004/005: реальные browser/native пары wide normal/big, small normal и одного UI150%
сценария, documented state mapping, geometry/indicators, применимый temporal
result и независимый review финальных кадров. Собственные C013 appearance
дефекты исправляются до завершения native/visual части; core PASS записывается
отдельно и не закрывает visual pending. Это согласованный адресный набор,
не broad matrix. Отсрочки C012 и поздние interactions сохраняют своих owners.
Small использует normal map по CONTEXT; отсутствующие small/UI-scale counterparts
основного HTML сверяются в доступной части с браузером, в остальном — с approved
policy и documented gaps, без выдуманного эталона.

Минимум Linux core через production path: полные/разбитые packets и adjacent
sentinel, применимые versions/transfer widths/RLE/two-mask, границы координат,
clear/redraw/frame/control order, generation/reset/stale rejection. Один набор
обслуживает задачи 001–005; existing C007/C008/C011/C012 suites не дублируются.
Собственный native consumer обязан быть наблюдаемым, но broad visual/provider
matrix и новый harness автоматически не назначаются. Расширение проверок —
после согласования по AGENTS.md; Windows/MinGW/Wine deferred.

005 фиксирует по каждому из трёх obligations проверенные branches, exact bytes,
source/artifact references и явные pending limits, включая actual C014 lifecycle
и непроверенные Linux renderer paths. Успех software path не доказывает accelerated.
Ни один obligation не получает blanket PASS по успеху общего primitive.
Пользовательская приёмка зафиксирована в решении выше; canonical runtime
registration остаётся отдельным действием.
