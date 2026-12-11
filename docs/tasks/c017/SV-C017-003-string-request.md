# SV-C017-003 — Строковый запрос STR

Статус: accepted — пользователь принял текущий проверенный Linux scope, 2026-12-01.
Labels: enhancement

Owned outcomes: `capability.request.answer-str`, `capability.request.cancel-str`,
result/lifecycle/wire. Зависимость:001; [Q1 решён](questions.md); native controls006.

## Работа

1. Продолжить production `SvTextField`/server input: initial/default editing,
   caret/selection и применимые клавиши. Сохранять original bytes и принятую
   source-to-wire encoding policy; не вводить универсальный новый alphabet.
   Encoding error оставляет draft редактируемым, не посылает повреждённый ответ.
2. Accepted empty отправляет `type,id,0`, cancel — `type,id,27,0`. Отмена не
   подменяется пустым ответом; redraw/resize не повторяет ни один из replies.
3. По решению пользователя Q1 ограничить поле79 байтами игровой кодировки
   при вводе и вставке; NUL идёт дополнительно. Использовать текущую bounded
   text-field semantics с понятным feedback при достижении предела, без
   разрезания кодируемого символа. Draft159 не вводить; на submit не обрезать
   ранее принятый текст. Отличие от legacy editor159 согласовано явно.
4. Safe outgoing payload≤79 wire bytes плюс NUL; не расширять codec до159 и
   не повторять legacy NUL defect. Legacy/shared исправление остаётся отдельной
   записью [улучшений](../../sv-improvements.md#legacy-request_str-предел-редактирования-и-wire-field--2026-11-20).

## Минимальная проверка и готовность

Production STR caller: initial edit, empty≠cancel, encoding rejection и
length boundary79/80 wire bytes при вводе/вставке и перед serializer;
последующий packet не повреждён.
Использовать общий core flow001/005 без новой suite. Задача готова к реализации
без дополнительного продуктового согласования длины; Q1 закрыт.

## Результат реализации — 2026-12-01

Production-путь реализован в SV. Минимальные core cases добавлены в существующий
`sv-map-ingress-check`; Linux core ASan/UBSan/LeakSanitizer прошёл. Native input,
кнопки, resize, Ctrl aliases и Ctrl+L paste проверены адресным production probe.
Серверные результаты, review и точные late/pending границы — в
[общем evidence](../../sv-c017-evidence.md). Пользовательская приёмка и canonical
registration этим статусом не заявлены.

## Приёмка пользователя — 2026-12-01

Задача принята в составе C017: [решение](../../sv-stage-c017-acceptance.md).
Поздние callers и canonical registration сохраняют отдельные границы.
