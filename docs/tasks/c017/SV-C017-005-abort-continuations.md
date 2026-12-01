# SV-C017-005 — REQUEST_ABORT и живые продолжения

Статус: accepted — пользователь принял текущий проверенный Linux scope, 2026-12-01.
Labels: enhancement

Owned outcome: `capability.request.abort-pending`, result/lifecycle/wire;
общая lifecycle интеграция остальных8. Зависимости:001–004 и существующие
C015/C016 parents. STR length choice не меняет определённую cancel semantics.

## Работа

1. ABORT без ID действует только на pending generic KEY/AMT/NUM/STR/CFR.
   No-pending игнорируется; item/spell/direction/pickup остаются своим owners.
   Исправить broad abort flag в `session/session.c` и silent nonKEY completion
   в `app.c`, сохранив уже принятый KEY контракт A.
2. Применять однократный primitive-specific ESC: AMT/NUM reply0, STR ESC-string,
   CFR default1 YES/default2 NO; strict0 потребляет abort flag и остаётся
   pending до явного Y/N. Повторный step не инъецирует старый abort заново.
   Отдельно различать abort, disconnect/kick/reset: закрытая generation не
   отправляет stale reply после нового login.
3. Сохранять draft и servicing сети при messages/map updates, pause/ack,
   hidden view и resize. Pause acknowledgement не является ответом request;
   output backpressure удерживает один подготовленный результат без повторов.
4. Возвращать фактически живой gameplay, C015 overview/locate либо C016
   history/query parent с его состоянием/focus. Не посылать MAP/LOCATE и не
   делать navigation из завершившего child жеста. Generation/sequence/context
   fence отсеивает stale click/key/text и SDL keydown+textinput tail.
5. Сохранять existing macro queue/context policy, не реализуя полный C053.
   Для поздних item/spell/store parents C021/C022/C024/C027 и server-flow C035
   оставить explicit continuation seam/pending actual caller; это не fake
   acceptance их gameplay. Actual expanded macro input принимает
   [C053001](../c053/SV-C053-001-preference-runtime.md).

## Минимальная проверка и готовность

Один связанный production core flow: active draft + interleaved update + pause,
reply output pressure/retry, primitive-specific abort, no-pending/non-generic
abort и stale generation/sequence. Existing map/history tests использовать для
живого parent return; не писать отдельную модель parent только для тестов.
Result/wire cases002–004 переиспользуются; нет отдельной suite на каждый parent.
Linux; broad runtime matrix отдельно согласуется.

## Результат реализации — 2026-12-01

Production-путь реализован в SV. Минимальные core cases добавлены в существующий
`sv-map-ingress-check`; Linux core ASan/UBSan/LeakSanitizer прошёл. Native input,
кнопки, resize, Ctrl aliases и Ctrl+L paste проверены адресным production probe.
Серверные результаты, review и точные late/pending границы — в
[общем evidence](../../sv-c017-evidence.md). Пользовательская приёмка и canonical
registration этим статусом не заявлены.

## Найденный current дефект parent — 2026-12-01

Actual-server image review выявил перекрытие правой части overview grid
постоянной панелью сообщений после возврата из request. C017005/006 принимает
минимальное исправление presentation: при overview постоянный feed не рисуется
поверх grid и его скрытые filter regions не принимают pointer. Message ingress,
retention и отдельная открытая history/query остаются живыми; Ctrl+P/Ctrl+O
по-прежнему открывают историю поверх overview. C016 не переоткрывается,
canonical ownership/IDs не меняются. Исправление проверяется тем же actual
software/OpenGL сценарием и адресным native parent/history capture; результаты
фиксируются в общем evidence.

## Приёмка пользователя — 2026-12-01

Задача принята в составе C017: [решение](../../sv-stage-c017-acceptance.md).
Поздние callers и canonical registration сохраняют отдельные границы.
