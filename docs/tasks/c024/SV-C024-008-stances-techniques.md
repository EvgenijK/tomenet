# SV-C024-008 — Стойки и melee/ranged techniques

Статус: принят пользователем в составе C024 на Linux,2026-12-10; [решение](../../sv-stage-c024-acceptance.md).
Labels: enhancement

Зависимости — 001/002; C023 ability selection;012.
Возможности — `stance`, `melee-technique`, `ranged-technique` и их `cancel-*`.
[Контракт](source-contract.md#techniques) · [Решения](questions.md) · [Снимок](coverage.json).

1. Стойки: a/b/c→balanced/defensive/offensive0/1/2; минус→previous−1; list toggle и Esc no-send. Отправить (MKEY_STANCE,stance,0,0,0,0). Server остаётся авторитетом результата; prototype local loadout/rank/effects не определяют доступность.

2. Technique correspondence строится из32 mask bits, не из16 печатаемых legacy строк. В packet идёт исходный bit index, без повторного server compatibility shift старых melee indices. Empty mask даёт feedback/no-send. Реальные name tables содержат16 элементов: читать/искать только внутри их границ; high bits сохранять как raw bit/numeric identity, неизвестные names — «—» по Q1, без legacy OOB.

3. Letter и @ E79 exact case-insensitive name сохраняют defaults Sprint/Flare Missile. Name Esc прекращает flow, list toggle сохраняет состояние. Отправить (MKEY_MELEE/MKEY_RANGED,0,index,0,0,0). Не добавлять mimic-specific flush policy, которой в этих selectors нет.

4. Проверить production stance previous/cancel, sparse/high technique masks, letter/name identity, обе keysets и exact bytes. UI updates не подтверждают команду оптимистически. Combat fire/throw/attacks C026 не включать в этот flow.

## Результат реализации,2026-12-09

Стойки и техники используют настоящие битовые identities и bounded names, включая previous stance. Native проверяет press/hold/release/no-wrap и exact один send; сервер подтверждает смену stance. Неизвестные demo-показатели остаются «—».

[Общий отчёт](../../sv-c024-evidence.md) · [Реестр34/137](implementation-evidence.json) · [Native UI](visual-review.md).
