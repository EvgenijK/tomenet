# SV-C014-008 — server portal relogin с новой identity

Статус: accepted — guarded TEST_SERVER target/cancel; public portal не проверен, 2026-11-20.
Labels: enhancement
Owned ID: `capability.session.portal-relogin` (3 obligations).
Зависимости реализации: production reconnect/close 007/009, 001–004.
Применимость: baseline SERVER_PORTALS/RETRY_LOGIN guards.

## Работа

1. В production protocol добавить atomic version/build-aware разбор PKT_RELOGIN
   по `Receive_relogin`: host, port, account, password, character, reason, delay.
   Partial packet ждёт продолжения без изменения live identity, malformed
   завершается понятной ошибкой; не отдавать known packet unknown recovery.
2. Получить private typed lifecycle control, закрыть старую сессию и передать
   точную target identity существующему login/reconnect path. Account history
   сохраняется для старого account до перехода, загружается для нового после
   подтверждения identity. Старые world/requests/commands не переходят.
3. Baseline delay*100ms реализовать неблокирующим deadline; ожидание обслуживает
   SDL и отмену. Signedness/range delay и активные guards сверить с baseline,
   не расширять wire contract догадкой. Cancel/quit отзывает pending target.
4. Portal password — временный приватный control, без history/CFG/логов или
   обратимой diagnostic copy. Не подставлять пароль исходной identity в target;
   применять существующую политику credential storage для целевой identity и
   успешного login, без нового auto-unlock loop. Очистить временные secret buffers
   на success/cancel/failure, сохранив лишь необходимую runtime copy.

## Готовность и минимальная проверка

Через настоящий decoder и lifecycle owner проверить split/complete portal,
точные target fields и delay, переход в fresh session, cancel во время ожидания
и stale old callback. Existing managed peer может дать детерминированный wire
case; full result требует actual login/round trip на целевом connection.
В evidence не помещать секреты. Неприменимый compile branch пометить явно,
а не объявлять выполненным.
Trace: `obligation.session.portal-relogin.{result,lifecycle,allocation-checks}`.


## Обязательная сверка с макетом

Изменяемые этой задачей native surfaces и lifecycle переходы обязательно
сверить по [visual acceptance C014](visual-acceptance.md), совместно с 010/011
на том же production consumer. Сохранить реальные кадры/применимый reference,
проверить отсутствие stale HUD/перекрытий и закрыть свои findings на final build.
Отсутствующий в макете UI не объявлять согласованным по предположению.
Существующий core PASS не заменяет visual acceptance; без неё visual часть
задачи остаётся pending. Не дублировать всю login/map suite.

## Ограничения и evidence

Изменения преимущественно в SV, без необязательного legacy/shared refactor.
Следовать [source contract](source-contract.md), ADR-0001–0006 и
[AGENTS](../../../AGENTS.md). Только необходимый минимум core-проверок через
production-путь на Linux; расширение набора заранее согласовать. Автоматические
SDL запуски — по [tests/README.sv.md](../../../tests/README.sv.md), через штатные
entry points либо `tests/sv_test_display.py`, без рабочего дисплея и звука.
Windows/MinGW/Wine deferred. Не создавать отдельную тестовую реализацию поведения.
Записать callers, revision/build, commands, expected/actual и pending limits
в evidence C014; план задачи не означает implementation/PASS или приёмку.


## Comments

2026-11-20 — по поручению пользователя запущены агенты реализации и независимой
проверки. Работа выполняется; implementation/runtime/visual PASS пока не заявлен.

2026-11-20 — результат реализации и независимой проверки: Atomic split control, другой port/account/character, target login, window/mouse wait cancel проверены в поддерживаемой build. Normal build feature остаётся выключенной.
[Итоговое evidence C014](../../sv-c014-evidence.md) содержит команды,
final source/build/captures и проверенные/непроверенные границы.


## Приёмка пользователя — 2026-11-20

Принято в составе [C014](../../sv-stage-c014-acceptance.md) по прямому решению
пользователя. Исторические evidence и пределы проверок сохраняются; поздние
consumers и canonical runtime registration не объявляются выполненными.
