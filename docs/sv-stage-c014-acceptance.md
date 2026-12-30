# C014 — решение о приёмке

Статус: **accepted — Linux core/native и проверенный вход на настоящий сервер**,
2026-11-20. C014 и задачи SV-C014-001–011 приняты пользователем в текущих
проверенных границах.

Основание — прямое решение пользователя: **«тогда тут всё ок, этап принимаю»**
после ручной проверки клиента и разбора логов EU4.9.4.0.0.0. По сохранённому
[журналу](../.scratch/sv-eu-login-consumer-2026-11-20/implementation/eu-user-retest.log)
Thistle и Vortex дошли до native live с44строками карты и успешным rendering.
Mindblast в этом последнем запуске не зафиксирован; его успешный вход отдельно
не заявлен. Один отказ был серверным7-секундным cooldown после выхода вне города.
Процесс завершился штатно с exit0.

## Принятый результат

- Enter-game/readiness и устойчивый application/session owner, reconnect,
  guarded portal relogin, quit/close и отзыв старого ввода/состояния.
- Интеграции history/preferences/network controls/Lua и первая live-map активация.
- Проверенный live HUD, обязательная сверка с макетом и согласованные self AFK,
  opaque extra, Probability Travel. Связки C012-DA-01/06 приняты вместе с задачей010
  в проверенных Linux границах; непроверенные редкие ветви не получают runtime PASS.
- Согласованные временные приёмники startup и41дополнительного известного типа,
  реальные служебные ACK и user-controlled ответы. [Per-ID контракт](tasks/c014/temporary-packet-handlers.md)
  сохраняет точные временные ограничения и поздних владельцев.

[Evidence](sv-c014-evidence.md) содержит результаты build/core/native/visual и
проверенные/непроверенные ветви. [Итог41обработчика](../.scratch/sv-eu-login-consumer-2026-11-20/implementation/report.md)
сохраняет планы агентов, root review, corrections, hashes и scoped actual runs.
Denominator C014 остаётся4outcomes/12obligations.

## Сохранённые границы

Полные inventory/skills/spells/store/document/social/audio возможности остаются
C015–C055 у владельцев из per-ID контракта; временный приём их пакетов не означает
приёмку этих этапов. C016/C029 export child, C032 death/final review и C052/C053
полные macro flows сохраняют самостоятельную работу. Полный actual server corpus,
все41реальных серверных сценария, public portal и непроверенные renderer/version/
compile ветви этим решением не объявляются проверенными. Windows/MinGW/Wine отложены.

Эти ограничения сохраняют evidence и не переоткрывают принятый C014 автоматически.
Canonical IDs/allocation/prerequisites/conditions и runtime registration не меняются
автоматически: это отдельный workflow. Приёмка не запускает следующий этап.
