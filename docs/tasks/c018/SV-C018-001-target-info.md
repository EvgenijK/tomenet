# SV-C018-001 — Target coordinates и description

Статус: **accepted — Linux core/native/local-server**, 2026-12-02.
[Решение пользователя о приёмке](../../sv-stage-c018-acceptance.md).
Labels: enhancement, ready-for-agent

Primary ownership: `capability.target.read-description` (3 obligations).
Зависимость: существующий protocol/session/messages/map production путь.
[Контракт](source-contract.md), [seams](implementation-seams.md), [snapshot](coverage.json).

## Работа

1. Заменить временный message-only `PKT_TARGET_INFO` consumer полноценным
   decoded change → session presentation state. Хранить исходные x/y и bounded
   description bytes; UI не читает packet, legacy globals или `Term`.
   Прежнюю `SV_TEMP_TEXT` ветку target-info убрать из этого production route,
   чтобы typed change не удваивал сообщения.
2. Сохранить version boundary: server >=4.9.0.1 использует `%S`/MSG_LEN256,
   старее — `%s`/MAX_CHARS80. Fragmented packet не публикует часть состояния;
   complete packet и следующий sentinel применяются один раз с верным alignment.
   Сохранять colour/control/high bytes, отдельно строить display projection.
3. Пустое description обновляет координаты; не вводить автоматическое стирание
   предыдущего видимого текста вопреки baseline. Хранение latest description
   отличать от его актуальности для новой interaction. Новая попытка targeting
   без нового TARGET_INFO не делает старые coordinates новой подтверждённой целью.
4. Сохранить `target_history`/`targetinfo_msg` effects и отсутствие дублей:
   history/normal message ingestion вызываются по baseline conditions один раз,
   presentation update не повторяет сообщения из redraw. Настройки читать через
   существующий SV options owner; editor этих двух options остаётся C047.
5. Приём target updates не блокируется другим request; сетевой порядок сохраняется.
   Session reset/disconnect очищает target data и generations. Разовые сообщения
   отделены от latest state; никаких optimistic server-success/нового ACK.

## Минимальная проверка и готовность

Адресные cases в существующем production core пути: обе стороны version boundary,
fragment+sentinel, empty/control bytes, одно interleaving/reset и message-option
ветви. Не создавать отдельную suite. Готовность — настоящий ingress/state,
который используют002–006; вывод текста только в общий feed недостаточен.
Linux; дополнительные проверки согласуются по AGENTS.

## Реализация и проверенный результат — 2026-12-01

`protocol/protocol.c` публикует полный `SV_CHANGE_TARGET`; прежний target-info
`SV_TEMP_TEXT` consumer удалён. Session owner хранит raw x/y, latest source bytes,
retained nonempty text и отдельную text revision. App строит общую semantic
cell projection и freshness текущей попытки; вне viewport marker не выдумывается.

Непустой TARGET_INFO при `target_history=FALSE` обновляет immediate caption
даже вне target/look: результат friendly action виден и при обоих message
options=FALSE. Optional history routing не создаёт дубликаты; caption имеет
собственную revision для UI cache. Empty text двигает координаты без нового
сообщения и сохраняет предусмотренный baseline видимый текст.

Default Linux build, production `sv-map-ingress-check` и его core cases под
ASan/UBSan/LeakSanitizer прошли: bounded old/modern fields, fragment+sentinel,
raw/control bytes, empty update, options и session reset. Native/actual-server
проверка r3/r4 и review завершены успешно. Общий результат и
ограничения фиксируются в [итоговом evidence](../../sv-c018-evidence.md).
Пользовательская приёмка и canonical registration остаются отдельными действиями.
