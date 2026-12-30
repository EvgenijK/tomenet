# Исправления 7, 8, 9, 11 — 2026-11-26

Production files: `src/client/sv/ui/hud.c`, `native-map.c`.
Существовавшие курсорные изменения сохранены; shared/legacy/protocol не менялись.

Воспроизведение: `red.log` — исходный готовый probe; `red-expanded.log` — тот же
production closure с дополнительным Character moving-background/readback repro.
Исправление и минимальная проверка: `green-final.log`, `probe.c`, `probe.mk`.

```bash
make -C src -f makefile.sv -f ../.scratch/sv-ui-c015-c016/fixes-ingame/probe.mk -j4 ingame-native-check
python3 tests/sv_test_display.py --mode headless -- stdbuf -oL ./.scratch/sv-ui-c015-c016/fixes-ingame/probe
```

Probe вызывает production app/HUD/native-map. Только font/render spies:
регистрируют реально рисуемый текст, whole-map outline, full-frame readbacks и
число dim layers; каждый spy делегирует настоящий SDL. Сравнение crop до/после
hover и animation используется как адресный pass/fail, не pixel golden.
`moving_background` — тестовый источник смены кадра; второй weather scenario
использует wire→production app→weather tick→native-map draw.

GREEN exit0: signed MP остаётся -9999, визуально --; обычная/huge/Character MP,
25/50 и0/50; hover title/tabs/close/shortcut при двух размерах, leave/focus lost;
Tab encoding9 и отсутствие whole-map outline; dim0/1 для modal/закрытия;
движущийся Character background и настоящий weather продолжают обновляться.

`weather.bmp/png` — диагностический capture на том же невидимом renderer.
Первый расширенный weather assertion использовал перекрытый окном crop и был
уточнён на открытую полосу карты. Результат его прежнего прогона сохранён в
`green-expanded.log`; итоговая проверка — только `green-final.log`.

Для пункта8 Local/World/Close overview реализует другой агент. Постоянные тесты
не добавлялись; общий финальный build/smoke и graphify update делает координатор.
