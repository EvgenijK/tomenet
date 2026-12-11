# C025 — Проработка и проверка native интерфейсов

Дата: 2026-12-10. Linux, невидимый Xvfb, звук dummy.
Этап принят пользователем 2026-12-11; [решение](../../sv-stage-c025-acceptance.md).

## До реализации

По запросу пользователя отдельные агенты проработали
[Activation](../../../.scratch/sv-c025-implementation/design-activation.md),
[общий Use](../../../.scratch/sv-c025-implementation/design-use.md) и
[server SELECT](../../../.scratch/sv-c025-implementation/design-server-spell.md).
Использованы существующие picker/menu и C024 school UI с общим UI-kit и JSON;
отдельных демонстрационных gameplay моделей не добавлено.

## Проверенные элементы

Оркестратор независимо просмотрел PNG первого успешного software journey:

- [Activation picker](../../../.scratch/sv-c025-implementation/live/r5/captures/activation-picker.png):
  заголовок, source tabs, строки и нижние подсказки помещаются в окно.
- [Предметное меню](../../../.scratch/sv-c025-implementation/live/r5/captures/use-context-menu.png):
  явные Use/Activate, общие строки/цвета; исходный предмет остаётся выбран.
- [SELECT](../../../.scratch/sv-c025-implementation/live/r5/captures/client-compat-injected-select.png):
  верхняя instruction/key полоса, поиск сразу ниже, закреплённая исходная книга,
  немедленное описание и главное действие снизу справа.
- [Поиск SELECT](../../../.scratch/sv-c025-implementation/live/r5/captures/client-compat-injected-search.png):
  поиск занимает ту же строку, колонки и размеры окна не сдвигаются,
  редактор находится внутри поля; нижние Cancel/Select доступны.

Геометрия подтверждается фактическими SDL scenes и control bounds, без рабочего
экрана. Эти PNG относятся к r5; окончательные source/build fingerprints и
повторы после финальных lifecycle fixes приведены в общем отчёте.

Финальные native journeys r9 normal/software и r8 roguelike/OpenGL прошли на
одной production сборке, без source/object/resource drift. Их кадры:
[Activation r9](../../../.scratch/sv-c025-implementation/live/r9/captures/activation-picker.png),
[SELECT r9](../../../.scratch/sv-c025-implementation/live/r9/captures/client-compat-injected-select.png),
[поиск r9](../../../.scratch/sv-c025-implementation/live/r9/captures/client-compat-injected-search.png).
Последние исправления касались lifecycle/macros, геометрия интерфейсов не менялась.

## Input и поведение

Native journey проверяет single arrow, hold/repeat, отпускание и остановку
на обоих краях, включая Num. При проверке обнаружен modulo wrap в существующем
item selector; он заменён bounded traversal, core regression подтверждает
границы. Source tabs, исходные letters и confirmation сохраняют свои rules.

Use выбранной книги сразу открывает spell focus с описанием; отмена и успешный
cast возвращают item parent. Use trap kit сразу открывает выбор наполнителя.
Satchel `a` открывает activation в текущей сумке, uppercase `A` paste сохраняется.
Существующий Browse book не заменён новым Use.

Server SELECT сцена проверена fixture-origin PKT_SPELL через production
decode/owner/UI. Штатный сервер сам этот запрос не отправляет; проверка
не объявляется игровым roundtrip или завершением server feature.

## Границы

Использованы существующие shared UI размеры/цвета, без изменения JSON ради
этого этапа. Новых макетов, demo cooldown и optimistic success нет.
Реальный desktop/Wayland/DPI и субъективное удобство не объявляются проверенными
Xvfb. Linux evidence и пользовательская приёмка остаются разными утверждениями.

[Общий отчёт](../../sv-c025-evidence.md) ·
[Native journey report](../../../.scratch/sv-c025-implementation/live-report.md).
