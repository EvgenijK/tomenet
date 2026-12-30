# C016-011/012 — независимый review исправлений истории

Дата: 2026-11-30. Результат: открытых дефектов в проверенном изменении не найдено.
Это source review и просмотр native кадров; полное визуальное сравнение со
свежим browser reference и пользовательская приёмка остаются отдельно.

## Проверенное изменение

Сопоставлены исходный snapshot
`.scratch/sv-c016-visual-review-impl/messages.{c,h}` и итоговые
`src/client/sv/ui/messages.c` / `messages.h`:

- `messages.c` SHA256: `392cd2a939d0fe2228868710f49f20e2e76c4ffb055786f3a8dfdcdc5e1e1d35`;
- `messages.h` SHA256: `3d3a221f07e3b50cee8a9385fd6530b15a4955e211aa7b74b73ce9479f9958ec`.

Область review — [011](SV-C016-011-history-window-appearance.md),
[012](SV-C016-012-history-reading-presentation.md) и findings V01–V07 из
[сверки](visual-review.md). Нормативные AGENTS, CONTEXT и ADR-0001/0002/0004/0005
прочитаны; перед поиском по исходникам использован существующий Graphify.

Проверены logical geometry и условия narrow/low viewport, отдельные прозрачные
материалы и рамки, шапка/кнопка закрытия, inline footer и ограничение текста
его прямоугольником. Короткая история рисуется от верхнего padding с обратным
порядком обхода newest-first строк, сохраняя хронологию. Scrollbar отображает
существующую semantic occurrence position; drag использует `sv_recall_goto`,
направление и границы соответствуют newest/oldest full page. Drag сбрасывается
при потере фокуса, смене поколения, suspend, reset, открытии и закрытии.

Проверены условия unread/latest, hit regions, query ownership, encoded glyphs,
selection/caret clipping и существующие submit/cancel пути. Центральная зона
показывает текущий источник без нового click-switch. Постоянная панель и
Ctrl+P/Ctrl+O сохраняют согласованную семантику. `recall.c` и `history.h` не
изменились относительно snapshot; новые тестовые реализации поведения не
появились. Общие/legacy файлы этим UI follow-up не затронуты.

## Runtime evidence и личный просмотр

Проверены metadata и адресные строки логов actual local-server runs:

| Run | Конфигурация | Результат |
|---|---|---|
| [r3](../../../.scratch/sv-c016-visual-fixes/real-server/r3/command.json) | wide/software, Xvfb, dummy audio | stage23/result0, client exit0 |
| [r4](../../../.scratch/sv-c016-visual-fixes/real-server/r4/command.json) | small/OpenGL, Xvfb, dummy audio | stage23/result0, client exit0 |

Один observer SHA256
`fe7ce137530209aa17f09b3b24cef825b934c262dd64fdd333163eec3e9e5473`;
в обоих metadata `sourceChangedDuringRun=[]`. Логи фиксируют длинную историю
count72/page31, затем unread1 при сохранённом anchor41/position32 и drag
position42/count73. Собственный дополнительный runtime запуск reviewer не делал.

Лично просмотрены итоговые native PNG:

- [r4 короткая ALL](../../../.scratch/sv-c016-visual-fixes/real-server/r4/captures/all-history.png): верхнее размещение, отдельные head/body/footer, scrollbar и latest отсутствуют;
- [r4 encoded query](../../../.scratch/sv-c016-visual-fixes/real-server/r4/captures/encoded-query.png): Find в нижней полосе, caret внутри поля; выбранный font показывает fallback `?` для отсутствующего glyph;
- [r3 resize/Ctrl+O](../../../.scratch/sv-c016-visual-fixes/real-server/r3/captures/history-resized.png): источник CHAT + IMPORTANT, оболочка и controls после resize;
- [r3 unread](../../../.scratch/sv-c016-visual-fixes/real-server/r3/captures/long-history-unread.png): scrollbar и центрированный counted control;
- [r3 thumb drag](../../../.scratch/sv-c016-visual-fixes/real-server/r3/captures/long-history-thumb-drag.png): начало истории, thumb у верхней границы и компактный latest control.

Оформление на этих кадрах соответствует исправляемым source-confirmed ролям;
новых визуальных перекрытий текста controls или прежней HUD-фактуры в истории
не обнаружено. Наблюдаемые буквы/цвета остаются baseline сообщениями, не demo
классификацией HTML. Отсутствующий glyph — ранее описанная граница выбранного
шрифта, а не потеря исходных bytes.

## Пределы вывода

Актуальный browser frame истории недоступен из-за ранее зафиксированного
ограничения browser security policy; обходов не выполнялось. Поэтому точный
композитный цвет, browser fitting и интервалы не получили парной визуальной
приёмки. Не заявляются новый DPI/desktop/backend matrix, Windows validation,
canonical registration или приёмка пользователя. Chat composer/send остаётся
C028; источник и поиск не расширялись этим исправлением.
