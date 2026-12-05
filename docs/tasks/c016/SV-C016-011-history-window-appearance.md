# SV-C016-011 — Оформление окна историй по макету

Статус: accepted — пользователь принял текущий проверенный Linux scope, 2026-12-01.
Labels: bug, ready-for-human
Приоритет: P2.

Follow-up к008, без новых canonical IDs. Основание — поручение пользователя
сравнить окно историй с макетом и запланировать исправление.
[Сверка и пределы evidence](visual-review.md), findings V01–V03 и material V07.
Действующие9/28, поиск/классификация и поздние этапы сохраняются.

## Результат

Обе истории используют отдельную оболочку UX prototype: правильные размеры и
отступы от viewport, полупрозрачные body/head/footer, тонкую золотую рамку,
разделители, визуальную иерархию title и встроенную кнопку×. Сейчас вместо
этого используется непрозрачная фактурная HUD surface980×680.

## Работа

1. Использовать актуальные `index.html:630–650`, `css/messages.css:69–143,207–238`
   из sibling prototype, зафиксировать reference hashes. Снимок и точные пути —
   в visual-review. Свежая browser/native visual пара пока pending, CSS не
   выдавать за отрендеренный эталон.
2. В `src/client/sv/ui/messages.c:draw_history` заменить произвольные980×680/10
   на logical layout по правилам reference: normal max1180×760/inset48,
   применимые узкий/низкий viewport exceptions; scale у existing UI owner.
   При resize текст/controls остаются внутри окна. Не растягивать кадр,
   не менять server map viewport и не вводить отдельное SDL_Window.
3. Рисовать message-specific overlay/window/head/body/footer material и rims
   локально в SV. Удалить применение `sv_hud_surface` именно к истории;
   не менять внешний вид остальных HUD/Character surfaces. Сохранить alpha
   composition, выбранные effective resources и renderer lifecycle. Не добавлять
   blur backend или общий framework только ради browser backdrop-filter.
4. Восстановить head38logical units и footer separator, title слева и close×
   справа в стиле макета. Close hit region совпадает с изображением; hover/focus
   различимы. Размещение body/query согласовать с012. Исходящий Message composer
   не имитировать: actual owner C028.
5. **Уточнено и реализовано последующим решением пользователя2026-11-30:**
   header содержит четыре кликабельных режима ALL / CHAT / NO CHAT /
   CHAT + IMPORTANT, выбранный подчёркнут. ЛКМ вызывает existing semantic open
   выбранного retained source с reset query/mark/draft/unread и хвостом.
   Панель не переключается вслед за окном; отдельные хоткеи Chat/No chat не
   создаются. Ctrl+P/Ctrl+O сохраняют свои entry/paging назначения.

## Приёмка

- Оформление ALL и CHAT+IMPORTANT соответствует тем же reference ролям;
  панели подложки, history source и gameplay данные не подменены demo values.
- UI100%/DPR1 geometry сопоставляется с CSS: для1024×768 ожидаемая оболочка
  source-derived928×672/(48,48), для1100×800 —1004×704/(48,48). Проверить после
  реального rendering; эти расчёты не самостоятельный pixel oracle.
- Нет HUD metal полос/пятен внутри истории, head/body/footer различимы;
  фон/рамки/close/padding оцениваются по реальным изображениям при одинаковых
  применимых viewport/font/scale, не только по исходникам.
- Переходы open/query/close/resize восстанавливают existing parent; input owner,
  bounded history, colour tokens, source classification, поиск и delivery
  не меняются. Config/Settings UI не расширяется.

Проверки: существующая Linux сборка и адресный повтор affected native frames
через existing local-server production scenario в Xvfb/dummy audio по
`tests/README.sv.md` и `tests/sv_test_display.py`. Новые core tests только если
изменится core; отдельная visual suite/широкая матрица не назначаются.
После012 общий visual closure записать в009/основной evidence; browser frame
получать только разрешённым способом. До сверки не заявлять visual PASS.

## Comments

### Реализация и адресная проверка — 2026-11-30

Исправление реализовано локально в `ui/messages.[ch]`. Финальные actual-server
r3 wide/software и r4 small/OpenGL прошли по23 шага на одной сборке production
objects; sources во время runs не менялись. [Итог и кадры](visual-review.md#исправления-и-проверка--2026-11-30),
[общий evidence](../../sv-c016-evidence.md#исправления-оформления-историй-011012--2026-11-30).
Новых core tests/suite и изменений canonical9/28 нет. Browser/native pair
по-прежнему pending из-за недоступности разрешённого reference frame;
пользовательская приёмка не заявлена.

Source-зона показывает только текущий ALL либо CHAT + IMPORTANT с active
underline. Новое переключение по клику не добавлено; Ctrl+P/Ctrl+O paging и
независимость постоянной панели сохранены. Эта часть предложенного поведения
не считается согласованной или проверенной.

### Character, клавиши и заголовок — 2026-11-30

Панель Messages перенесена под затемнение и ввод Character. Ctrl+P/Ctrl+O
выбирают источник также внутри истории; прежняя native paging semantics выше
заменена последующим решением пользователя. h/H циклически переключают видимые
вкладки Character. Заголовок истории исправлен по browser/native снимкам.
[Реализация, RED/GREEN и ограничения визуальной сверки](visual-review.md#character-клавиши-и-заголовок--2026-11-30).

## Приёмка пользователя — 2026-12-01

Задача принята в составе C016: [решение](../../sv-stage-c016-acceptance.md).
Поздние consumers и canonical registration сохраняют отдельные границы.
Предыдущий статус перед приёмкой: implemented — Linux native verification PASS; browser/native visual pair и пользовательская приёмка pending, 2026-11-30.
