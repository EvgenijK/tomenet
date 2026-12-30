# C013 — решение о приёмке

Статус: **accepted — scoped Linux core/native**, 2026-11-17.

Пользователь подтвердил: **«ок, принимаю»** после отчёта о реализации и
предоставления ссылок на финальные кадры. C013 и задачи SV-C013-001–005
завершены и приняты в описанных ниже границах.

## Принятый результат

Production decoding CHAR/CHAR_DIRECT/LINE_INFO, атомарная session map/effects
model, negotiated PLAY config, direct projection и server-driven restore;
native карта с existing HUD/resources, normal/big fit, hover/focus/resize.
Проверены PAUSE/FLUSH submissions и первая actual активация retained owner
через bounded loopback socket peer, включая сохранение палитры и ответ на
server request. Обязательная сверка реальных HTML/native кадров выполнена.

[Evidence](sv-c013-evidence.md) содержит команды, final hashes, результаты
независимых review, personally viewed кадры и точные checked/pending branches.
Эта приёмка не превращает scoped evidence в blanket runtime PASS трёх
canonical obligations. Denominator остаётся 1 outcome / 3 obligations.

## Сохранённые отсрочки и границы

- [Self-highlight опция](tasks/c013/deferred-acceptance.md) остаётся отложенной
  по отдельному решению пользователя до UX-согласования при C047. Обычный
  серверный символ и позиция игрока входят в принятый результат.
- Полный C014 lifecycle, reconnect/relog/quit и Lua/FILE/preferences integrations
  не принимаются этим решением. C014-005 проверен только в пределах первой
  actual активации. Неподдержанные baseline packets и destinations поздних
  surfaces пока завершают текущий narrow host явной ошибкой; произвольный поток
  полноценного игрового сервера этим evidence не сертифицирован.
- C016 message/SOUND triggers, C055 playback и прочие late consumers сохраняют
  своих владельцев. Existing deferred приёмки C012 не закрываются этим этапом.
- Проверены указанные Linux software/Xvfb paths. Непроверенные renderer/version/
  resource branches сохраняют свой статус. Windows/MinGW/Wine отложены по
  [правилу платформ](agents/platform-validation.md).

Canonical IDs, ownership, allocation, prerequisites, conditions и runtime
statuses не меняются автоматически: registration — отдельный workflow.
Отложенные работы не переоткрывают принятый C013 автоматически; эта приёмка
сама по себе не запускает реализацию следующих этапов.
