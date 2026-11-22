# SV-C013-003 — единый ingress и порядок map effects

Статус: **accepted — scoped Linux core/native**, 2026-11-17.
[Решение о приёмке](../../sv-stage-c013-acceptance.md).
Labels: enhancement, ready-for-agent

Обеспечивает `capability.world.read-map`, без отдельного owned ID.
Зависимости: 002; existing C008/C011/C012 production owners.

## Работа и готовность

1. Подключить map decoder к existing app/session ingress и поддержанному dispatch.
   Не создавать независимый native/test runtime и вторую карту. Main thread
   последовательно применяет полный input и передаёт значимые effects до next.
   Ввести единое session ownership map/effects: сейчас SvSession их не содержит.
   Подключить existing `sv_rendering_decode/apply` для PALETTE/WEATHER/WEATHERCOL/
   SCREENFLASH к тому же app dispatch и preparation framing. Успех standalone
   rendering decoder не означает, что эти packets уже поддержаны SvProtocol.
2. Расширение supports_packet учесть в preparation: сохранить retained app,
   already-applied marker, exact deferred frames FIFO, partially decoded state
   и raw tail. Ни двойного применения, ни перестановки по отношению к status,
   palette/weather/controls. Старый deferred frame не откатывает новый state.
3. Связать submission boundaries с существующим control sink для 001; repaint,
   view rebuild и observation не создают новых one-shot effects. Backpressure
   удерживает обязательные данные; неизвестный protocol outcome отличать от
   известного packet с ещё отсутствующим consumer.
4. Определить явный production interface для native map consumer 004 и C014:
   session generation, владение app/map/resources, допустимость borrowed view,
   ordered drain и cleanup. C014 принимает actual socket/handoff/close/relog;
   здесь не строить второй transport loop ради раннего завершения этапа.
   Actual активация закреплена за совместной задачей
   [C014-005](../c014/SV-C014-005-live-map-activation.md); полный C014 outcome
   не prerequisite core C013 и не создаёт цикла с enter-game → read-map.
5. Зафиксировать соответствие `preparation.view.generation` и `app_generation`:
   это разные tokens, свежий app начинает с 1. Wire/app события проверять по
   правильному token, callbacks native owner — по внешней session generation;
   stale работа прошлого owner не становится актуальной из-за повторного 1.
   Preparation сохраняет borrowed graphics owner и внешние fonts/SDL renderer:
   таблица lifetimes и порядок release обязательны. Передать/rebind control
   sink до уничтожения старого native context; renderer caches/reset освободить
   до fonts/SDL renderer. Не считать все ресурсы owned одним preparation handle.

Минимальная проверка общего production core path: mixed complete/split map,
status и control inputs; map→palette/weather→FLUSH→map; FIFO/applied/tail граница; bounded backpressure,
no replay и stale rejection. Existing preparation suites целиком не повторять.

[Scope](../../sv-stage-c013-spec.md), [source contract](source-contract.md).
Linux обязателен; расширение проверок согласуется, Windows/MinGW/Wine deferred.


## Comments

2026-11-17 — production реализация и необходимый минимум Linux checks выполнены.
[Сводка evidence](../../sv-c013-evidence.md) фиксирует production owners, команды,
actual loopback socket/native путь, visual сравнение и точные checked/pending
границы. Непроверенные canonical branches не получают blanket PASS.
[Self-highlight отложен пользователем](deferred-acceptance.md); другие late
consumers сохраняют своих owners. Это не пользовательская приёмка/registration.

2026-11-17 — пользователь подтвердил «ок, принимаю». Задача принята в
[границах C013](../../sv-stage-c013-acceptance.md); предыдущие pending формулировки
выше относятся к состоянию до этого решения. Self-highlight и late flows
сохраняют отсрочки, canonical runtime PASS автоматически не меняется.
