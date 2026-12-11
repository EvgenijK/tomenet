# SV-C017-002 — AMT и NUM по behavior baseline

Статус: accepted — пользователь принял текущий проверенный Linux scope, 2026-12-01.
Labels: enhancement

Owned outcomes: `capability.request.answer-amt`, `cancel-amt`, `answer-num`,
`cancel-num`, каждый по result/lifecycle/wire. Зависимость:001, C005 quantity;
native controls006. [Source contract](source-contract.md).

## Работа

1. AMT подключить к production `input/quantity.[ch]` (`SvQuantity`),
   `predef=0`, server maximum и `all_shortcut=false` для custom prompt.
   Сохранить width10, letters-all/k/M/G и max clamp/min0. Не дублировать parser
   только ради теста. Send AMT с исходным ID и результатом, включая Escape→0.
2. NUM реализовать как production SV interaction по `c_get_number`, а не
   strict decimal parser и не quantity с min. Сохранить signed/factor/all,
   initial predef, width10; out-of-range возвращает ввод к predef. Escape→0
   отправляется даже при min>0/max<0. Empty input при negative predef даёт
   `PY_MAX_GOLD` с дальнейшей проверкой bounds; unchanged negative initial
   разбирается как отрицательное число.
3. Использовать общий typed commit001, current generation/sequence и
   cancellation/abort005. Без нового universal range validation для отмены.
   Custom prompt не включает instant SPACE-all; typed amount grammar остаётся.
4. Заменить временные Escape keep-pending assertions
   `tests/sv/temporary-interactive.inc`, не переоткрывая C014 и не меняя legacy.

## Минимальная проверка и готовность

Actual AMT caller: factor/all, max clamp, cancel0; actual NUM: signed/factor,
range retry с predef и cancel0 вне bounds; точные ID/type/value bytes. Проверки
вызывают production paths002→001, а не самостоятельный parser fixture.
Draft/reset/pressure не дублировать: общий flow005. Linux; новая suite не нужна.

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
