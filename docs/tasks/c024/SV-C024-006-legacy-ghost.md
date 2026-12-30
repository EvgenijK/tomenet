# SV-C024-006 — Старая realm-магия и способности призрака

Статус: принят пользователем в составе C024 на Linux,2026-12-10; [решение](../../sv-stage-c024-acceptance.md).
Labels: enhancement

Зависимости — 001/002; C021 book selector;012.
Возможности — `cast-legacy`, `cancel-cast-legacy`, `ghost`, `cancel-ghost`.
[Контракт](source-contract.md#legacy) · [Решения](questions.md) · [Снимок](coverage.json).

1. Реализовать shared SV legacy spell chooser по server formatted lines: непустая строка без literal unknown считается usable, порядок baseline/max9 сохраняется. Отсутствие usable spells и cancel — разные результаты, без activation.

2. Lowercase даёт index, uppercase — index+64 (реальная альтернативная команда). Space/*/? управляют видимостью списка. Не подменять uppercase описанием или verification.

3. Realm branch выбирает подходящую skill tval book из inventory/equipment, сохраняет slot и отправляет action_mkey/book/spell/dir0/item0/aux0. Ghost U разрешён только ghost state, REALM_GHOST chooser отправляет GHOST opcode+i16 (3 bytes), без ACTIVATE_SKILL.

4. Проверить production usable/unknown/empty, case difference, cancel книги и spell, ghost/non-ghost, exact wire и live invalidation. Переход смерти/в ghost принадлежит lifecycle owner, а не этой задаче.

## Результат реализации,2026-12-09

Realm/ghost используют server lines/masks и exact wire, обычное/uppercase alternate остаются разными действиями. Core покрывает realm/cancel/version semantics; текущий локальный сервер отдельно подтверждает Ghost и отказ non-ghost.

[Общий отчёт](../../sv-c024-evidence.md) · [Реестр34/137](implementation-evidence.json) · [Native UI](visual-review.md).
