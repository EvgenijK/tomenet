# C024 — Draw a Rune: оформление и переход к второй руне

Следующее изменение: [единый help и удаление DAMAGE/STATE дыхания](SV-C024-019-ability-help.md).
Решение сохранять эти две колонки ниже относится к предыдущему состоянию.

Дополнение 2026-12-10: списки Rune целиком без прокрутки,
нулевой навык серый, Stance без раскрывающихся описаний. Строки Rune
подгоняются по высоте доступной области (с учётом описания); игровые
данные и выбор не менялись. Цвета `lowText`/`lowSkill` — в JSON, старые
конфиги без этих полей используют defaults. У Stance обычный компактный
список, удалён ненужный renderer раскрывающейся карточки.

[Red/green и 40 кадров](../../../.scratch/sv-c024/ui-feedback-v5/README.md).
Оба existing core checks прошли после этих изменений. Проверки невидимые,
без своего сервера; ручная приёмка пользователя остаётся отдельной.

Pick Breathe Element: DAMAGE/STATE — placeholders без структурированных
данных в текущем протоколе. SV не вычисляет урон и не выдумывает текущий
выбор; Check (mkey19, book0) получает сообщение сервера в журнале
(`src/server/cmd6.c:do_pick_breath`). Согласно прежнему решению пользователя
поля остаются с «—»; вопрос пользователя не трактовался как новая команда
их удалить. Игровое/протокольное поведение этого окна не менялось.

Предыдущий результат сохранён ниже.

2026-12-10. Результат [SV-C024-018](SV-C024-018-rune-layout-navigation.md).

Оформление сверено с `css/runecraft-window.css` и
`js/features/runecraft-window.js` локального UX prototype. Добавлены номерные
значки этапов и preview компонентов, исправлены фон/подсветка колонок рун,
заголовки, разделители строк, выравнивание и ширины Mode/Type. Параметры вынесены
в `spells.runeLayout` JSON; header теперь DRAW A RUNE. Сохранены текущие SV
правила: help сверху, основное действие снизу справа, Back снизу слева.

Prompt/notice больше не повторяются в центральной плашке. На первой/второй
руне при отсутствии реального detail плашка не занимает место. На Mode/Type
сохраняются реальные Lua detail/info; игровые формулы и протокол не менялись.

Right/KP6 на шаге первой руны вызывает общий production pick для выделенной
строки. Repeat не выполняет выбор; следующий шаг остаётся на второй руне,
пока пользователь явно её не выберет. Left/KP4 и Back возвращают назад.

## Проверки Linux

Новый минимальный блок в существующем native-input core check сначала упал
на точном условии: Right не переводил step0→1 с выбранной рунойNether.
Команда и результат сохранены в
[red.log](../../../.scratch/sv-c024-rune-feedback/red.log), сам настоящий
проверочный бинарник — `map-interaction-red` в той же папке. После исправления
тот же production путь прошёл: обычная Right, KP6/NumLock companion TEXT,
repeat до/после выбора, Left/KP4, release+tick, отсутствие игровых пакетов.

```sh
make -C src -f makefile.sv -f ../.scratch/sv-c024/ui-feedback-v4/probe.mk -j4 .sv-build/linux/595b203c6b2795200717/tomenet-sv sv-spells-check sv-map-interaction-check c024-ui-feedback-v4
python3 tests/sv_test_display.py --mode headless -- src/.sv-build/linux/595b203c6b2795200717/checks/spells lib
python3 tests/sv_test_display.py --mode headless -- src/.sv-build/linux/595b203c6b2795200717/checks/map-interaction
python3 .scratch/sv-c024/ui-feedback-v4/capture.py
```

Оба существующих core checks и probe прошли.
[Свежие36 кадров, метод и ограничения](../../../.scratch/sv-c024/ui-feedback-v4/README.md),
[core spells](../../../.scratch/sv-c024-rune-feedback/spells.log),
[native input](../../../.scratch/sv-c024-rune-feedback/interaction.log),
[идентичность файлов/бинарника](../../../.scratch/sv-c024-rune-feedback/verification.json).

Всё SDL выполнение невидимое с dummy/software и dummy audio. Собственный
сервер, desktop, дополнительная sanitizer/Windows/GPU матрица не запускались.
Сверка макета не является заявлением о pixel-perfect равенстве и не заменяет
ручную приёмку на сервере пользователя. Текущий пользовательский клиент
не перезапускался; изменения доступны со следующим запуском.
