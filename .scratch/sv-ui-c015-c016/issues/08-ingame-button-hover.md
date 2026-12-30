# 08 — Hover кнопок после входа в игру

Type: bug
Status: resolved
Assignee: ingame_fixes
Labels: bug

Источник: ручной просмотр пользователя, 2026-11-25, между C015 и C016.

## Наблюдение / запрос

После входа на персонажа нет hover на кнопке окна персонажа и других кнопках игрового интерфейса.

## Ожидаемый результат

Добавить согласованную видимую реакцию доступных кнопок на наведение.

## Критерии завершения

Кнопка Character и остальные затронутые кнопки реагируют на наведение; реакция снимается при уходе курсора и соответствует области клика, в том числе после resize.



## Проработка — 2026-11-25

**Отсутствие hover у Character shortcut воспроизведено; остальные controls
ниже разделены по уровню проверки. Production-код не менялся.**

Команда: `python3 .scratch/sv-ui-c015-c016/ingame/run-probe.py` → exit 1.
[Probe](../ingame/probe.c), [запуск](../ingame/run-probe.py), [RED log](../ingame/red.log).
Настоящие `sv_hud_draw` / `sv_hud_event`, dummy/software через
`sv_test_display.py --mode headless`; реальный клиент пользователя не трогали.

### Подтверждённый repro

В 1280×800 actual Character shortcut имеет bounds `[91,751,80,42]`.
После motion в центр production presentation содержит
`pointer_known=1 pointer=[131,772]`. Crop фактически отрисованной кнопки
одинаков до/после наведения: hash `3757379786092498317` в обоих случаях.
Так исключена потеря pointer event в этом минимальном сценарии; прочие
surfaces и подписи вне bounds не входят в сравнение. Это свидетельство
отсутствия визуальной реакции, а не нормативный pixel golden.

### Инвентаризация и source facts

| Control | Что проверено |
| --- | --- |
| Нижняя кнопка Character | Воспроизведено draw/event/crop; [hud.c](../../../src/client/sv/ui/hud.c):923–925 рисует постоянные fill/rim/icon |
| Заголовок правого Character widget, PROFILE / SKILLS, RESISTS | Source inspection `hud.c`:785–799; selected state есть, pointer state в drawing не участвует; отдельного runtime repro нет |
| Character primary: PROFILE, SKILLS, RESISTS, DUMP, Close | Source inspection `hud.c`:801–811; selected state есть, pointer state в drawing не участвует; отдельного runtime repro нет |
| Local / World / Close в overview | Source inspection [overview.c](../../../src/client/sv/ui/overview.c):135–142; отрисовка зависит от selected/focus, не pointer hover; отдельного runtime repro нет |
| Прочие игровые поверхности, в том числе ещё не реализованные | Не проверены; исходное «другие кнопки» не превращено в утверждение о каждой |

[sv_hud_event](../../../src/client/sv/ui/hud.c):981 уже сохраняет координаты
pointer; текущие tooltip consumers используют их на status icons
(`hud.c`:857,906). Shortcut и перечисленные Character header controls
используют их только при click hit-testing (`hud.c`:990–1005), а не drawing.

### Минимальный план

1. В HUD локально вычислять hover по тем же logical bounds и scale, что click.
   Для Character shortcut добавить умеренное усиление золотой рамки/светлую
   заливку и иконку; selected state вкладок сохранять отдельно от hover.
2. Тем же локальным helper покрыть перечисленные Character header controls.
   DUMP сейчас показывает «unavailable» notice; hover не должен обещать
   реализованный export. Disabled/недоступный control получает соответствующий
   стиль и объяснение, не active highlight.
3. Очищать pointer-known/hover при mouse leave, focus lost и смене generation;
   при resize/scale пересчитывать bounds. Event consumption/click semantics
   сохраняются: hover не открывает Character и не отправляет игровые команды.
4. Overview имеет отдельного UI owner. Его controls прорабатывать в том же
   визуальном стиле, сохраняя их keyboard focus/selected state; не извлекать
   общий toolkit ради этой правки.

Проверка: адресный existing-core hit-test для inside/outside и сброса pointer;
тем же временным draw probe проверить появление/снятие реакции Character.
Остальные controls требуют адресного воспроизведения при их реализации;
новый visual regression suite не предлагается.

## Исправление HUD — 2026-11-26

В `src/client/sv/ui/hud.c` добавлены hover-заливка/рамка и светлые акценты для
Character shortcut, заголовка Character widget, PROFILE / SKILLS и RESISTS
виджета, PROFILE/SKILLS/RESISTS и Close основного Character. Selected state
сохраняется отдельно от hover. DUMP остаётся приглушённым недоступным действием
с N1, без active highlight. При leave/focus lost pointer очищается; generation
reset сохраняет прежнюю очистку. Наведение не открывает окно и не отправляет
команды. Bounds рассчитываются заново из текущих layout/scales.

[Production probe](../fixes-ingame/probe.c), [GREEN](../fixes-ingame/green-final.log):
hover появляется и снимается у всех перечисленных controls при 1280×800 и
1000×700; leave/focus lost сбрасывают pointer. Source/draw hit bounds совпадают
с существующими click bounds. [RED](../fixes-ingame/red-expanded.log) показывает
исходную идентичность shortcut crop. Проверки Linux headless/software.

Overview controls принадлежат другому агенту; этот раздел не подтверждает их
исправление. Задача остаётся claimed до объединённой проверки overview.

### Дополнение overview — 2026-11-26

Local/World/Close теперь получают hover fill/rim по реальному текущему SDL
mouse focus и тем же bounds, которые использует click. Selected background и
keyboard focus сохраняются. Pending/suspended не рекламируют недоступные controls.
Адресный production probe сравнил pixel hash всех3 кнопок при enter/leave:
изменяется при наведении, восстанавливается после ухода.
[Общий GREEN](../fixes-overview-cursor/green.log),
[команды/границы](../fixes-overview-cursor/README.md).
Это дополняет проверенную ingame_fixes часть HUD; artwork курсоров не менялся.

## Answer

Координатор объединил HUD и overview части: перечисленные Character controls
и Local/World/Close получили проверенный hover, сброс наведения и сохранение
keyboard focus/selected состояния. Общая Linux-сборка и shell smoke прошли.
Пункт закрыт в границах перечисленных существующих controls.

## Приёмка пользователя — 2026-11-26

Пользователь после ручного просмотра текущего клиента подтвердил: «хорошо, все замечания считаю исправленными». Пункт принят и закрыт в рамках общей приёмки списка.
