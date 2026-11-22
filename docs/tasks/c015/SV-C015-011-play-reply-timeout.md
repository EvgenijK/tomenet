# SV-C015-011 — ограничить ожидание подтверждения входа

Статус: **timeout implemented; scoped Linux/real local server checks PASS; EU re-entry pending**, 2026-11-21.
Labels: bug, ready-for-human

Новый дефект при ручной проверке C015: после выбора существующего персонажа
клиент бессрочно показывает «Waiting for authoritative play acknowledgement».
Принятые этапы не дополняются; исправление относится к текущему C015.

## Подтверждённое наблюдение и границы диагноза

Отладчик в настоящем клиенте: peer4.9.4.0.0.0, graphics1, PLAY16248 bytes,
полная отправка, WAIT_PLAY, пустой входной буфер, последующие keepalives уходят,
PLAY ACK не поступает. Интерфейс и обработка кадров продолжают работать.
Отсутствие ограничения ожидания подтверждено в SV; причина отсутствия ACK
на игровом сервере **не установлена**. Это не доказательство ошибки сервера.

Сохранён только PLAY payload, без credentials и списка персонажей; его первый
байт восстановлен как PKT_PLAY, поскольку keepalive уже перезаписал его в
буфере отправки. Длины, заголовок,199 boolean options, viewport66×44 и15995
visual bytes корректны. Этот пакет принят изолированным настоящим сервером
4.9.3.0.2.0: startup, identity и runtime готовы. Это проверка формата с локальным
сервером, а не подтверждение совместимости с молчащим игровым peer.

## Решение и критерии

- Сохранить SDL3 `Net_start` (`src/client/nclient.c`) deadline5 seconds после
  отправки PLAY; начать отсчёт после полной отправки соответствующего output.
- Keepalive не продлевает ожидание. Доступный ответ читается до проверки срока;
  успешный ACK отменяет применимость этого ограничения.
- При истечении срока закрыть connection, оставить устойчивое состояние
  ошибки и понятный текст с предложением Cancel и нового подключения.
  Запоздавший ACK не возобновляет попытку; повторной автоматической отправки
  PLAY нет. Ресурсы и выбранный режим графики не меняются.
- Обычный успешный вход и открытие overview сохраняются.

Реализация: `login/flow.c`, attempt-owned поля `SvSessionWire` в
`login/flow-internal.h`. Legacy/common не изменены.

## Проверки

Артефакты: [рабочий каталог](../../../.scratch/sv-c015-login-stall-2026-11-21/).

- [RED](../../../.scratch/sv-c015-login-stall-2026-11-21/red.log): добавленный
  вариант существующего production first-session check получает полный PLAY,
  отвечает только keepalives, не получает закрытия и не видит timeout surface.
- [GREEN](../../../.scratch/sv-c015-login-stall-2026-11-21/green3.log): тот же
  сценарий завершён exit0; проверены закрытие сокета, отсутствие preparation
  handoff, DISCONNECTED и точный смысл пользовательского сообщения.
- [Кадр ошибки](../../../.scratch/sv-c015-login-stall-2026-11-21/green3/play-timeout.png)
  лично просмотрен: заголовок/сообщение/Cancel читаемы и не перекрываются.
  Retry остаётся disabled по существующей политике после отправки PLAY;
  сообщение направляет к Cancel.
- [Успешный C015 native path](../../../.scratch/sv-c015-login-stall-2026-11-21/c015-native-success.log):
  exit0, настоящие production login/application host/overview,19 стадий;
  [метаданные](../../../.scratch/sv-c015-followup-2026-11-21/visual/native-wide-login-timeout-regression/command.json).
- [Linux build](../../../.scratch/sv-c015-login-stall-2026-11-21/final-build.log)
  PASS; `git diff --check` PASS. Все автоматические SDL-прогоны — Xvfb/dummy audio.

Команда регрессии после сборки `sv-first-session-check`:

```sh
python3 tests/sv_test_display.py --mode virtual --timeout 25 -- \
  python3 .scratch/sv-c015-login-stall-2026-11-21/run-silent.py green3
```

Дополнительный исторический `c011-preparation` successful fixture достигает
готовой identity/runtime, затем падает на старом ожидании deferred frames21
вместо фактических3. Контрольная сборка кода **до** этого исправления падает
там же ([baseline](../../../.scratch/sv-c015-login-stall-2026-11-21/baseline-success.log),
[после](../../../.scratch/sv-c015-login-stall-2026-11-21/success.log)). Не выдаётся
за PASS; отдельно записано SV-IMP-013. Набор исторических тестов не расширялся.

Не подтверждены: устранение причины молчания настоящего peer, успешный ручной
повторный вход и пользовательская приёмка C015. Исправленный клиент открыт
для этой проверки. Windows отложен по действующему правилу платформ.

## Comments

2026-11-21 — повторный ручной вход получил PLAY ACK и END, затем остановился
до первой identity. Это отдельный сценарий [012](SV-C015-012-post-ack-entry-stall.md),
который не устранён ограничением ожидания ACK; успешный вход до карты пока
не подтверждён.

2026-11-21 — дополнительный real local4.9.4 whole-owner F1 при намеренной
TCP потере подтвердил actual full PLAY write → timeout5071ms, читаемый error
surface, штатный Cancel и server EOF. [Итог локального плана](../../../.scratch/sv-c015-local-plan-2026-11-21/report.md).
Это проверка011, не устранение причины публичного012.
