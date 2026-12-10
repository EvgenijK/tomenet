# SV-C024-001 — Метаданные магии и модель сессии

Статус: принят пользователем в составе C024 на Linux,2026-12-10; [решение](../../sv-stage-c024-acceptance.md).
Labels: enhancement

Зависимости — C014 transport/startup handoff; C012/C023 данные персонажа.
Возможности — `read-metadata`.
[Контракт](source-contract.md#metadata) · [Решения](questions.md) · [Снимок](coverage.json).

1. Заменить только SPELL_INFO, POWERS_INFO и TECHNIQUE_INFO receive-only handlers полноценными SV decoder/model updates. Сохранить pre-live startup handoff и порядок retained frames, а не только live ingress. SPELL_INFO хранит три bitsets, realm/book/line и исходный attributed text; POWERS_INFO — четыре RF4/5/6/0 masks; TECHNIQUE_INFO — две32-bit masks.

2. Применять запись атомарно после полного decode. Проверять размеры/индексы, не терять неизвестные биты и raw bytes, различать отсутствие и пустые данные. SPELL_INFO/POWERS_INFO подтверждают ACTIVATE_SKILL по baseline; TECHNIQUE_INFO этого не делает.

3. Связать данные с generation и revision модели. Очистка сессии/reload инвалидирует производные списки; UI не читает legacy globals/Term. Live update сохраняет битовую идентичность, а не номер строки после фильтрации.

4. Необходимый core минимум: fragmented/coalesced decode, неполная запись без частичного apply, RF0/high bits, startup→live и reset; проверка вызывает production SV path. Сам metadata PASS не принимает применение способности.

## Результат реализации,2026-12-09

SV-local session model и атомарные typed decoders SPELL_INFO/POWERS_INFO/TECHNIQUE_INFO подключены к startup/live protocol. Fragmentation, raw text/masks, invalid bounds и reset проверяются metadata_cases и map ingress.

[Общий отчёт](../../sv-c024-evidence.md) · [Реестр34/137](implementation-evidence.json) · [Native UI](visual-review.md).
