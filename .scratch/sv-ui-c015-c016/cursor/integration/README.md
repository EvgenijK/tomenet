# Выбранные курсоры — подключение и проверка

2026-11-26. Пользователь запросил подключить весь выбранный набор и проверить
работу. Уточнение подтверждено: новые боевой выбор цели, drag и внутренний
resize сейчас не реализовывать; включить ресурсы/API и просмотр, переключение
привязать к уже существующим состояниям.

## Результат

В SV перенесены все выбранные SVG и 48 кадров металлического V3. Они
встроены в binary как PNG32/40/48/64, без runtime-зависимости от `.scratch/`.
Один renderer-owned модуль управляет всеми 12 формами, hotspot, display scale,
анимацией, fallback и cleanup. Ресурсы создаются по мере применения и
кешируются. UI/map zoom не меняют размер native-курсора.

Автоматически используются default, W2, T1, N1 и busy. N1 показывает
заблокированные кнопки создания/характеристик и недоступный DUMP. Busy —
реальные фазы contact/auth/name/play/preparation и блокирующие map/quantity
transitions с задержкой200ms. Серверный запрос ввода, PAUSE, background vault
lookup, ошибка и обычный игровой цикл сами по себе busy не включают.
Доступные кнопки и поля сохраняют соответствующий pointer.

Target, grab/grabbing и четыре resize включены в тот же модуль и проверены
как настоящие SDL-курсоры, но в обычной игре не назначены действиям, которых
ещё нет. Системная граница окна остаётся у WM. Это согласованная граница
реализации, а не заявление о появлении боевого targeting/перетаскивания.

## Просмотр

```bash
./src/tomenet-sv --cursor-preview --library "$PWD/lib"
```

Настоящие указатели переключаются при наведении на карточки, щелчок
закрепляет выбор, ←/→ перебирают формы, пробел/правая кнопка снимают
закрепление, Esc закрывает окно. Нет подключения к серверу или профилю.
[Захват окна на Xvfb](gallery.png). Изображения в карточках взяты из тех же
встроенных ресурсов; native-указатель отдельно проверен через SDL_GetCursor.

## Проверки Linux

- [Сборка](build.log): `make -C src -f makefile.sv -j4 tomenet-sv`.
- [Production native probe](native-probe.log), [сборка](probe-build.log):
  все12форм, размеры32/40/48/64, hotspot, независимость от UI scale,
  все48кадров и замыкание цикла, порог200ms/reset, реальные поля/кнопки
  endpoint/HUD, приоритет reveal над текстовым полем, disabled/DUMP,
  отказ optional-ресурсов, focus и cleanup нескольких renderer.
- [Галерея из обычного binary](gallery.log):8кадров,12форм, успешный capture.
- [Штатный shell smoke](shell-smoke.log): PASS, временные профили и ресурсы.
- [Штатный c011-controls](first-session-run.log): PASS. Текущие подробные
  [evidence](first-session/command.json) сохранены здесь; пять исторических
  tracked-логов, перезаписанных штатным entry point, восстановлены.
- [Сводка и SHA256](results.json). Newly integrated SVG побайтно совпали
  с выбранными прототипами.

Native probe линкован с обычным production closure. Подставлены только
платформенные clock/display scale и управляемый отказ создания pointer;
SDL_CreateColorCursor/SDL_GetCursor, UI и cleanup настоящие. Нет отдельной
реализации выбора курсора для теста. Новые постоянные тестовые gates не добавлены.

Воспроизведение focused probe:

```bash
make -C src -f makefile.sv -f ../.scratch/sv-ui-c015-c016/cursor/integration/probe.mk -j4 cursor-native-check
python3 tests/sv_test_display.py --mode virtual -- ./.scratch/sv-ui-c015-c016/cursor/integration/native-probe
```

Все автоматические запуски использовали Xvfb/software и dummy audio, без
рабочего экрана. Sandbox отказал в X11-сокетах, проверки повторены через
разрешённый запуск вне sandbox с тем же невидимым режимом. Реальные HiDPI,
Wayland/GPU и ручная игровая оценка не заявлены; display scales в probe
инъецированы. Windows/MinGW/Wine отложены по правилу проекта.
