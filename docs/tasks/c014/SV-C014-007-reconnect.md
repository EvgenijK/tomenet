# SV-C014-007 — reconnect через новое поколение и повторный login

Статус: accepted — Linux reconnect; canonical C032 prerequisite сохраняется, 2026-11-20.
Labels: enhancement
Owned ID: `capability.session.reconnect` (3 obligations).
Зависимости реализации: 006, quit/close owner 009 и интеграции 001–004.
Canonical prerequisites из coverage.json сохраняются; это порядок реализации.

## Работа

1. Перенести применимые решения `Receive_quit`, `Input_loop` и `retry_contact`
   SV-local: RETRY_LOGIN/ALWAYS_RETRY_LOGIN/SIMPLE_LOGIN, `client quit`, прочие
   server reasons и death-specific branches. Составить точную таблицу активных
   compile gates/причин; не превращать любой transport/protocol failure
   в бесконечный automatic retry. Death/final review остаётся C032.
2. От lifecycle результата вернуться к production account/character login,
   сохранив application window/resources и допустимые private runtime credentials.
   Reauthenticate/reselect character через существующий flow, не переиспользуя
   старое PLAY acknowledgement, world/request state или preparation handle.
3. До нового подключения закрыть старый generation: controls, deadlines,
   confirmations, input/macros/preferences callbacks, provider results и sends
   старой сессии не действуют. Account history переключить через 001; settings
   CFG/OPT автоматически не записывать. Character overlay строить из base.
4. Credential lookup привязан к исходной server/port/account identity.
   Отказ аутентификации возвращает ручной ввод; record не удалять и plaintext
   legacy fallback не подключать. Cancel/close во время retry корректно завершает
   parent, не запускает ещё одну попытку.

## Готовность и минимальная проверка

Существующий production lifecycle проходит live → permitted disconnect/client
quit → login → fresh live с новым generation; запрещённая retry ветка не
маскируется успехом. Проверить rejection/cancel, смену character/account и
отсутствие старых world/request/input/completion effects в новом соединении.
Сохранить конкретные reason/build branches и actual connection round trips;
полную игровую death сцену не имитировать для PASS C032.
Trace: `obligation.session.reconnect.{result,lifecycle,allocation-checks}`.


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

2026-11-20 — результат реализации и независимой проверки: Production client quit и Ctrl-Q проходят fresh login/live без старого world/request/input; произвольные failures не повторяются автоматически.
[Итоговое evidence C014](../../sv-c014-evidence.md) содержит команды,
final source/build/captures и проверенные/непроверенные границы.


## Приёмка пользователя — 2026-11-20

Принято в составе [C014](../../sv-stage-c014-acceptance.md) по прямому решению
пользователя. Исторические evidence и пределы проверок сохраняются; поздние
consumers и canonical runtime registration не объявляются выполненными.
