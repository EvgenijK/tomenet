# SV-C013-004 — native consumer основной карты

Статус: **accepted — scoped Linux core/native**, 2026-11-17.
[Решение о приёмке](../../sv-stage-c013-acceptance.md).
Labels: enhancement, ready-for-agent

Owned ID: `capability.world.read-map` (1 outcome / 3 obligations совместно с 005).
Зависимости: 002/003, existing C006/C007 resources/rendering, C012 HUD.

## Работа и готовность

1. Подключить packet-derived semantic map к native session surface через existing
   renderer/geometry/effects. F6 projection, test-only модель и готовая картинка
   не заменяют consumer. Использовать единый retained app/model по 003.
2. Normal 66×22 и big 66×44 полностью вписываются в доступное map area; shared
   transform для draw/hit testing, final-size resources, независимый map font.
   Resize/DPI/UI scale/repaint обновляют derived cache, не создают movement,
   не повторяют network/action effects и не меняют negotiated viewport сами собой.
3. Сохранить numeric glyphs, terrain под foreground/overlay, self indicator,
   актуальную клетку после wipe/removal/weather, palette и lighting. Подключить
   packet-derived consumers ранее проверенного C007 core, не переписывать его.
   Revisions, resource generation и session generation имеют разные lifetimes.
4. Применимые map options/resources доходят до реального consumer: player
   highlight, animation/no_flicker, solid-wall/font/graphics policy, ASCII/two-mask
   weather и effective palette/font/tiles по baseline. Полный editor/Save/Preview
   и приёмка всех поздних options не входят; применимость подтвердить исходниками.
   Уточнение17.11: отдельная self-highlight опция
   [отложена пользователем](deferred-acceptance.md) до UX-решения; обычный
   server-derived player glyph/position обязателен, highlight не получает PASS.
   Local `SvMapEffectOptions` передать effects owner. Server-projected
   wall/floor/torch lighting и font-map-solid-walls уже кодируются в glyph/attrs
   после Send_options: сохранить existing setup projection и wire результат,
   не рассчитывать это освещение повторно в renderer.
5. Карта сосуществует с existing HUD wide/small без подмены реальных значений
   demo-данными. Отложенные C012 HUD/Character/layout приёмки не переносить сюда.
   Target/movement/overview interactions остаются C018/C020/C015.
6. Подключить clocks/effects к owner 003 вне draw. У weather sound-intents есть
   bounded queue, её заполнение блокирует tick: назвать recipient/drain даже до
   C055. Ровно один occurrence получает delivery/ack либо явный disabled/unavailable
   optional-audio disposition с диагностикой; не оставлять очередь расти,
   не удалять молча и не replay при repaint. Audio playback PASS остаётся C055.
   Message→lamp-fainting и SOUND→lightning имеют поздние triggers:
   [C016-003](../c016/SV-C016-003-map-effect-triggers.md). Здесь pending эти
   caller branches, а не весь собственный map/weather path.
7. Выполнить [обязательную сверку с HTML-макетом](visual-acceptance.md): реальные
   парные browser/native кадры wide normal/big, small normal и одного UI150% сценария,
   применимые indicators, geometry/hit testing и transient before/during/after.
   Исправить собственные C013 appearance findings, повторить затронутые пары на
   final build. Без этой сверки native/visual часть задачи не завершена;
   core PASS может фиксироваться только отдельно с `visual pending`.

Необходимый core check вызывает тот же production map consumer; при фиксации
native результата показать packet→state→draw и geometry/hit agreement, границы
фактически просмотренного Linux пути. Broad visual/provider matrix не назначать.
Actual C014 connection/lifecycle отмечать pending до выполнения его consumer;
bounded native packet path не означает полной live приёмки outcome.
Actual connection→map→native вызов выполняется совместно с
[C014-005](../c014/SV-C014-005-live-map-activation.md) на том же consumer.

[Scope](../../sv-stage-c013-spec.md), [source contract](source-contract.md),
[controls](SV-C013-001-network-control-live-map.md), [evidence task](SV-C013-005-evidence.md).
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
