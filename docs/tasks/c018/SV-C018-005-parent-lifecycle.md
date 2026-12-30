# SV-C018-005 — Parent, router и живой lifecycle targeting

Статус: **accepted — Linux core/native/local-server**, 2026-12-02.
[Решение пользователя о приёмке](../../sv-stage-c018-acceptance.md).
Labels: enhancement, ready-for-agent

Общая lifecycle основа всех8 outcomes; primary ownership в001–004.
Зависимости:001–004, существующие C013 map/C014 session/C017 request/router.
[Контракт](source-contract.md), [seams](implementation-seams.md).

## Работа

1. Явно привязать interaction и deferred commands к session generation и
   собственному identity. Главный цикл продолжает network/UI updates; никаких
   блокирующих legacy `inkey` loops. Busy/exhaustion имеет bounded disposition
   по ADR-0006, без потери обязательного packet или ложного completion.
2. Target/look ввод принадлежит своему input context. Request child C017
   приостанавливает/возвращает настоящий target/look parent, сохраняя mode и
   selection semantics; target-info updates продолжают поступать. Generic
   REQUEST_ABORT не превращается в универсальную отмену target/look selector.
   Завершающий gesture одного child не подтверждает восстановленный parent.
3. Resize/focus/redraw сохраняет active step и не повторяет packets; close/
   reconnect очищает interaction, target data и stale deferred output. Cancel
   возвращает false/no direction своему caller; commit возвращает baseline
   result. Output retry не запускает parent command заново.
4. Восстанавливать primary/focus/macro policy конкретного owner; look сохраняет
   прежний `inkey_msg`, включая nested chat return. Не вводить универсальное
   macro purge/replay правило. C053 принимает actual expanded macro route;
   C028 — chat внутри look, C061 — capture внутри look. Существующие допустимые
   integrations подключить сейчас, поздние callers оформить явными pending.
5. C019 принимает direction `*`→target→5/cancel; C020/C022/C024/C026 — свои
   enclosing callers. Дать typed continuation seam без тестовой имитации
   production parent и без переноса их gameplay в C018. Отсутствие будущего
   caller не становится полным PASS его flow.

## Минимальная проверка и готовность

Один общий адресный production core flow: live target-info + C017 child +
возврат parent; pressure/exact-once, disconnect/stale input. Прочие branches
проверяются cases001–004. Только доступные production parents; future integrations
отмечать pending у своих owners. Новая harness/native matrix не требуется
этим планом; расширение проверок согласуется отдельно. Linux.

## Реализация и проверенный результат — 2026-12-01

Target/Look имеют собственные input contexts, generation/epoch и completion
sequence. C017 request child приостанавливает ввод/output target parent;
сеть и TARGET_INFO продолжают применяться, после завершения child возвращаются
прежний mode и parent. Generic REQUEST_ABORT не отменяет target selector.
Pause и временные store/document/sell owners также блокируют target output.

App удерживает bounded output, включая deferred cancel после admitted
init/navigation; admitted hostile confirm фиксирует success completion.
Native input связывает paired text/repeats с target epoch и обновляет input
boundaries при entry/completion/retry. Disconnect очищает старый state/output.
Поздние direction/chat/macro/capture callers сохраняют свои end-to-end
обязательства; тестовых parent-реализаций для фиктивного PASS нет.

Default Linux build, production core `sv-map-ingress-check` и
ASan/UBSan/LeakSanitizer run прошли, включая C017 interleaving/ABORT restoration,
pressure/exact-once, cancel ordering и stale generation. Actual native/server
проверка r3/r4 с C017 child/resume и review прошли. [Итоговое evidence](../../sv-c018-evidence.md) сводит
факты и ограничения; пользовательская приёмка и canonical registration отдельно.
