# C013 — source contract и вопросы до реализации

Статус таблиц ниже: planning snapshot до реализации, 2026-11-13.
Текущее production состояние от17.11 описано в [evidence](../../sv-c013-evidence.md).
Прежние пробелы таблицы не являются перечнем текущих отсутствующих функций.
Graphify query выполнен до поиска; факты сверены с текущим workspace.

Обязательный UX contract 004/005: [visual acceptance](visual-acceptance.md).
Ссылка на HTML sources сама по себе не считается сверкой: нужны реальные
browser/native пары и закрытие собственных C013 findings по этому контракту.

Нормативны [CONTEXT](../../../CONTEXT.md), [архитектура](../../sv-architecture.md),
ADR [0001](../../adr/0001-separate-session-interactions-and-ui.md),
[0002](../../adr/0002-main-thread-state-ownership.md),
[0003](../../adr/0003-explicit-module-connections.md),
[0004](../../adr/0004-revision-based-ui-views.md),
[0005](../../adr/0005-session-scoped-work.md),
[0006](../../adr/0006-errors-and-overload.md),
[session reconciliation](../../capabilities/session-reconciliation.md) и
[settings policy](../../capabilities/settings-policy.md).

## Что переносится и что уже есть

| Код | Контракт / текущее состояние |
|---|---|
| `src/client/nclient.c`: `Receive_char`, `Receive_line_info` | Behavior baseline: numeric glyph widths, attrs, version gates, two-mask, compressed row/RLE, self indicator, direct/routed updates. Внутри есть overview/minimap branches: их полный consumer остаётся C015 |
| `src/client/sv/protocol/startup-prefix.[ch]` | Framing-only CHAR/CHAR_DIRECT/LINE_INFO для preparation retention; не semantic map decoder и не готовый gameplay consumer |
| `src/client/sv/protocol/protocol.[ch]` | Stateful ingress, supported packet dispatch, bounded buffers и controls. CHAR/CHAR_DIRECT/LINE_INFO и rendering adapters ещё не подключены к общему semantic dispatch. Capacity 1024 вмещает текущую максимальную legal row 963 bytes |
| `src/client/sv/session/map.[ch]` | Semantic cells с terrain/foreground, wipe, indicators, rows/generation/revision. Есть per-cell API; complete row publication/atomic validation нужно обеспечить в production integration |
| `src/client/sv/ui/map-renderer.[ch]`, `src/client/sv/session/map-effects.[ch]`, `src/client/sv/protocol/rendering.[ch]` | Existing C007 geometry/composition/effects и packet effects core; packet-derived map caller отсутствует. Geometry и hit testing находятся в map-renderer. Использовать owners, а не переносить legacy renderer |
| `src/client/sv/ui/font-editor.c` | Existing production вызовы map apply/draw обслуживают F6 resource projection; это не authoritative map ingress |
| `src/client/sv/login/preparation.[ch]` | Retained app, already-applied occurrences, deferred FIFO и raw tail. Decoder coverage меняет маршрут preparation. Outer generation и app_generation различаются; graphics/font/SDL lifetimes не целиком принадлежат handle |
| `src/client/sv/app.[ch]`, `session/session.[ch]` | Existing semantic app/session owner и status path C012; map/effects ещё не принадлежат SvSession. 003 создаёт единую ownership/integration, без второго runtime |
| `src/client/sv/ui/native-controls.[ch]` | Existing C008 sink/submission/pause/pacing. 001 требует настоящего map caller |

Точные тела handlers, строки и compile guards проверять при реализации.
Historical C007/C012 source tables не описывают автоматически текущее состояние.

## Решения, которые уже приняты

- Реализация преимущественно SV-local; дублирование baseline logic допустимо
  ради изоляции. Улучшения legacy/common вне текущей необходимости записываются
  отдельно в `docs/sv-improvements.md`.
- Numeric glyph identity не декодируется как Unicode text. Default/fallback,
  source colour roles и раздельные terrain/foreground сохраняются до renderer.
- Full-grid maximum fit 66×22/66×44, отсутствие отдельного map zoom и canonical
  raster pipeline нормативны. Legacy не является pixel oracle.
- C014 владеет actual adoption/close/relog; C013 не создаёт второй live loop.
  Прямой production ingress consumer не подменяет actual connection evidence.
- Отсрочки HUD C012 DA-01/06 принадлежат C014, Character — C030,
  общие settings/layout — C044. Они не расширяют C013.

## Вопросы реализации

Блокирующих продуктовых вопросов к пользователю на этапе планирования не найдено.
Ниже обязательные технические решения для 002–004, которые выводятся из baseline
и ADR; новые UX/behavior решения или расширение проверок требуют согласования.

