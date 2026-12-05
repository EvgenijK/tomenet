# 06 — Мигание ожидания подключения между MotD

Type: bug
Status: resolved
Assignee: login_fixes
Labels: bug

Источник: ручной просмотр пользователя, 2026-11-25, между C015 и C016.

## Наблюдение / запрос

После выбора персонажа сначала появляется MotD, затем коротко сообщение ожидания подключения, затем снова MotD.

## Ожидаемый результат

Убрать кратковременную замену MotD экраном ожидания либо показывать ожидание поверх уже отображаемого интерфейса.

## Критерии завершения

Успешный вход не даёт последовательности MotD → отдельный экран ожидания → MotD. Длительное ожидание, ошибка и отмена остаются понятными и доступными.

## Связанный контекст

[SV-C015-011](../../../docs/tasks/c015/SV-C015-011-play-reply-timeout.md) касается таймаута PLAY ACK, а [012](../../../docs/tasks/c015/SV-C015-012-post-ack-entry-stall.md) — прежнего post-ACK stall. Тождество причин с этим визуальным дефектом не установлено.

## Проработка — 2026-11-25

**Воспроизведение:** точная последовательность presented frames
`MotD → ожидание → MotD` пока не захвачена. Диагноз визуального дефекта
не объявляется; ниже подтверждённые production seams и план проверки.

### Подтверждённый контракт кода

- `src/client/sv/login/pregame.c:152–175`: WAIT_PLAY публикует
  `SV_PREGAME_PLAY_PENDING`; SELECTED и PLAY_ACKNOWLEDGED публикуют MOTD либо
  LIVE_HANDOFF в зависимости от `motd_complete`.
- `src/client/sv/login/login-view.c:24–28`: MotD presentation выдаётся только
  для MOTD; PLAY_PENDING возвращает view без MotD/overview/birth.
- `src/client/sv/login/flow.c:708–709` назначает WAIT_PLAY текст
  `Waiting for authoritative play acknowledgement...`.
- `src/client/sv/login/ui/endpoint-scene.c:1071–1073`: MotD имеет приоритет целого
  окна; `:1102–1105` для selected endpoint без MotD/overview/birth выбирается форма.
  Это показывает доступный путь замены surface, но не доказывает, какие состояния
  действительно были представлены в конкретном пользовательском входе.
- `src/client/sv/login/native-run.c:565–649`: flow poll, сбор view и draw происходят
  в одном native contact loop. Для точного RED нужно наблюдать эту границу,
  а не только утверждать наличие строк/enum в исходниках.

### Минимальный следующий шаг

1. В существующем controlled-peer seam `tests/sv/first-session.c` либо
   `tests/sv/guide-motd.c` записать компактную последовательность фактически
   presented surface kind на успешном existing-character entry. Использовать
   только искусственный аккаунт/пароль и изолированные library/profile.
2. Управляемо удержать PLAY ACK до хотя бы одного кадра WAIT_PLAY, затем отдать
   успех. RED — уже показанный MotD прерывается отдельной waiting surface;
   отдельно проверить до первого MotD. Не считать unit mapping самостоятельным
   доказательством всей пользовательской последовательности.
3. Если RED подтвердится, минимальный предпочтительный вариант: сохранить
   уже показанный MotD и отрисовать короткое ожидание поверх него. До первого
   MotD сохранить предыдущую устойчивую поверхность. Владельцем остаётся
   presentation/UI; wire state и PLAY ACK deadline не менять.
4. При введении такого retention очистить его при смене session generation,
   failed/cancel/back; underlying UI не должен принимать повторный выбор
   персонажа или acknowledgement не своего этапа.

**Проверки после исправления:** successful delayed ACK, timeout, Cancel и
отсутствие повторной отправки PLAY/повторного MotD acknowledgement. Использовать
минимальный существующий production seam под dummy/Xvfb; расширение suite
не выполнено и заранее не назначается обязательным.

**Готовность:** потребитель и границы исправления найдены; точный RED ещё нужен.


## Исправление — 2026-11-26

Получен точный presented RED на production endpoint с controlled peer и
220ms задержкой PLAY ACK: `MotD → WAIT_PLAY → MotD`.
[RED trace](../fixes-login/motd-baseline-red.log).

Исправлено: уже опубликованный MotD остаётся в login view во время PLAY_PENDING;
первое подтверждение MotD existing character больше не сбрасывается после ACK.
У создаваемого персонажа MotD по-прежнему впервые подтверждается после ACK.
Сетевой handshake, отправка PLAY, deadline и terminal session state не менялись.

[GREEN](../fixes-login/motd-green.log): visits=1, wait_after=0, prepared=1,
результат0. [Актуальный birth scenario](../fixes-login/birth-native.log) также
PASS: MotD показан после ACK, подтверждение приводит к preparation.
[Harness](../fixes-login/motd-trace.c) повторно использует актуальный controlled
peer из tests/sv/first-session.c и реальную отрисовку endpoint. Baseline RED binary
связан с двумя прежними production-файлами из HEAD; рабочие файлы не откатывались.

Проверки выполнялись без рабочего экрана и с изолированными library/profile.
Старая guide-motd fixture с фиксированными короткими задержками не уложилась в
свой800ms дедлайн и не используется как подтверждение; проверен актуальный
native birth driver. Постоянная suite не расширялась.

Адресный [timeout/cancel](../fixes-login/motd-timeout.log) также PASS:
после5s появляется предусмотренная ошибка PLAY ACK, Escape закрывает socket,
`prepared=0`, `phase=disconnected`; повторного MotD и отдельной WAIT_PLAY surface
нет. Exit1 endpoint в этом сценарии ожидаем и проверяется harness, который
завершается0. Сохранённый итоговый SDL error про texture не является transport
reason: фактическая показанная причина — таймаут, как видно в trace.

## Answer

Исправление внесено в SV и проверено в указанных границах.

## Приёмка пользователя — 2026-11-26

Пользователь после ручного просмотра текущего клиента подтвердил: «хорошо, все замечания считаю исправленными». Пункт принят и закрыт в рамках общей приёмки списка.
