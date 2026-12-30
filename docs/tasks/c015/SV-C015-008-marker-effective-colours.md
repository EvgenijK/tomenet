# SV-C015-008 — effective colours marker и смысловых подписей карты

Статус: **accepted — Linux core/native в проверенных границах**, 2026-11-23.
Labels: bug

Исправляет actual overview/marker consumer существующего
`capability.map.view-overview`, `capability.map.select-sector` и
`capability.map.locate`: marker, selector result и server status. Новых
canonical IDs/obligations не создаёт, allocation7/21 сохраняется. Реализация выполнена 2026-11-21;
адресная runtime/visual проверка выполнена. Existing C007 colour core не переоткрывается
автоматически: проблема в C015 consumer, который обходит его production API.

## Подтверждённое расхождение

SDL3 `src/client/c-util.c:1003–1008` мигает TERM_WHITE/@ и затем исходным
`minimap_attr/minimap_char` через Term draw. Actual raster использует
`src/client/z-term.c:289–305` term2attr и
`src/client/main-sdl3.c:1806–1819` текущую palette `clr` (pict аналогично).
`src/client/nclient.c:6637–6645` Receive_palette при palette_animation вызывает
`main-sdl3.c:5172–5254` set_palette. Следовательно, custom white и последующие
runtime palette changes относятся также к marker, а не только к обычной клетке.

SV `src/client/sv/ui/overview.c:163–166` уже использует production
`sv_map_effects_colour` для terrain/foreground. Но marker в `:168–172` рисует
blink буквальным RGB255/255/255, а восстановление — `palette[attr%16]`.
Это palette copy из config (`sv/ui/native-map.c:47`, `:114–117`), не актуальная
effective palette. Runtime decode/model уже существуют:
`sv/protocol/rendering.c:24–28` → `sv/session/map-effects.c:105–112`.

Trigger1: custom TERM_WHITE отличается от RGB255/255/255 — blink игнорирует его.
Trigger2: runtime palette меняется — обычная клетка получает новый цвет, marker
restoration остаётся со старым. Extended/animated attr дополнительно теряет
исходную identity из-за `%16`.

Тот же дефект есть в смысловых подписях C015:

- SDL3 `c-cmd.c:618–624` рисует coordinates/offset/Dist label как TERM_WHITE,
  numeric distance — white/yellow/orange через current colour path. SV
  `ui/overview.c:203`, `:206` берёт оба из static config palette.
- Actual locate status: `src/server/cmd3.c:5181–5185` msg_print →
  `nclient.c:3346`, `:3562` Receive_message/c_msg_print →
  `c-util.c:4939` Term_putstr с TERM_WHITE/inline colours → current SDL3 clr.
  SV C015 `ui/overview.c:49–59` source_text сохраняет runs, но берёт их цвета
  из `palette[v.colors[a]%16]`; locate вызывает его в `:229–236`.

При runtime change этих ролей текст остаётся старого цвета. Это тот же C015
consumer bypass, а не требование переписать общие message/HUD consumers.

## Работа и критерии готовности

1. Оба marker состояния проходят через **существующий** effective-colour owner
   на момент кадра: TERM_WHITE для @, исходный marker attr для underlying glyph.
   Сохранить полный original attr/glyph, marker coordinates и cadence. Не
   дублировать алгоритм palette/extended attrs/flicker/options в overview.
2. Marker и обычные cells получают одинаковый effective colour для одинакового
   attr, applicable scope и state; custom base palette, разрешённые runtime
   palette updates и применимые display flags/effects учитываются одним путём.
   Действующие `palette_animation` gate и refresh markers127/128 не превращаются
   в новые palette entries; disabled updates не применяются обходным путём.
3. Применять existing auxiliary/scope semantics осмысленно; не менять C007
   colour policy. Явная анимация player marker и animated-colour attr — разные
   вещи: не вводить blanket отключение @ blink по no_flicker или новые options.
   Native selector outline/hover остаются различимыми согласно принятому UX.
