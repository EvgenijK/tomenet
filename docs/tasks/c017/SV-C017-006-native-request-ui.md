# SV-C017-006 — Native child для запросов сервера

Статус: accepted — пользователь принял текущий проверенный Linux scope, 2026-12-01.
Labels: enhancement

Native assembly всех9 outcomes. Зависимости:002–005; STR length policy —
предел поля79 байт игровой кодировки, [Q1 закрыт](questions.md).
Остальное представление уже определено child layout.

## Работа

1. Заменить временную clipped keyboard-only плашку `ui/hud.c:954–974` на
   логическую child surface в единственном системном окне. Следовать
   [принятому layout](../../capabilities/item-policy.md#children-focus-и-ввод)
   и текущему native оформлению: safe area, wrapped prompt, видимые editor и
   required actions; длинное содержимое не скрывает controls.
2. Показать AMT/NUM defaults/limits и feedback, STR draft/caret/selection и
   encoding/length hint, CFR строгий либо default режим с Yes/No. Mouse и
   keyboard вызывают реальные002–004, не собственные UI algorithms.
3. Submit/cancel/close соответствуют primitive: числовой cancel0, строковый
   ESC-string, CFR baseline default rules. Не ставить всем общую Cancel/X,
   которая скрывает или меняет результат. Бесконечное waiting окно из-за
   временной Escape keep-pending policy не сохраняется.
4. Native text/edit routing продолжает `input/native-input.c`; redraw не
   отправляет reply. Resize/font/layout/recreation сохраняют logical draft,
   caret/focus/selection и request identity; current state читается из owner,
   не восстанавливается из terminal pixels.
5. Собрать input fences/parent restoration005, включая history/query и
   overview/locate. Новые chat/copy/capture/settings children не включать без
   baseline availability конкретного request context.

Текущие assembly seams: `sv_native_input`, `sv_hud_draw_scene_layered`,
`sv_hud_event` (сейчас не принимает pointer input при request),
`sv_app_request_text/edit/key`; host — `ui/native-map.c:input_prompt` и
`login/native-run.c:live_native_input` с pending-event fence. История сохраняет
suspension/return boundary в `ui/messages.c:sv_messages_ui_event`.
Продолжить эти paths, не делать второй UI-only reply owner.

## Готовность и проверка

Проверяемая native reachability четырёх families, понятные prompt/controls и
правильный ввод через один production owner. Dedicated generic-request HTML
scene при подготовке не найдена: не утверждать сравнение с несуществующим
approved reference. Использовать существующие native child/style patterns;
при новом продуктовом выборе сформулировать конкретный вопрос.
Core semantics и lifecycle покрываются001–005. Новая native/visual suite или
расширение matrix требуют предварительного согласования; SDL automation только
невидимо по [инструкции](../../../tests/README.sv.md). Linux обязателен.

## Результат реализации — 2026-12-01

Production-путь реализован в SV. Минимальные core cases добавлены в существующий
`sv-map-ingress-check`; Linux core ASan/UBSan/LeakSanitizer прошёл. Native input,
кнопки, resize, Ctrl aliases и Ctrl+L paste проверены адресным production probe.
Серверные результаты, review и точные late/pending границы — в
[общем evidence](../../sv-c017-evidence.md). Пользовательская приёмка и canonical
registration этим статусом не заявлены.

При actual-server image review найдено перекрытие overview постоянным feed.
Минимальный current-stage fix и повторная проверка —
[C017005](SV-C017-005-abort-continuations.md#найденный-current-дефект-parent--2026-12-01).
Отдельная история поверх overview сохраняет свой UI/input owner.

## Приёмка пользователя — 2026-12-01

Задача принята в составе C017: [решение](../../sv-stage-c017-acceptance.md).
Поздние callers и canonical registration сохраняют отдельные границы.
