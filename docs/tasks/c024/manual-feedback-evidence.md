# C024 — исправления по ручной проверке

Последующие исправления: [SV-C024-016](input-layout-evidence.md). Этот отчёт относится к первой follow-up сборке.


Дата:2026-12-09. Все семь пунктов SV-C024-015 реализованы. Обновлена текущая
Linux-сборка `src/tomenet-sv`; изменения интерфейсов видны после перезапуска.

## Ввод и legacy

Legacy читает выбор одним `inkey` внутри активного меню: `skills.c` action
selector и `c-spell.c` family selectors. В SV выбор обрабатывался на KEY_DOWN,
а парное SDL TEXT_INPUT после закрытия Abilities попадало в локальные команды
native-map раньше общего фильтра. Поэтому b открывал Browse, e — Equipment.

Теперь host использует единый `sv_native_map_input_event`: уже потреблённая
текстовая пара снимается до локальных UI shortcuts. Новое самостоятельное
нажатие b/e в игре сохраняет свои команды. [RED/GREEN диагностика и ссылки
на исходники](../../../.scratch/sv-c024-analysis/input-feedback.md).

Кнопка `@` была поиском по имени: skill action, spell или mimic power в
соответствующем меню. Она не выбирает игрока. Подпись заменена на **FIND / @**,
клавиатурный @ сохранён. Глобальный spell search при выборе книги больше не
перехватывает @/# у дочернего C021 поиска/подтверждения и spell item callback.
Отдельная regression сначала воспроизвела ошибку extra-item @, затем прошла.

## Интерфейсы

- **Mimic:** удалены сведения и глиф текущей формы. Четыре form actions слева,
  полный список powers справа; row height подстраивается в пределах JSON.
  Реальные RF_PLAYER masks формы847 Great wyrm of power дают22 powers:
  прокрутка отсутствует в проверенных1280×900 и800×600. Стрелки работают в
  обеих колонках, с повтором, отпусканием и остановкой на границах.
- **Techniques:** Cost/Failure/Info и пустая карточка удалены у melee/ranged.
  USE закреплена справа внизу окна. Выбор техники и bit identity сохранены.
- **School cast:** книга выбирается в левой панели того же окна. Отдельный
  исходный item popup скрыт; подтверждения и другие C021 children сохраняют
  своего owner. Логический шаг BOOK не потребляется автоматически: настоящие
  PRF `maaa6` и named spell macros сохраняют порядок ability/book/spell/direction.
  Добавлены реальные School/Source, статус AVAILABLE/UNAVAILABLE (BROWSE в
  просмотре), градиенты, пропорции, шрифты и responsive detail scroll из reference.
- **Runecraft:** три визуальные группы RUNES/MODE/TYPE отражают прежние четыре
  semantic steps. Первые два шага показывают две панели рун и настоящие skills.
  Таблицы mode/type получают typed Lua projection: реальные коэффициенты,
  требования и Info. Демонстрационные формулы макета не подменяют shipped rules.

Стили/размеры находятся в `lib/xtra/sv/ui/widget-settings.json`; поведение — C.
[Кадры, команды и визуальная сверка](../../../.scratch/sv-c024/ui-feedback/README.md).

## Цель мышью и клавиатура

Клик по карте во время C024 direction запускает C019 TARGET и передаёт точную
клетку существующему C018 owner. `sv_app_direction_cell` проверяет generation,
sequence, bounds и доступность клетки до начала запроса. При заполненной
выходной очереди клетка сохраняется; после свежего server cursor reply идут
TARGET confirm133 и одна activation с dir5. Старая цель не подтверждается вслепую.

Проверены также keyboard6 с dir6, keyboard*→выбор клетки мышью, правый cancel,
отсутствие эффекта за пределами карты и повторной activation после redraw/tick/
button-up. Уже активный target owner получает pointer events вместо direction.
Клавиатура и мышь используют существующие игровые и протокольные пути.

## Итоговые проверки

- Existing `sv-spells-check`: production app/engine, source pane API, school
  metadata, actual PRF book steps, child @ ownership и все прежние cases — PASS.
- Existing `sv-map-interaction-check`: полный native dispatcher, b/e SDL pair,
  mouse/keyboard targeting и прежние C023/C015 cases — PASS.
- Existing `sv-map-ingress-check` — PASS.
- Итоговый spells core с ASan/UBSan/LeakSanitizer — PASS без диагностики.
- Existing Lua core с typed rune projection — PASS с sanitizers; свежесть
  source hashes проверена отдельно.
- Невидимый UI probe с production app, wire fixtures и shipped Lua — PASS;
  итоговые hashes,21 PNG и отсутствие source/resource drift сохранены.

[Команды, hashes сборки/исходников и логи](../../../.scratch/sv-c024-followup/verification.json).
Граф зависимостей обновлён; `git diff --check` прошёл. Canonical statuses и
пользовательская приёмка не менялись.

## Границы

Новый игровой сервер и рабочее окно для автоматических проверок не запускались.
Проверки использовали dummy/software через `tests/sv_test_display.py`.
Визуальные viewport800×600 — дополнительная диагностика поверхности, не изменение
минимального размера обычного клиента. Browser surface недоступен: макет сверен
по локальным HTML/CSS/JS; browser/native pixel equality не заявляется.
Новые изменения не объявляют повторную серверную приёмку старых r10/r11:
это исторические запуски прежней сборки, сохранённые в исходном отчёте C024.
