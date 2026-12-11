# SV-C024-011 — Ловушки, mycorrhiza и остановка

Статус: принят пользователем в составе C024 на Linux,2026-12-10; [решение](../../sv-stage-c024-acceptance.md).
Labels: enhancement

Зависимости — 001/002; C021 selector и bag identity;012; Q3 для unknown kit.
Возможности — `trap`, `cancel-trap`, `mycorrhiza`, `cancel-mycorrhiza`, `stop-mycorrhiza`.
[Контракт](source-contract.md#items) · [Решения](questions.md) · [Снимок](coverage.json).

1. Trap выбирает kit из inventory/eligible bag либо принимает заранее выбранный item. Matching load: bow→arrow,xbow→bolt,sling→shot; potion→POTION/POTION2/FLASK; scroll/rune→SCROLL/RUNE; device→ROD/STAFF/WAND/CHARGE, без MSTAFF и без придуманной проверки charges.

2. Load selector допускает inventory/equipment/eligible bag и UNPREFER_SUBINVEN. Kit/load identities сохраняются в (MKEY_TRAP,item_kit,item_load,0,0,0). No kit/load/cancel — no-send, flush safe macro по caller policy.

3. Unknown kit в legacy продолжает selection со stale tester. По решению пользователя Q3 продолжение выбора сохранить после feedback; early abort вместо этого не реализовывать. По последующему уточнению Q3 load policy явно без фильтра типа, inventory/equipment/eligible bag; слоты передаются серверу для validation. Не заимствовать глобальный tester прошлого взаимодействия. Отдельная legacy доработка — SV-IMP-047.

4. Mycorrhiza выбирает подходящий FOOD mushroom, включая permitted bag, unknown flavour только is_mushroom и slime mold по baseline. Отправить (MKEY_MYCORRHIZA,0,0,0,item,0). No fungus/cancel — no-send с safe macro flush. Stop dispatch mkey21 отправляет mkey20/item−1 без selector.

5. Проверить production kit/load filters и bag identities, no eligible/cancel обоих шагов, unknown kit по Q3, mushrooms и stop sentinel; server rejection не превращать в локальный успех. All-in-one Use caller остаётся C025.

## Результат реализации,2026-12-09

Реализованы kit/load, bag identity, mushroom и stop sentinel. По Q3 неизвестный kit продолжает без type filter, с окончательной server validation. Core адресно покрывает Q3; native известный bow kit и authoritative mycorrhiza start/stop.

[Общий отчёт](../../sv-c024-evidence.md) · [Реестр34/137](implementation-evidence.json) · [Native UI](visual-review.md).
