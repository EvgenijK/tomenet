# Исправления local overview / hover / unavailable cursor

2026-11-26. Linux, production SV closure. Автоматические SDL-прогоны — только
Xvfb/software или dummy через `tests/sv_test_display.py`; рабочий экран не использован.

## 12 — локальная миникарта вне города

RED: `probe` до исправления падал на `unexpected==0`: `SV_MAP_OPEN_LOCAL`
отправлял MAP mode0. Сервер `src/server/cave.c:do_cmd_view_map` возвращает при
этом wilderness map для поверхности вне города. Это штатная семантика protocol
и legacy; менять лишь заголовок/world flag было бы неверно.

Согласованная с координатором SV-local реализация: Local вне города использует
уже полученные клетки `sv_app_map` текущего viewport (66×22 или66×44), self marker
и подпись `Current viewport`. Неполученная остальная территория не выдумывается.
World остаётся серверным обзором. В городе и dungeon Local остаётся серверным
обзором. Локальная проекция не имеет world selector/pan; прежний in-flight
world reply дочитывается в закрытый overview owner, не попадает в локальные
клетки. Locate корректно закрывается до открытия local.

GREEN `green.log`: local no MAP output, geometry66×44 и66×22, реальные main-map
клетки и self из decoded input; local/world switches, partial reply drain,
locate→local, PAUSE/ack, Escape, stale generation, unchanged town/dungeon.
`local.png` — production draw с синтетическими decoded terrain rows, стенами, деревьями, водой и self marker.
Это fixture, а не screenshot реальной игровой сессии.
`map-interaction.log` — существующий core test PASS. В нём fixture для проверки
selector/version-coordinate formula перенесена с wilderness в dungeon, а один
короткий production regression проверяет local/world/drain.

## 8 — кнопки overview

Local/World/Close: hover fill/rim по реальному текущему native mouse focus и
совпадающим click bounds; selected и keyboardfocus сохранены. При pending или
suspended hover не рекламируется. В `green.log` pixel hashes всех3 кнопок
изменяются при наведении и возвращаются после ухода.

## 13 — cold unavailable hover

Проверяемые гипотезы: lazy native handle на первом наведении; длительный HUD draw
до cursor_end (связан с11); подавление200ms busy timer. Реальный Character DUMP
переключал N1 в первом кадре, поэтому искусственный timer для unavailable не
обнаружен. До исправления cold hover24.08ms против warm13.71ms, создавался1
native cursor handle; `cursor-red.log` падает на требовании отсутствия такой
работы при наведении. PNG decoding/native allocation перенесены на первый
`sv_cursor_begin`/смену display size, с прежним caching/fallback/cleanup.

После исправления `cursor-green.log`: cold15.85ms и warm15.93ms,0 созданных
handles на наведении, cursor меняется в том же кадре. Это software/Xvfb
измерение, не гарантия физической задержки compositor/WM. После удаления blur11 `cursor-final.log` содержит два повтора: cold23.06/15.98ms,
warm15.79/15.83ms,0new handles, same-frame switch в обоих; software scheduling
разброс сохранён в evidence, а не превращён в гарантию абсолютной задержки.

`native-probe-current.c` — копия прежнего cursor/integration/native-probe.c с
двумя необходимыми изменениями harness: ожидаем prewarm N1 до подсчёта handle
на конкретном hover; прогреваем N1 до targeted TARGET failure injection.
Исторический probe и evidence сохранены. `compat.log` PASS:12 kinds,
32/40/48/64 DPI, hotspots,48busyframes+wrap,200ms wait/reset, real login/HUD,
optional failure fallback, focused/unfocused renderer destruction. Дополнительное
предсказуемое warning для N1 в fail_all scenario ожидаемо.

## Команды

```bash
make -C src -f makefile.sv -f ../.scratch/sv-ui-c015-c016/fixes-overview-cursor/probe.mk -j4 overview-fix-check cursor-compat-check sv-map-interaction-check
python3 tests/sv_test_display.py --mode virtual -- ./.scratch/sv-ui-c015-c016/fixes-overview-cursor/probe
python3 tests/sv_test_display.py --mode virtual -- ./.scratch/sv-ui-c015-c016/fixes-overview-cursor/probe cursor
python3 tests/sv_test_display.py --mode virtual -- ./.scratch/sv-ui-c015-c016/fixes-overview-cursor/native-probe-current
python3 tests/sv_test_display.py --mode headless -- ./src/.sv-build/linux/bafdc534e11c1a7cb47f/checks/map-interaction
```

Постоянные gates не добавлялись. Artwork, сервер, legacy и wire формат не менялись.
