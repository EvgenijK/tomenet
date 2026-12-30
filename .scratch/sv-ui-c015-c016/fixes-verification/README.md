# Проверка совместных исправлений — 2026-11-26

Пользователь поручил агентам исправить оставшиеся замечания между C015 и C016.
Новая задержка курсора недоступности зарегистрирована как пункт13.

## Результаты агентов

- Вход: [описание и evidence](../fixes-login/README.md) — 3/4/5/6.
- Игровой интерфейс: [описание и evidence](../fixes-ingame/README.md) — 7/8/9/11.
- Миникарта и курсор: [описание и evidence](../fixes-overview-cursor/README.md) —
  12/13 и кнопки overview из8.
- [Пункт10](../issues/10-failure-return-character-list.md) остаётся открытым:
  исторический текст и шаг ошибки неизвестны; recovery-код не менялся.

Вне города Local использует уже полученную карту текущего viewport, с подписью
Current viewport. Неполученная часть wilderness зоны не показывается. World,
локальный серверный обзор города/подземелья и wire формат сохранены.

## Совместная проверка

`make -C src -f makefile.sv -j4 tomenet-sv` — PASS, [build.log](build.log).

`python3 tests/sv_test_display.py --mode virtual --wm auto -- python3 tests/sv_shell_smoke.py --backend software`
— PASS, [shell-smoke.log](shell-smoke.log).

`git diff --check` — PASS. [SHA256 исходников и binary](results.json).

Graphify обновлён: [graph-update.log](graph-update.log),111974 nodes/277821 edges.
Исторические scratch parse warnings сохранены в логе.

Дополнительная сверка timeout log: сообщение `Parameter 'texture' is invalid`
создано очисткой NULL texture после корректно показанной ошибки таймаута;
настоящие render/alpha/blend calls не отказали. [Наблюдение](../fixes-login/texture-timeout-observe.log),
существующая запись в `docs/sv-improvements.md` дополнена этим подтверждением.
Причина в UI и закрытие соединения проверены независимо от финального SDL logger.

SDL-проверки использовали Xvfb/software либо headless dummy с dummy audio.
Sandbox не позволил открыть X11-сокеты; тот же invisible smoke повторён через
разрешённый запуск вне sandbox. Рабочий экран не использовался. Старый уже
открытый пользовательский клиент не перезапускался. Реальные HiDPI/Wayland/GPU
и ручная игровая оценка этим прогоном не подтверждаются; Windows отложен.

Существующий WIP курсоров сохранён; новых игровых механик не добавлено.
Постоянные gates не расширялись; в существующем map-interaction core проверена
новая локальная ветка, временные focused probes остались в scratch.
