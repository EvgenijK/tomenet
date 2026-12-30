# C042 — Clipboard: caller из истории сообщений

Статус: planned, 2026-11-30.

Это узкое дополнение к canonical C042, не полный план всех clipboard outcomes.

| Задача | Результат |
|---|---|
| [SV-C042-001](SV-C042-001-recall-copy.md) | Ctrl+K из обеих историй C016 через общий clipboard owner |

C016005/008 предоставляют copy payload и parent continuation; actual clipboard
copy/failure выполняются и проверяются здесь. Paste и URL extraction остаются
остальному C042 scope. Новые capability IDs, перенос ownership и runtime PASS
этой подготовкой не заявлены. Linux обязателен, Windows deferred.
