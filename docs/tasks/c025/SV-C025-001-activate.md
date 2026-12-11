# SV-C025-001 — Активация предмета и её отмена

Статус: принят пользователем в составе C025 на Linux, 2026-12-11; [решение](../../sv-stage-c025-acceptance.md).
Labels: enhancement

Возможности — `activate`, `cancel-activate`.
Зависимости — C018/C019 цель и направление, C021 селектор и дочерний
`PKT_ITEM`, применимые сценарии C024 и ответы `PKT_SPELL` в C025.
[Решение о переносе](../c022/questions.md#отмена-активации-предмета)

[Контракт](source-contract.md#activation) · [Интеграция004](SV-C025-004-integration.md) ·
[Снимок6/24](coverage.json).

1. Подключить штатный вход Activation с карты (`A`) и из satchel
   (контекстный `a`). Сохранить исходный слот инвентаря, экипировки
   или разрешённой сумки. Не вводить whitelist известных артефактов:
   baseline разрешает selector без фильтра activatable, сервер проверяет
   допустимость. При `uses_dir=0` отправить `ACTIVATE`,
   иначе выбрать направление или цель и отправить `ACTIVATE_DIR`.
   Для ненаправленного использования химиката из сумки сохранить её
   контекст для дочернего `PKT_ITEM`. Привязать continuation к успешно
   принятой отправке и исходной bag identity, используя имеющийся SV seam;
   не оставлять метку после backpressure failure/abort/stale generation.
   `ACTIVATE` = opcode93+i16be slot, `ACTIVATE_DIR` = opcode127+i16be slot+dir byte.
2. Escape в селекторе, при подтверждении выбора и при выборе
   направления или цели завершает действие без исходящего пакета
   активации и восстанавливает прежнего владельца. Target UI может успеть
   отправить собственные TARGET packets: запрет относится к активации.
   Отмена не оставляет
   ожидающего дочернего запроса или метки химиката.
3. Через штатный Linux-ввод проверить успешные и отменённые ветки,
   оба keyset, точные пакеты, выбор из сумки и применимый дочерний
   запрос. До отправки перепроверить generation, slot revision и bag generation;
   retry/redraw/resize не повторяют команду. При успехе дождаться авторитетного
   результата сервера. Минимальный core охват включить в005; новый harness не нужен.

[Gameplay](../../../src/client/c-cmd.c#L359) ·
[Satchel](../../../src/client/c-cmd.c#L1224) ·
[Activation](../../../src/client/c-cmd.c#L1986) ·
[Реестр C025](../../capabilities/native-coverage.json#L10575)

## Результат реализации, 2026-12-10

Production SV путь реализован. Финальная Linux сборка, существующие core
map-ingress/spells checks и локальные server journeys normal/software r9 и
roguelike/OpenGL r8 прошли. Соблюдена граница PKT_SPELL по Q1; server feature
не дорабатывался.

[Общий отчёт](../../sv-c025-evidence.md) ·
[Реестр6/24](implementation-evidence.json) · [Native UI](visual-review.md).
