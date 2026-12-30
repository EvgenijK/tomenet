# 09 — Рамка карты после Tab

Type: bug
Status: resolved
Assignee: ingame_fixes
Labels: bug

Источник: ручной просмотр пользователя, 2026-11-25, между C015 и C016.

## Наблюдение / запрос

Нажатие Tab подсвечивает карту: вокруг неё появляется рамка.

## Ожидаемый результат

Устранить нежелательную рамку карты при Tab в описанном игровом экране.

## Критерии завершения

Tab не создаёт нежелательное выделение карты; осмысленная клавиатурная навигация и игровые bindings сохраняются. Точный экран и активный input context уточняются при воспроизведении.



## Проработка — 2026-11-25

**Воспроизведено на основной игровой карте; production-код не менялся.**

Команда: `python3 .scratch/sv-ui-c015-c016/ingame/run-probe.py` → exit 1.
[Probe](../ingame/probe.c), [запуск](../ingame/run-probe.py), [RED log](../ingame/red.log).
Настоящие `sv_native_map_create/event/draw` над `SvApp` и main map 66×22,
headless dummy/software, isolated hidden window. Реальный аккаунт не использован.
Обёртка `SDL_RenderRect` считает фактические draw calls с цветом рамки и
делегирует их настоящему SDL; private state карты не читается и не подменяется.

Наблюдение: `tab_focus_rects_before=0 after=1`. Контроль:
`after_mouse_click_focus_rects=0`, `left_arrow_focus_rects=1`.
Следовательно, симптом в этом repro относится к любому KEY_DOWN в GAME,
а не исключительно к Tab или смене focus по Tab.

### Подтверждённый source path

- [native-map.c](../../../src/client/sv/ui/native-map.c):151–153 включает
  `focus_visible` на любой KEY_DOWN при GAME и сбрасывает на click.
  Это происходит до передачи события конкретным UI owners.
- Там же :82–85 рисуется бирюзовый прямоугольник по границе map geometry.
  Это декорация карты, не map hover/target/selector и не semantic router focus.
- [key-encoding.c](../../../src/client/sv/input/key-encoding.c):24–25 сохраняет
  Tab как byte 9. [overview.c](../../../src/client/sv/ui/overview.c):338–343
  отдельно обрабатывает Tab/Shift-Tab между controls и Enter activation.
  Они не должны исчезнуть вслед за нежелательной рамкой основной карты.

### Рекомендуемая политика и минимальный план

На постоянной main map убрать декоративную рамку, появляющуюся просто от
нажатия клавиши. Осмысленный focus и его индикация остаются у действующего
UI control / открытой surface; world/overview focus, selection/target/hover
и маршрутизация игровых gestures сохраняются. Не превращать Tab в no-op,
не перехватывать и не удалять его из input router.

В `ui/native-map.c` минимально убрать именно роль general-key → whole-map
outline. После проверки остальных usages удалить ставшие ненужными только
декоративные поля. Не менять protocol/input bindings для устранения рисунка.
Если понадобится включать Character controls в отдельный Tab cycle, это
отдельное UX-решение: исходная жалоба сама по себе его не определяет.

Проверка реализации: прежний probe подтверждает отсутствие whole-map outline
после Tab и другой клавиши; один существующий production input scenario
сохраняет доставку Tab в GAME и Tab/Shift-Tab/Enter в overview. Проверяется
отдельно видимый focus активных controls, без возврата рамки вокруг карты.

Граница: repro выполнен для main map. Если пользователь имел в виду
отдельную overview surface, нужно сопоставить её рамку; текущий результат
не выдаётся за диагноз любого прямоугольника карты.

## Answer — 2026-11-26

Исправлено в `src/client/sv/ui/native-map.c`: удалены только декоративное
`focus_visible`, его включение при любом GAME keydown и whole-map бирюзовая
рамка. Semantic focus/input routing, map indicators и геометрия не менялись.

[Production probe](../fixes-ingame/probe.c), [GREEN](../fixes-ingame/green-final.log):
outline отсутствует после Tab и Left, physical Tab по-прежнему кодируется byte9.
[RED](../fixes-ingame/red-expanded.log) фиксирует прежний outline после обеих
клавиш. Overview keyboard focus остаётся у своего owner; это исправление его
не затрагивает. Linux headless/software, без рабочего окна.

## Приёмка пользователя — 2026-11-26

Пользователь после ручного просмотра текущего клиента подтвердил: «хорошо, все замечания считаю исправленными». Пункт принят и закрыт в рамках общей приёмки списка.
