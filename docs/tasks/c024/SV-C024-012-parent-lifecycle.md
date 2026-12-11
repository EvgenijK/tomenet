# SV-C024-012 — Владение spell flow, дочерние prompts и scoped macros

Статус: принят пользователем в составе C024 на Linux,2026-12-10; [решение](../../sv-stage-c024-acceptance.md).
Labels: enhancement

Зависимости — Идёт совместно002 и первым consumer004–011; C017/C018/C019/C021.
Возможности — Сквозные lifecycle/input obligations всех34 outcomes; primary ownership в coverage.json сохраняется.
[Контракт](source-contract.md#lifecycle) · [Решения](questions.md) · [Снимок](coverage.json).

1. Сделать явные C-owned interaction states и parent continuation для gameplay/Abilities/item/browse/store-origin API. Network/FILE/model updates продолжаются во время выбора; временный server child C017 приостанавливает и восстанавливает именно текущий шаг.

2. Generation, choice sequence и live identities проверяются перед consume и send. REQUEST_ABORT, kick/disconnect/reconnect/reload, busy deferral и backpressure не оставляют старые prompts или команды. Одна завершённая команда не повторяется после redraw/resize/focus.

3. Передать scoped PRF macro tail из C023 до его нынешней очистки в skills_complete; caller-specific safe_macros/abort/flush/continuation сохранить для каждого семейства. Не применять один cancel/flush ко всем prompts; school callbacks и mimic form остаются явными исключениями.

4. C025 владеет PKT_SPELL answer/cancel и item activation/Use, C027 магазинным caller, C028 полным чатом, C041 Guide, C053 arbitrary chains/WAIT/XWAIT. Подготовить явные интерфейсы возврата, но не заявлять их полную приёмку. Текущие C024 caller integrations не откладывать из-за границ этих этапов.

5. Использовать один необходимый production core набор для ownership/backpressure/child resume/stale generation, дополнив только caller-specific проверки004–011. Новая suite/harness и широкая матрица этим ticket не разрешены.

## Результат реализации,2026-12-09

App-owned spell parent интегрирован с item/direction/target/server request, cancel/resume и stale generation/slot/container/Lua epoch. Actual PRF проверяет normal safe-on/rogue safe-off и особую отмену direction. Form PRF effects ждут readiness, #/options предшествуют ! playback, ! идут LIFO. General C053 chains явно deferred.

[Общий отчёт](../../sv-c024-evidence.md) · [Реестр34/137](implementation-evidence.json) · [Native UI](visual-review.md).
