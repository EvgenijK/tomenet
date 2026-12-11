# C017 — запросы сервера

Статус: **accepted — Linux core/native, запросы сервера**, 2026-12-01.
Реализация и проверка выполнены агентами; [итоговое evidence](../../sv-c017-evidence.md)
содержит production core ASan/UBSan/LeakSanitizer, native input/visual checks и
два actual local-server прогона по16 запросов (software/OpenGL).
[C017 и задачи001–007 приняты пользователем](../../sv-stage-c017-acceptance.md)
после просмотра клиента. Canonical registration остаётся отдельным действием.

C017 завершает пользовательский путь server requests: количество AMT, число
NUM, строка STR, подтверждение CFR и серверное прерывание REQUEST_ABORT.
Canonical scope — **9 outcomes / 27 obligations**; KEY answer/cancel уже
принадлежат A и не добавляются в denominator C017.
[Snapshot](coverage.json) сохраняет canonical rows без изменения allocation,
conditions и statuses; prerequisites всех девяти outcomes пустые.

| Outcome (`capability.request.`) | Результат | Основная задача |
|---|---|---|
| `answer-amt`, `cancel-amt` | Quantity grammar, max и ответ0 при отмене | 002 |
| `answer-num`, `cancel-num` | Initial/min/max, signed number grammar, повтор ввода и отмена0 | 002 |
| `answer-str`, `cancel-str` | Редактирование initial; пустой ответ отличается от ESC-string | 003 |
| `answer-cfr`, `cancel-cfr` | Строгий Y/N либо заданный default, с baseline правилами Escape | 004 |
| `abort-pending` | Прерывание только generic request по правилам его primitive | 005 |

## Задачи и порядок

| Задача | Результат | Зависимости реализации |
|---|---|---|
| [001](SV-C017-001-request-ingress.md) | Atomic ingress, typed identity и output lifecycle | Существующие protocol/session/app |
| [002](SV-C017-002-numeric-requests.md) | AMT через C005 quantity и отдельная NUM semantics | 001, существующий C005 |
| [003](SV-C017-003-string-request.md) | STR editor79, encoding и empty/cancel | 001; [Q1 решён](questions.md) |
| [004](SV-C017-004-confirmation-request.md) | CFR strict/default modes и version boundary | 001 |
| [005](SV-C017-005-abort-continuations.md) | REQUEST_ABORT, pause, parent/router и stale input | 001–004, C015/C016 seams |
| [006](SV-C017-006-native-request-ui.md) | Native child с wrapped prompt, editor и pointer/keyboard actions | 002–005 |
| [007](SV-C017-007-evidence.md) | Карта проверенного результата9/27 и точные pending границы | 001–006 |

Начало —001; затем002/003/004 можно выполнять независимо после согласования
общей identity/reply границы.005 собирает primitive-specific interruption и
живые parents,006 — native ввод/представление,007 — фактические результаты.
Это зависимости реализации, не новые canonical prerequisites.

## Что уже есть и что предстоит

В C014 появились decoder, request state, typed serializer и временный
keyboard UI. C017 продолжил этот production-путь: AMT использует C005 quantity,
NUM сохраняет signed/factor/all и range retry, STR ограничен79 wire bytes,
CFR использует strict/default rules. ABORT стал primitive-specific и не
затрагивает selectors. Добавлены native child/pointer controls, caret/selection,
Ctrl aliases и literal Ctrl+L paste, input fences и автоматический BP retry
после buffered ingress. Принятый C014 не переоткрывается.

[Source contract](source-contract.md) фиксирует точные baseline/default/cancel
правила. [Q1 закрыт](questions.md) решением пользователя2026-12-01: поле STR
ограничивается79 байтами игровой кодировки, NUL дополнительно. Открытых
продуктовых вопросов нет; остальное определяется существующими источниками
и принятым child layout. Само решение Q1 не было evidence реализации;
последующая реализация подтверждена отдельным итоговым отчётом.

## Проверки и review

Адресные C017 cases добавлены в существующий `sv-map-ingress-check`;
санитайзеры прошли. Native production probe проверил UI/input и clipboard,
лично просмотрены captures. На локальном сервере software и OpenGL прошли
одинаковые16 запросов: exact-once replies, настоящий server ID/type consumption,
возврат к history/overview, resize/draft и limit79. Source drift отсутствует.
Независимый review нашёл BP/ABORT ordering и Ctrl+Q/input ownership gaps;
actual image review — перекрытие overview постоянным feed. Все исправления
перепроверены на финальных software r4/OpenGL r5; карта полностью видна,
отдельная history/query и message retention сохранены. Финальных actionable
findings нет.

По решению пользователя предложение отдельного ручного `/testreqs`-сценария
не реализовано. Для порученной проверки использован изолированный существующий
actual-server harness в `.scratch/`; новых игровых тестовых меню нет.

## Границы

Полные item/spell/store parents — C021/C022/C024/C027; server-flow сценарии
donation/mail/casino/repair/quest и другие — C035. C017 даёт реальные generic
request interactions и проверяет существующие gameplay/map/history parents.
Поздние callers принимают свои end-to-end flows у себя; отсутствие такого
caller не заменяется fake success и не переносит его gameplay в C017.
Полный macro runtime — [C053001](../c053/SV-C053-001-preference-runtime.md),
с explicit integration из005. Новые chat/copy/capture children не назначаются.

Изменения локализовать в SV; legacy/shared исправления не входят в этап.
Только необходимый минимум Linux core checks через production путь, без новой
suite на каждую задачу. Расширение проверок согласуется заранее по
[AGENTS](../../../AGENTS.md). Windows/MinGW/Wine deferred по
[правилу платформ](../../agents/platform-validation.md). Автоматические SDL
запуски только невидимо по [инструкции](../../../tests/README.sv.md).
