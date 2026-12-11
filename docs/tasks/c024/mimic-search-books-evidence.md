# C024 — Mimic, поиск в строке и быстрый выбор книги

2026-12-10. Уточнения [SV-C024-017](SV-C024-017-mimic-search-books.md).
Пользователь утвердил дизайн-концепт; приёмка текущего бинарника и всех
канонических обязательств C024 этим отчётом не объявляется.

## Что изменено

- Mimic перенесён по утверждённому концепту: отдельные actions2×2, две
  устойчивые колонки powers, одна для≤8, крупнее текст, цветные Mana/Fail,
  единичные заголовки. Все22 Great Wyrm powers видны без прокрутки в проверенных
  размерах. Геометрия, цвета и размеры шрифта — `spells.mimicLayout` в JSON.
- В специализированных ability surfaces и родительском Abilities отдельная
  FIND-кнопка заменена кликабельной строкой; `@` сохранён. Основное действие
  справа внизу; во время ввода рядом CANCEL. Текст и каретка измеряются по
  реальному шрифту и полностью помещаются по высоте, включая compact Mimic.
- Явный выбор книги мышью, буквой или Enter переводит focus в spell list.
  Быстрый следующий буквенный gesture работает до redraw. Native host
  подавляет companion TEXT именно выбора книги, не следующую свежую клавишу.
  Стрелки/KP позволяют вернуться к книгам; Right из spell list остаётся в нём.
- School-описание доступно сразу и обновляется при выделении; удалены кнопка
  Describe и obsolete `SvSpellView.description_visible`. Baseline uppercase
  school action по-прежнему не кастует; Browse uppercase share/chat сохранён.
- Общий стандарт в AGENTS.md приведён в соответствие с новыми решениями.

## Проверки Linux

Использованы только существующие core checks и существующий UI probe:

```sh
make -C src -f makefile.sv -f ../.scratch/sv-c024/ui-feedback-v3/probe.mk -j4 .sv-build/linux/595b203c6b2795200717/tomenet-sv sv-spells-check sv-map-interaction-check c024-ui-feedback-v3
python3 tests/sv_test_display.py --mode headless -- src/.sv-build/linux/595b203c6b2795200717/checks/spells lib
python3 tests/sv_test_display.py --mode headless -- src/.sv-build/linux/595b203c6b2795200717/checks/map-interaction
python3 .scratch/sv-c024/ui-feedback-v3/capture.py
```

Минимальные core regressions вызывают production input/model/native adapter:
book key/mouse→LIST→fresh spell без redraw/Right; companion TEXT; source slot/
equipment letters; CAST после live update; search-strip click и keyboard @;
границы/удержание/отпускание KP в двух колонках и переход action d→единственная
колонка трёх powers; автоматическое detail и сохранённый Browse chat.

Первый runtime нового Mimic-подблока выявил ошибку подготовки самого теста:
после отмены name prompt оставался parent Abilities. Подготовка явно закрывает
текущих owners и проверяет GAME перед открытием нового flow. Первый capture
выявил обрезание search text в compact поле; отступы исправлены и реальные
кадры пересняты. Старые результаты не используются как подтверждение исправления.

[34 свежих production-кадра и метод](../../../.scratch/sv-c024/ui-feedback-v3/README.md),
[журнал core spells](../../../.scratch/sv-c024-third-feedback/spells.log),
[журнал native input](../../../.scratch/sv-c024-third-feedback/interaction.log),
[идентичность сборки и файлов](../../../.scratch/sv-c024-third-feedback/verification.json).

Все автоматические SDL-проверки выполнены невидимо с dummy/software и dummy
audio. Дополнительная sanitizer/Windows/GPU матрица не запускалась. Свой игровой
сервер не запускался. Активный пользовательский клиент не закрывался; текущие
изменения появятся при следующем запуске обновлённого бинарника. Причина
первоначального самозакрытия пока не установлена; её диагностика отдельная.