4. Новая palette или applicable effect state видна без повторного MAP request,
   marker packet и пересоздания UI. Generation/session reset, renderer/resource
   changes не оставляют старый effective colour или glyph texture. Отсутствующий
   marker не создаётся, ordinary wire map остаётся доступной.
5. Selector coordinates/offset/Dist label получают актуальную TERM_WHITE роль,
   numeric distance — действующие white/yellow/orange по прежним thresholds.
   Только число окрашивается пороговым цветом; не возвращать прежний дефект
   окраски всей строки. C015 locate source_text использует текущий effective
   colour для каждого сохранённого server-authored run и default white,
   с применимым existing message scope. Оба consumer обновляются без новых
   selector actions или повторного server status. Не менять literal UX chrome,
   hover/selector outline, layout и общую политику цветов сообщений.

## Минимальная production проверка и видимый результат

Адресно дополнить existing focused production consumer check: custom white
blink и original underlying attr, разрешённый runtime palette update из actual
decode/model, тот же attr в ordinary cell и marker restoration. Минимально
доказать применимый option gate через existing colour core, без копирования
формулы в test. Проверка только `sv_map_effects_colour` не докажет исправление
UI, которое должно реально использовать этот результат.

В том же production consumer check охватить selector result и locate status:
после palette update прежние values/thresholds/runs сохраняются, их цвета
актуализируются. Не создавать отдельную suite для каждой текстовой роли.

На actual native consumer и затронутых software/OpenGL branches увидеть обе
фазы marker с custom white/runtime changed colour, читаемый world map и selector,
number-only distance и actual server status с текущими цветами;
связать кадры с production state/phase, а не случайным timing screenshot.
[Обязательная visual acceptance](visual-acceptance.md) и targeted browser/native
wide/small review сохраняются; дополняется только affected visual result, без
новой full suite или полного повтора прежней matrix. Этот bug не закрывается
историческим graphics0/default-palette PASS.007 key использует тот же current
colour owner там, где показывает baseline colour roles.

Linux обязателен, Windows/MinGW/Wine deferred. SDL автоматизация только невидимо
по [tests/README.sv.md](../../../tests/README.sv.md), без desktop fallback, звука
или пользовательского профиля; расширение checks требует согласования AGENTS.

Источник: [render audit](../../../.scratch/sv-c015-parity-2026-11-21/render-audit.md),
[общий parity audit](parity-audit.md). Код SV-local; legacy raster и shared colour
алгоритм не переписывать ради этого consumer fix.

## Техническое решение

[Проект решения007/008](technical-solutions-007-008.md), 2026-11-21: подготовлен
для review перед реализацией; runtime/visual evidence этим не создаётся.

## Реализация — 2026-11-21

Исправления внесены по [техническому решению](technical-solutions-007-008.md),
review root разрешил реализацию. `ui/overview.[ch]` использует production-derived
информацию `sv_overview_information`; actual draw применяет полный key,
отдельный current sector и existing effective colour owner. Native locate
caller передаёт current effects, static palette C015 UI больше не принимает.
Карта/legend имеют раздельные glyph caches. Legacy/shared sources не менялись.

Existing `tests/sv/overview.c` дополнен одним компактным production information
case; existing actual-host fixture — адресными palette/phase/normal-big cases.
Сборки и runtime/visual checks координирует root после интеграции параллельных
правок. Наличие исходников не означает PASS, пользовательская приёмка не дана.

## Финальная проверка оркестратора — 2026-11-21

Адресные Linux build/core/native проверки и обязательная сверка с макетом
прошли; независимые findings закрыты. [Результаты, кадры, команды и границы](../../sv-c015-followup-evidence.md).
Это готовность реализации данной задачи к пользовательскому просмотру,
не canonical registration или принятие всего этапа7/21.

2026-11-23 — [принято пользователем в составе C015](../../sv-stage-c015-acceptance.md).
Исторические pending формулировки выше относятся к моменту соответствующих проверок;
точные поздние consumers и ограничения сохраняются согласно решению о приёмке.
