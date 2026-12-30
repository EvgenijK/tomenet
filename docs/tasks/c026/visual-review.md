# C026 — Native UI и ввод

Дата: 2026-12-11. Проверены реальные production UI и SDL input loop на
локальном сервере; предварительные designs завершены до UI реализации.
Основные прогоны — r4 normal/software/wide и r5 roguelike/OpenGL/small,
1280×900, Xvfb, dummy audio. [Общий отчёт](../../sv-c026-evidence.md).

| Поверхность | Наблюдение |
|---|---|
| Throw picker | Существующий UI-kit, Inventory/Equipment/Bags, selected row, текст и footer помещаются |
| NAME/VERIFY | Штатные отдельные child; длинное 79-byte имя прокручивается к каретке внутри поля; Enter в VERIFY сохраняет Default No |
| Fire/Throw direction | Action-specific caption в существующей полосе, карта не сдвигается; target/server direction отдельны |
| Steal/Spike | Короткая instruction; Spike preset обходит prompt, отдельного выбора шипа нет |
| Меню карты | Семь новых actions, normal/rogue captions; Ctrl+A/Ctrl+S и длинные labels не перекрываются |

Оркестратор просмотрел final wide/small menu и Throw picker, а также
длинное NAME и Fire direction. Видимых clipping/overlap дефектов в этих
кадрах не обнаружено. [Wide menu](../../../.scratch/sv-c026-implementation/live/r4/captures/combat-activity-menu.png) ·
[Small menu](../../../.scratch/sv-c026-implementation/live/r5/captures/combat-activity-menu.png) ·
[Small Throw](../../../.scratch/sv-c026-implementation/live/r5/captures/throw-picker.png).

Native journeys проверяют single/held navigation и release, крайние позиции
без wrap, Num8/2 и source Num4/6, name/uppercase, mouse item selection,
menu navigation и activation, held v без второй команды/утечки в selector.
После server disconnect active Throw и его direction/target очищаются.
Подробные шаги и raw captures сохранены в [live report](../../../.scratch/sv-c026-implementation/live-report.md).

Изменены JSON width/keyWidth/labelInset текущего activity menu; renderer
использует UI-kit. Visible-slice поведение при меньшей высоте проверено
по исходникам, отдельная viewport/scale matrix не запускалась. Результат
не заменяет будущий ручной desktop/GPU review. [Решение о приёмке](../../sv-stage-c026-acceptance.md).
