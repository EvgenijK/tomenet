# Дополнения после ручного просмотра — 2026-11-26

Исправлены пункты14–16. Новый ввод пользователя уточняет прежний пункт4:
нужен последний успешно авторизованный аккаунт, а не только пустой default.
Enter подтверждает форму аккаунта; персонаж выбирается отдельно.

## Реализация

- `settings/config-save.c`: узкое атомарное обновление только `nick` после
  подтверждения аккаунта. Остальные записи CFG сохраняются, protected/future
  schema не переписывается. Пароль в CFG не добавляется.
- `login/flow.c`: запись имени и обновление initial_account выполняются один раз
  после authentication. Отказ записи не обрывает игровую сессию.
- `login/account/credentials.c`: при непустом имени сразу начинается прежний
  асинхронный lookup по server/port/account. Готовая форма подтверждается Enter;
  Enter до завершения lookup запоминает подтверждение. Ручное редактирование,
  смена focus, Escape и отсутствие пароля снимают ожидание. Native runner
  сначала обрабатывает очередь ввода, затем применяет lookup, чтобы готовый
  пароль не опережал уже поступившее ручное редактирование.
- `ui/hud.c`: верх Character привязан к нормальной высоте PROFILE/SKILLS.
  RESISTS не центрирует укороченное окно ниже. Границы экрана учитываются.
- `ui/window-icon*.h`: исходная `src/client/tomenet4.png` встроена без изменений,
  используется при создании основного окна и галереи курсоров.
- SDL app identifier — `org.tomenet.sv`. `tools/install_sv_desktop.py` регистрирует
  соответствующий пользовательский desktop entry и hicolor48px icon. Это нужно
  для сопоставления системной панели Wayland, текущая сессия — Wayland.
  Ярлык проверен в /tmp, затем установлен в ~/.local/share; прежде этих файлов
  не было. Существующий пользовательский клиент не перезапускался.

## Проверки и результаты

- `credentials-red.log`: eager_lookup=0, restored=0, single_enter=0.
  `geometry-red.log`: PROFILE136.88 → RESISTS206.32.
  `icon-red.log`: standard_icon_calls=0.
- `credentials-expanded.log`: ранний lookup и single Enter PASS; отдельно
  pending Enter, manual override, missing credential, focus/cancel, пустое имя
  и явный пароль. Подменён только внешний vault provider, production editor настоящий.
- `remember-expanded.log`: последующее чтение последнего имени, сохранение других
  настроек, protected schema не меняется.
- `native-flow.log`: настоящий production endpoint/controlled peer подтверждает
  аккаунт, после чего CFG содержит это имя; остальные настройки сохранены.
- `native-auto-form.log`: настоящий экран формы читает сохранённый nick, получает
  пароль от тестового vault provider и подтверждается ровно одним Enter
  при pending lookup (`confirmation keys=1 provider_polls=2`). Затем controlled
  peer доводит текущий production startup до handoff. Явный character fixture
  используется только для теста; нового автоматического выбора персонажа нет.
- `geometry-expanded.log`: стабильный верх и обратный переход после resize,
  UI scales100/150. Настоящие HUD draw/app, не отдельный layout для теста.
- `existing-credentials.log`: прежний core editor check с UBSan PASS. Fixture Tab
  явно начинает с account focus, добавлен один минимальный one-Enter core case.
- `icon-x11-direct.log`: настоящий SDL icon → `_NET_WM_ICON`48×48, точное совпадение
  RGBA. `icon-green.log`: тот же helper назначен actual primary window.
  В первом X11 experiment исправлена только проверка sign extension32→64 в
  harness; последующий full-primary experiment проверил pixels, но wrapper cleanup
  вернул Permission denied. Поэтому PASS X11 evidence — отдельный короткий
  icon-x11 run без startup workers; actual primary hook проверен headless.
- `desktop-review.log`, `desktop-install.log`, `icon-provenance.log`: validator,
  регистрация ярлыка, обновление caches, идентичность original/embedded/installed PNG.
- `build-final.log`: Linux production build PASS. `shell-smoke.log`: штатный
  Linux Xvfb/software smoke PASS. `git diff --check` PASS.

Все автоматические SDL-прогоны были headless или Xvfb, с dummy audio.
X11/loopback sandbox restrictions обойдены только разрешённым невидимым запуском.
Физическое отображение иконки в уже открытой панели Wayland не проверялось.
Первое запоминание нового имени происходит при следующей успешной авторизации;
пароль подставляется, если он доступен в существующем системном vault.

## Команды

```bash
make -C src -f makefile.sv -f ../.scratch/sv-ui-c015-c016/followup-account-window-icon/probe.mk -j4 followup-check followup-flow followup-auto-form
python3 tests/sv_test_display.py --mode headless -- ./.scratch/sv-ui-c015-c016/followup-account-window-icon/probe credentials
python3 tests/sv_test_display.py --mode headless -- ./.scratch/sv-ui-c015-c016/followup-account-window-icon/probe geometry
python3 tests/sv_test_display.py --mode headless -- ./.scratch/sv-ui-c015-c016/followup-account-window-icon/probe remember
python3 tests/sv_test_display.py --mode virtual -- ./.scratch/sv-ui-c015-c016/followup-account-window-icon/probe icon-x11
python3 tests/sv_test_display.py --mode headless -- python3 .scratch/sv-ui-c015-c016/followup-account-window-icon/run-auto-form.py
```

Desktop association sources:
- installed SDL3 `SDL_hints.h` (SDL_HINT_APP_ID) и `SDL_init.h` (app metadata);
- https://specifications.freedesktop.org/desktop-entry/latest-single/
- installed Wayland xdg-shell set_app_id contract (desktop basename matches app ID).

Graphify update завершён:112062 nodes/277986 edges; [лог](graph-update.log).
Финальные SHA256 исходников и binary совпали с проверенной сборкой.
