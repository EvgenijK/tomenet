# SV-C013-002 — semantic map decoding и атомарная модель

Статус: **accepted — scoped Linux core/native**, 2026-11-17.
[Решение о приёмке](../../sv-stage-c013-acceptance.md).
Labels: enhancement, ready-for-agent

Обеспечивает `capability.world.read-map`, без отдельного owned ID.
Зависимости: existing C007 map core, C011 preparation contract.

## Работа и готовность

1. Перенести применимые main-map CHAR/CHAR_DIRECT/LINE_INFO branches baseline
   `Receive_char`/`Receive_line_info` в SV production decoder. Сохранить legacy и
   wide-glyph gates, negotiated 1/2/3/4-byte transfer, two-mask gate и RLE variants,
   attrs, координаты, player marker и различие direct/routed updates.
   Перевести 80 wire columns в map viewport по PANEL_X/PANEL_Y, сохранив роли
   вне карты. CHAR_DIRECT не записывать безусловно в persistent cells;
   LINE_INFO zero foreground не вызывает wipe/update, zero background сохраняет
   прежний terrain с baseline FEAT_SOLID fallback.
   CHAR x/y — signed8, LINE_INFO row — signed16 независимо от plain-char compiler
   mode; valid non-map части строки не malformed. Self bit0x80 выделяется для
   CHAR/CHAR_DIRECT через Receive_char начиная с4.7.3; правило не применяется к
   старым attrs/LINE_INFO. Позицию игрока
   из произвольного glyph не угадывать. CHAR→FLUSH→restore (projectile) сохраняет
   server-driven replacement; local timeout/expiry не заменяет restore packet.
2. Decoded semantic changes применяются к существующему session map owner;
   renderer не читает packets/Term/globals. Сохранить terrain/foreground identity,
   wipe/clear и frame semantics. Overview/minimap framing не выдавать за
   готовый C015 consumer; неизвестные роли не превращать в успешный no-op.
3. Полный packet/row валидируется до mutation. Partial input не меняет ни cells,
   ни indicators/revision/effects. Обеспечить generation/reset/stale rejection,
   bounded coordinates и раздельный decode error/waiting/backpressure.
4. Явно передать negotiated decode config: version, char transfer width,
   effective wire graphics mode и фактически отправленный в PLAY viewport.
   `protocol/login.c` отправляет 66×22/44 по options[7]; map rows берутся из этого
   контракта, а не из small layout, размера окна или позднего CFG snapshot.
   CHAR имеет порядок attr→glyph, LINE_INFO — glyph→attr.
   Максимум текущей legal row: `3 + 80 * (2 * (4 + 1) + 2) = 963` bytes,
   что помещается в existing capacity 1024. Не увеличивать buffer заранее;
   legal maximum и exact consumed bytes проверить в общем focused наборе.
5. Direct payload вне main-map viewport маршрутизировать в явный semantic
   destination/retention с generation и bounded failure. CHAR_DIRECT используется
   также Go/dice (C034/C035): полный consumer этих surfaces сюда не переносится,
   но известный packet не должен портить карту или превращаться в unknown/no-op.

Минимальная проверка: production decode→app/session→map, version/width/RLE/two-mask
различия, split+adjacent sentinel, invalid bounds, complete-row atomicity и stale
generation. Только необходимые cases в общем focused наборе с 005.

[Scope и ограничения](../../sv-stage-c013-spec.md),
[source contract](source-contract.md), [точные obligations](coverage.json).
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
