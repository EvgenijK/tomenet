# SV-C014-006 — полный enter-game и устойчивый владелец сессии

Статус: accepted — Linux enter-game и проверенный реальный вход; полные macro flows позднее, 2026-11-20.
Labels: enhancement
Owned ID: `capability.session.enter-game` (3 obligations).
Зависимости реализации: C011 preparation, C013 map core, existing C014-005;
интеграции 002/003/004 выполняются на этом же owner.

## Работа

1. Развить существующий `sv_session_preparation_run_native`, а не создавать
   второй live runtime. `sv_login_flow_take_preparation` уже удерживает connection,
   app/protocol и native resources; сохранить once-only transfer FIFO/raw tail,
   applied occurrences и unsent output. Проверить ownership всех данных после
   pregame cleanup: application preferences/Lua/diagnostics не становятся
   dangling bindings. C014-005 остаётся выполненным первым срезом.
2. Представить смысловой результат live loop для внешнего lifecycle owner:
   user quit, retry/relogin, portal, disconnect/failure. Один `int` и прекращение
   SDL loop недостаточны для нового login. У main-thread owner явные состояния
   preparation → live → closing → retry/exit; ожидания не блокируют сеть и UI.
3. Для выбранного и созданного character после PLAY acknowledgement опубликовать
   согласованные identity/map, принять результаты C011 и нужный profile.
   Gameplay input доступен только после готовности текущего поколения;
   lifecycle/control input обслуживается по своему контексту. Не включать
   movement/target/spell actions, принадлежащие следующим этапам.
4. Сохранить baseline profile/macro precedence и pending effects согласно 002.
   C052/C053 сохраняют actual macro consumers: явно передать им continuation,
   occurrences и cancellation contract, не исполнять raw keys прямо из login.
   Пока полная доставка слоёв/действий не доказана, полный canonical enter-game
   остаётся частично pending, даже при scoped acceptance текущего core.
5. Close отменяет generation-scoped work до освобождения владельцев; новые
   session/app generations согласованы явно и не обязаны быть одинаковыми.
   Known late packets имеют явный route/framing/bound/failure; unknown recovery
   и success no-op не подменяют отсутствующий consumer. Зафиксировать реальные
   ограничения game-server stream, не обещать неограниченное retention.

## Готовность и минимальная проверка

На том же production owner проверить selected/created entry, once-only adoption,
успех/отказ и disconnect до readiness, запрет преждевременного ввода, возврат
смыслового результата и stale input после смены поколения. Повторно использовать
C013/005 evidence без дублирующей map suite. Actual server round trip нужен для
полного allocation-checks; bounded peer подтверждает только свой срез.
Три obligations `obligation.session.enter-game.{result,lifecycle,allocation-checks}`
учесть раздельно, включая поздние macro flows.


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

2026-11-20 — результат реализации и независимой проверки: Selected и created Born вошли в actual native live; отмена до readiness не запускает host. Макро consumers/full server corpus не подменяются scoped PASS.
[Итоговое evidence C014](../../sv-c014-evidence.md) содержит команды,
final source/build/captures и проверенные/непроверенные границы.


## Приёмка пользователя — 2026-11-20

Принято в составе [C014](../../sv-stage-c014-acceptance.md) по прямому решению
пользователя. Исторические evidence и пределы проверок сохраняются; поздние
consumers и canonical runtime registration не объявляются выполненными.
