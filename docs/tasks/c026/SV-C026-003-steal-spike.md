# SV-C026-003 — Кража, заклинивание двери и отмена

Статус: принят пользователем в составе C026 на Linux 2026-12-25. [Решение о приёмке](../../sv-stage-c026-acceptance.md).
Labels: enhancement

Возможности: `capability.combat.steal`, `cancel-steal`, `spike`, `cancel-spike`.
Зависимости: C019/C018, существующий Use(TV_SPIKE)/C025 sender; 005/006.
[Контракт](source-contract.md#direction) · [Snapshot](coverage.json).

1. Steal: normal `j`, roguelike Ctrl+A; всегда свежий `get_dir`-эквивалент,
   независимо от `command_dir`; `PKT_STEAL=115` + dir byte.
2. Spike: Ctrl+S в обоих keysets. При наличии `command_dir` использовать его,
   иначе спросить направление; `PKT_SPIKE=152` + dir byte. Отдельно шип
   не выбирать: сервер владеет поиском и допустимостью действия.
3. Подключить прямой Spike к уже существующему production sender/flow,
   сохранив Use(TV_SPIKE). C020 world input даёт образец direction integration,
   но не готовый Spike caller. Не менять canonical ownership C026
   и не переоткрывать приёмку C020/C025. C026 проверяет свой caller.
4. Сохранить direction semantics: `*` может дать target child, `-`/`+` —
   коды `10/11`; текущий сервер bad_dir отвергает их для Steal/Spike.
   Не превращать их в локальный поиск цели или успешную смежную команду.
   Недопустимая клавиша/отмена direction до send не отправляет исходный intent;
   собственные TARGET packets child не запрещены.
5. По 005 сохранить input ownership, generation, parent restoration,
   macro policy, no-duplicate и backpressure. Успех кражи/двери определяется
   сервером, включая энергию, доступность цели, шипов и rejection.

Минимальные production core проверки: ready direction только для Spike,
direct bindings, bytes, cancel и сохранность существующего Use(TV_SPIKE).
Отчёт по всем четырём outcomes и их ограничениям — в 006.

[Steal](../../../src/client/c-cmd.c#L1793) ·
[Spike](../../../src/client/c-cmd.c#L10573)

## Результат реализации, 2026-12-11

Production SV путь реализован. Linux build/core и actual local-server
normal/software/wide r4, roguelike/OpenGL/small r5 прошли в описанном объёме.
Границы по Steal, C053/C055 и Windows сохраняются в общем отчёте.
[Evidence](../../sv-c026-evidence.md) · [Реестр 11/45](implementation-evidence.json) ·
[Native UI](visual-review.md) · [Review](review.md).
