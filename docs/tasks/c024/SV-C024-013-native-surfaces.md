# SV-C024-013 — Native spell/ability surfaces по UX reference

Статус: принят пользователем в составе C024 на Linux,2026-12-10; [решение](../../sv-stage-c024-acceptance.md).
Labels: enhancement

Зависимости — Typed models/flows001–012 по мере готовности; Q1 решён; Q2/Q3 влияют на соответствующие controls.
Возможности — Presentation/input части всех34 outcomes, без новых canonical IDs.
[Контракт](source-contract.md#ui) · [Решения](questions.md) · [Снимок](coverage.json).

1. Перенести специализированные Spellbook/Mimic/Stances/Melee/Ranged/Runecraft/Dragon/Ghost и item-based flows из подтверждённой композиции UX prototype. UI-kit components обязательны; стили/геометрия в widget-settings.json, поведение/данные/обработка ввода — C. Не создавать общий terminal fallback вместо этих surfaces.

2. По решению Q1 от2026-12-09 сохранять поля без реальных данных с «—», не выдавать prototype values/statuses за факты. Mimic specific form — поле имени/номера как в legacy. Реальные shipped Lua вычисления показывать, если у bridge есть все обязательные данные. Demo toggles/optimistic cast/damage/learned list не переносить.

3. В каждом selectable list обязательны Up/Down press/hold/release и stop на обеих границах без wrap. В горизонтально расположенных списках/панелях — также Left/Right. Навигация удержанием не повторяет CAST/APPLY/USE; keyup/focus loss прекращает repeat. Prototype modulo navigation не копировать.

4. Показать отдельные действия describe/cast/browse-paste/legacy-uppercase alternate с сохранением bindings baseline. Mouse/Enter используют тот же production semantic action. Сохранять focus/scroll/selection при parent return и live update; невозможное действие даёт корректный feedback.

5. Во время реализации адресно сверить browser/native rendering с соответствующим reference при wide/small Linux. Проверить hit geometry, text scale, обе keysets и новые navigation cases невидимо по tests/README.sv.md. Не добавлять новый capture harness или broad matrix без согласования.

## Результат реализации,2026-12-09

Добавлены SV UI-kit/JSON surfaces и физический native input. Source pane, keyboard hold/release, bounds, pointer actions, resize и parent return проходят existing local-server driver; native кадры сверены с UX source. Browser pixel pairs и полный DPI/WM matrix не заявлены.

[Общий отчёт](../../sv-c024-evidence.md) · [Реестр34/137](implementation-evidence.json) · [Native UI](visual-review.md).