1. Как передать negotiated `char_transfer_bytes`, wire graphics mode и viewport
   единому semantic decoder? Viewport берётся из отправленного PLAY (66×22/44,
   `protocol/login.c`, options[7]), а не из размера окна/small layout. CHAR и row
   используют один negotiated contract. Resource effective state не должен
   незаметно менять формат ещё поступающих wire packets.
2. Предел current LINE_INFO уже вычислен: `3 + 80 * (2 * (4 + 1) + 2) = 963`
   bytes при two-mask, width4 и new RLE каждого элемента. Existing 1024 достаточно;
   002 проверяет legal maximum/consumed bytes без увеличения buffer заранее.
   CHAR имеет attr→glyph, LINE_INFO glyph→attr; signed8 x/y у CHAR и signed16 row
   преобразуются явно. Wire bounds и map bounds различаются: valid off-map
   payload не malformed, отрицательные координаты не unsigned map indices.
3. Как переводятся legacy map coordinates, panel/screen routing, CHAR_DIRECT,
   self marker, clear/redraw и frame boundaries в typed map updates без Term?
   Не смешивать main-map rows с C015 overview data и C018 target interaction.
   Baseline row содержит 80 wire columns: выделить map viewport по PANEL_X/PANEL_Y.
   CHAR_DIRECT не записывается автоматически в persistent map; временная
   terminal-positioned визуализация требует semantic destination/overlay.
   Для LINE_INFO сохранить zero-foreground skip и zero-background terrain
   retention/FEAT_SOLID fallback: нулевой glyph не означает универсальное удаление клетки.
   Self bit 0x80 выделяется для CHAR/CHAR_DIRECT через Receive_char при
   version≥4.7.3; старые attrs и LINE_INFO не нормализуются этим правилом.
   Позицию игрока не угадывать по glyph.
   CHAR_DIRECT используется Go/dice, владельцы полных surfaces — C035/C034;
   нужен typed destination/retention, не выдуманный map-overlay expiry.
   Обычный CHAR также переносит projectile→FLUSH→restore: replacement/clear
   управляются сервером, local timeout не заменяет restore packet.
4. Как сохранить порядок already-applied updates, deferred exact frames и raw
   tail при расширении supports_packet? Deferred drain не означает apply;
   applied occurrence не replay; старый retained frame не откатывает новый state.
5. Где native caller получает borrowed/retained owner и вызывает тот же consumer
   до полного C014 lifecycle? Interface/ownership должны быть reviewable в 003;
   граница фактически проверенного path явно фиксируется в 005.
   Existing `sv_login_flow_take_preparation` — seam передачи, не доказательство
   уже выполненного actual handoff. Именованный owner:
   [C014-005](../c014/SV-C014-005-live-map-activation.md). C013 core → joint
   activation → live evidence; full enter-game/reconnect/quit не prerequisite
   C013 core. Resource lifetimes, tokens и sink rebinding закрепляет 003.

## Options и late effect consumers

| Источник/эффект | Обязательство C013 и граница |
|---|---|
| `SvMapEffectOptions`: flicker/palette/use_colour/weather flags | 004 передаёт текущие local options единому effects owner; draw не мутирует clock/RNG |
| `font_map_solid_walls`, wall/floor/view_lamp/view_shade lighting | Existing Send_options/setup → server (`nserver.c`, `cave.c`) → glyph/attrs. C013 сохраняет server projection, не освещает их второй раз. Full option UI/Save остаётся поздним |
| PALETTE/WEATHER/WEATHERCOL/SCREENFLASH | 003 подключает existing rendering adapters к app ingress и preparation framing, 004 — clock/renderer. Standalone C007 tests не доказывают production dispatch |
| Message→lamp-fainting; SOUND→lightning | Explicit pending [C016-003](../c016/SV-C016-003-map-effect-triggers.md), по существующей границе C007. Не blanket lighting/weather PASS от primitive |
| Weather sound outputs | Queue16/tick backpressure требует named recipient уже в 004: occurrence delivery/ack либо явный disabled/unavailable optional disposition с диагностикой. Playback pending C055; silent discard/вечный рост недопустимы |

`sv_map_effects_sound` production callers пока отсутствуют. В existing native
resource path `tick != SV_OK` завершает запуск: реальный host обязан различать
backpressure и fatal failure, не прекращать visual weather из-за отложенного audio.

Общие allocation-checks normal/roguelike/macro/prompt cancel требуют явного
disposition применимости к read-only карте. Не создавать movement/target command
ради этой формулировки; поздние interactions сохраняют свои pending owners.
При подключении indicators сверить доступный основной HTML reference по C007
source contract; отсутствующий или неоднозначный дизайн не объявлять approved.

Полные option workflows не переносятся. 004 проверяет только применимые map
consumers effective options/resources; совпадение `Consumer fixtures: read-map`
в allocation не делает все HUD options scope C013.
