# SV-C024-010 — Дыхание и выбор предпочитаемого элемента

Статус: принят пользователем в составе C024 на Linux,2026-12-10; [решение](../../sv-stage-c024-acceptance.md).
Labels: enhancement

Зависимости — 001/002; C018/C019;012; согласованное Q2 для extended names.
Возможности — `breath-preference`, `cancel-breath-preference`, `breath`, `cancel-breath`.
[Контракт](source-contract.md#breath) · [Решения](questions.md) · [Снимок](coverage.json).

1. Breath всегда проходит direction/target и отправляет (MKEY_BREATH,0,0,dir,0,0); cancel — no-send. Preference доступна TRAIT_MULTI/POWER: letters a…g/a…m, codes0…12 по source order.

2. @ E49 substring priority сохраняет Ch кроме Cha,No,Li,Fr,Fi,Ac,Po,Co,In,So,Sh,Cha,Di. Esc name возвращает в selector, outer Esc отменяет весь flow. Отправка (MKEY_PICK_BREATH,br,0,0,0,0).

3. Не воспроизводить uninitialized corresp[7…12] legacy при TRAIT_MULTI. По решению Q2 явно кодировать extended names у MULTI: confusion7/inertia8/sound9/shards10/chaos11/disenchantment12, сохранив substring priority и прежние letter choices по lineage. Не ограничивать name lookup только буквенным списком. Legacy исправление вынесено в SV-IMP-046.

4. Проверить production trait gates, letter/name source priority и допустимость по решению Q2, nested/outer cancel, target/cancel и exact bytes. Damage/radius/cost без реальных данных — «—», без demo расчётов.

## Результат реализации,2026-12-09

Дыхание использует direction child; preference сохраняет буквенный список и substring priority. По Q2 extended names для multi-hued имеют явные коды7–12. Core и native проверяют выбор, отмену и точные bytes.

[Общий отчёт](../../sv-c024-evidence.md) · [Реестр34/137](implementation-evidence.json) · [Native UI](visual-review.md).
