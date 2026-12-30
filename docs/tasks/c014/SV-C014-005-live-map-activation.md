# SV-C014-005 — первая actual активация native live-карты

Статус: accepted — first activation и integration в C014 owner, 2026-11-20.
Labels: enhancement

Совместная integration задача C013/C014. Новых IDs нет; это slice
`capability.session.enter-game`, без заявления полной приёмки outcome C014.
Зависимости: C011 preparation, C013-002/003/004 core, existing C008 controls.
Не зависит от полной приёмки C013 или C014 и не создаёт цикла
enter-game → read-map → enter-game.

## Работа и готовность

1. Через existing `sv_login_flow_take_preparation` один раз передать prepared
   connection, retained app/protocol state, resources и pending work единому
   production session host. Согласовать app/session generations и lifetimes
   borrowed graphics/font/SDL resources по C013-003; rebind native control sink.
   Не создавать второй socket, decoder или live runtime для карты.
2. Подключить C013 native consumer к этому owner: ordered deferred FIFO перед
   raw tail, applied occurrences не replay; pending sends не теряются.
   Bounded read/write/tick/input/present обслуживают сеть и UI. До coherent
   accepted identity/map не разрешать неподготовленный gameplay input.
3. Known packets поздних consumers не пропускать через unknown recovery или
   success no-op. Явно определить поддержанные framing/routing/retention, лимиты
   и понятный failure при невозможности корректного продолжения. Retention
   полного бесконечного live stream не является решением. Выбранный actual
   flow не подтверждает остальные packet/version branches.
4. Получить actual connection→decode→map→native submission результат, включая
   ordering map update/PAUSE/FLUSH/adjacent update с C013-001. Использовать тот же
   production consumer, который проверен core; F6/synthetic input не заменяет
   этот результат. C013-005 фиксирует точные bytes/branches и checked/pending.
5. Обеспечить безопасный release этого host и отклонение stale callbacks;
   full reconnect/quit/relog, preference/Lua/FILE lifecycle и прочие outcomes
   C014 сохраняются у своих задач. Первая actual активация их не принимает.

Минимальный production-core check передачи/порядка и необходимое scoped Linux
evidence actual consumer согласовать с C013-005 без отдельной дублирующей suite.
Broad visual/provider matrix не назначается; расширение checks требует
согласования по AGENTS.md. Windows/MinGW/Wine deferred.

Evidence этой задачи возвращается в C013-005 и применимые
`obligation.session.enter-game.{result,lifecycle,allocation-checks}` только в
фактически выполненных пределах. Pending canonical statuses не менять
автоматически; пользовательская приёмка отдельно.


## Comments

2026-11-17 — actual loopback socket→retained preparation→тот же production
native map consumer проверен; два fresh pause ack, A/B/C intermediate submissions,
pre-bind palette и единственный server-request reply.
[Evidence и branch limits](../../sv-c013-evidence.md). Это bounded peer, не полный
TomeNET game-server corpus. Full enter-game/reconnect/quit/Lua/FILE/preferences
lifecycle и пользовательская приёмка C014 не заявлены.


## Приёмка пользователя — 2026-11-20

Принято в составе [C014](../../sv-stage-c014-acceptance.md) по прямому решению
пользователя. Исторические evidence и пределы проверок сохраняются; поздние
consumers и canonical runtime registration не объявляются выполненными.
