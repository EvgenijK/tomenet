# SV-C016-007 — Уведомления Martyr/idle: consumer C012-DA-09

Статус: accepted — Martyr/idle recipient contract; actual C055 mute pending, 2026-12-01.
Labels: enhancement, ready-for-agent

Обязательная поздняя интеграция [C012-DA-09](../c012/deferred-acceptance.md),
новых owned C016 IDs нет. Зависимости: C012 semantic status ingress и 001/004
local message ingress. Audio playback и idle mute disposition принадлежат C055.

## Работа

1. По baseline `src/client/nclient.c:Receive_martyr/Receive_idle` описать
   применимые сообщения и их условия. Не добавлять собственные Character badges.
   Martyr latest payload не является occurrence queue: каждый применимый complete
   input обработать до следующего decode либо удержать bounded occurrence у
   ответственного owner. Same-value input не теряется от revision coalescing.
2. Вести уведомление в общий semantic message/history route, не renderer и не
   printf. FIFO body/form/idle C012 обслуживать через явного получателя; порядок
   совместно с другими occurrences и generation/account reset сохраняется.
3. Idle message зависит от baseline option/audio state (`mute_when_idle`,
   фактически заглушённые music/ambience). Не выводить «Auto-muted» из одного
   idle flag при отсутствии подтверждённого disposition. Согласовать narrow
   recipient/result seam с C055; actual audio-dependent branch оставить явно
   pending до его появления. Это не gate уже принятого C012.

## Готовность и минимальная Linux проверка

В existing production status→message flow проверить consecutive/same-value
Martyr inputs, idle occurrence с известным disposition, порядок/history и
generation reset; redraw/recreation/relog не повторяют уведомления. Не создавать
отдельную suite. Вернуть evidence либо точную pending границу в DA-09; primitive
status state и silent no-op не являются доставкой. Idle audio later caller
проверяется C055, без выдуманного PASS здесь.

Изменения SV-local. Только необходимый минимум production core checks;
расширение согласуется. Linux обязателен, Windows deferred; SDL automation
невидимо. Реализация/PASS не заявлены.

## Comments

## Production result — 2026-11-30

History-bound `SvApp` на каждом complete Martyr HUD input немедленно создаёт
baseline local `martyr N` occurrence до следующего decode, включая same-value
inputs. Renderer/latest-state чтение не восстанавливают и не повторяют сообщения.

Idle передаётся named synchronous optional `SvMessageReactions.idle` recipient
с actual C012 status FIFO sequence. Только подтверждённый mute disposition
разрешает baseline Auto-muted text. При успехе selective acknowledgement удаляет
ровно исходную idle occurrence, сохраняя соседнюю body/form работу в общей
bounded очереди; repeated ack возвращает STALE. Без реального audio recipient
`idle_audio_pending` видим, Auto-muted сообщение не фабрикуется, FIFO сохраняется.
Actual mute/music/weather behavior — pending C055, не PASS по callback contract.

[Production core](../../../.scratch/sv-c016/ingress-core/README.md) проверил
same-value Martyr, absent idle recipient, successful idle result contract с
однократной notice и selective ack, сохранение предшествующей body occurrence.
Это не audio playback evidence. Shared64 body/idle FIFO пока имеет явную
EVENT_OVERFLOW границу при отсутствии поздних C052/C055 recipients: очередь не
дренируется молча как часть message acknowledgement. DA-09 закрывается только
в проверенном message scope; audio-dependent branch остаётся pending.

## Приёмка пользователя — 2026-12-01

Задача принята в составе C016: [решение](../../sv-stage-c016-acceptance.md).
Поздние consumers и canonical registration сохраняют отдельные границы.
Предыдущий статус перед приёмкой: implemented — Martyr и idle recipient contract; actual C055 mute pending, 2026-11-30.
