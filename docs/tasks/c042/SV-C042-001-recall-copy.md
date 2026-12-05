# SV-C042-001 — Ctrl+K: копирование из истории сообщений

Статус: planned, 2026-11-30.
Labels: enhancement, ready-for-agent

Actual caller canonical `capability.clipboard.copy` / `capability.clipboard.failure`.
Не полный C042: paste и extract-url не входят в эту узкую задачу.
Зависимость: [C016005](../c016/SV-C016-005-recall-interactions.md) и
[008](../c016/SV-C016-008-native-messages-ui.md), общий SV clipboard owner.

## Работа и готовность

Подключить Ctrl+K из обеих историй (Ctrl+P и Ctrl+O) к единому production clipboard
recipient. Source-defined строка либо multiline payload по применимому COPY_MULTILINE
берётся из текущей проекции истории (`c-xtra2.c:558–565` и important counterpart),
с учётом formatting/horizontal view; не подменять его всей retained историей.
Payload имеет безопасный lifetime при mutation/eviction и native UI recreation.

Успех или реальный отказ clipboard возвращает в тот же живой history parent,
сохраняя kind, position/offset и search state. Copy не закрывает историю,
не вызывает export/notes/clone и не меняет её occurrence count. Stale owner
не получает результат; ошибка не выдаётся за успешное копирование.

Проверить actual Ctrl+K→production recipient→clipboard/result и возврат в обеих
историях, переиспользуя общий C042 core flow; не создавать отдельный simulator,
новый harness или полную platform matrix. C016 seam/helper не является этим
поздним evidence и не требует предварительной реализации C042 внутри C016.

Изменения SV-local. Только необходимые Linux production-core проверки;
расширение согласуется по AGENTS, Windows deferred, SDL automation невидимо.
Canonical allocation/statuses и принятые этапы не меняются. Runtime PASS нет.
