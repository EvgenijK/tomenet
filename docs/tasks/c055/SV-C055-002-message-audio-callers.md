# SV-C055-002 — Audio recipients сообщений и поиска в истории

Статус: planned, 2026-11-30.
Labels: enhancement, ready-for-agent

Узкая late integration [C016](../c016/README.md), не полный план C055 и не новые IDs.
Зависимости: production live audio owner C055, message policies C016004,
history/search C016005/006/008, idle notice C016007, effective options C045/C049.

## Работа и готовность

Подключить source-defined message highbeep/private-message paging и search
no-match/error bell к реальному audio recipient. Сохранить исходные option,
AFK/context/availability gates из Receive_message и c-xtra2.c; события возникают
при обработке соответствующего input, не из draw/revision/history replay.

Actual audio success/disabled/unavailable/error различаются. No-match оставляет
живой history parent с source-defined mark/mode/position; завершение playback
не открывает новый просмотр и не исполняет gameplay command. Для C016007
передать фактическое idle mute/unmute disposition через общий owner C055,
сохраняя пользовательский mute state и existing C012-DA-10. Один idle flag
не подтверждает Auto-muted. SOUND→lightning согласуется с C016003/C013 отдельно;
эта задача не заменяет полный SOUND decoder/audio pipeline.

В существующем audio/message flow добавить только actual message/search caller
и mute-result→notice там, где отсутствовало evidence; проверить once-only и
один stale/cancel context. Не создавать новую audio matrix или fake playback.
Пока recipient отсутствует, C016 хранит явную pending границу, а не PASS по intent.

Только минимальные Linux production-core проверки, расширение по согласованию;
Windows deferred, SDL automation невидимо. Реализация/PASS не заявлены.
