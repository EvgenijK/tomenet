# SV-C018-006 — Native targeting и inspection на карте

Статус: **accepted — Linux core/native/local-server**, 2026-12-02.
[Решение пользователя о приёмке](../../sv-stage-c018-acceptance.md).
Labels: enhancement, ready-for-agent

Native input/presentation для001–005, без дополнительных capability IDs.
Зависимости:001–005 и production C013 map geometry/renderer.
[Принятая interaction model](../../capabilities/item-policy.md#children-focus-и-ввод),
[seams](implementation-seams.md).

## Работа

1. Native target/look child показывает настоящий режим, доступные actions,
   server description и semantic marker карты. Map targeting временно скрывает
   перекрывающий primary, HUD/live feed остаются; завершение/отмена восстанавливает
   прежний primary/focus. Child controls не закрывают нужные клетки карты.
2. Существующий map transform задаёт marker coordinates: TARGET_INFO передаёт
   legacy panel coordinates с padding13/1. Сохранить raw x/y, а zero-based map
   projection строить вычитанием13/1 по source contract; invalid/offviewport
   indicator скрыть, а не clamp к валидной клетке. Учесть negotiated map
   viewport, map fit, UI/OS scale и clipping. Не превращать wire x/y
   непосредственно в pixels, не менять viewport из-за fit и не вводить новый
   independent map geometry owner.
3. Description выводится читаемо с colour/control display policy; исходные bytes
   доступны модели001. Empty text и late response не должны выдавать старую
   информацию за подтверждённую новую цель. Нельзя восстанавливать отсутствующие
   target candidates из raster или обещать direct-cell selection без baseline
   protocol semantics.
4. Keyboard normal/rogue/keymap остаётся полноценным route001–004. Native
   controls передают те же semantic actions, focus/resize сохраняют active
   mode; pointer bindings допустимы только с точной owner semantics. Mouse-only
   новый protocol или обязательный новый entry point не добавляется.
5. Применить существующий Look HTML reference:
   `/home/svechnik/Projects/github_site/tomenet_interface/index.html:219–228`,
   `css/look.css`, `js/features/look.js`; сопоставить карту с throw-targeting
   `index.html:239–245`. Точные references и ограничения — в
   [seams](implementation-seams.md). Использовать утверждённые appearance/layout
   и source-backed controls; demo candidate/cache/direct-coordinate logic не
   становится production semantics. Для hostile нет отдельной dedicated scene:
   новый mockup не добавляется в scope автоматически.

## Минимальная проверка и готовность

Использовать существующие адресные возможности проверки production native UI:
убедиться в reachability keyboard/controls, корректности marker/description,
fit и primary restoration. Зафиксировать реально просмотренное изображение и
точные оставшиеся pending границы; не заявлять visual PASS по core assertions.
Новая native suite/actual-server matrix этим планом не назначается. Любые
автоматические SDL проверки только невидимо по `tests/README.sv.md` и после
выбора минимального scope по AGENTS. Linux; Windows deferred.

## Реализация и проверенный результат — 2026-12-01

Production native event gate допускает target/friendly/look entry и active
Target/Look input. После ручной проверки пользователя дополнительная frame,
head/description bands и direction controls удалены: вход в режим не меняет
map fit/bounds/cell geometry. Description/notice остаётся в существующей
верхней строке; legacy `[<dir>…]` скрыт только в native caption. Компактные
controls накладываются поверх прежней области. Перекрывающие Character/history
surfaces сохраняют owner для возврата; HUD/feed остаются видимы.

По уточнению пользователя pointer motion выбирает клетку, click подтверждает.
App coalesces intent, выполняет штатный manual128 и server-directed steps,
подтверждает133 после фактического достижения клетки. Look inspect сохраняет
active mode и server LOS rules; Target выбирает stationary position. Новых
wire packets, client-side candidates и server changes нет. Keyboard baseline
сохранён. Raw TARGET_INFO и единая app semantic cell projection не изменены.
Caption cache учитывает text revision/visibility/notice/generation.

Отдельно исправлены slow-output click retention и queued click во время
hover→manual toggle. Core regression cases вызывают production owner;
actual r7/r8 используют настоящие SDL motion/button events, включая click
перед первым manual draw. Generation/completion/resize/request-resume fences
сохраняются; focus/geometry changes отменяют pointer intent.

Default Linux build/core и ASan/UBSan/LeakSanitizer — PASS. Actual-server
software/wide/normal r7 и OpenGL/small/roguelike r8 — PASS: bounds неизменны,
верхняя строка видна, hover/click потреблены сервером, player не двигался.
Независимый адресный source review — открытых findings0, root просмотрел final
wide/small captures. Точные ссылки и identity — в
[актуальном evidence](../../sv-c018-evidence.md#исправления-после-ручной-проверки--2026-12-01).
Пользовательская приёмка и canonical registration отдельно; Windows deferred.

## Уточнение manual hover latency

Mouse motion больше не переключает в manual; p/button остаётся явным binding.
В manual marker получает separate pointer preview в том же событии, server
coordinates не подменяются, поздние ответы не возвращают marker к старой клетке.
Default core, sanitizer и actual-server software/wide/normal + OpenGL/small/rogue
PASS; адресный source review —0 actionable. [Точное evidence](../../sv-c018-evidence.md#мгновенное-наведение-в-manual--последующее-уточнение2026-12-01).

Финальное решение пользователя: сервер не меняем, automatic hover по
доступным целям не разрабатываем. Auto ignores motion, ЛКМ по клетке входит
в manual и сохраняет click-to-inspect/confirm. Default core/sanitizer и actual
software/normal + OpenGL/rogue прошли; pending server contract снят.
[Итоговая policy и evidence](../../sv-c018-evidence.md#итоговая-mouse-policy--решение-пользователя2026-12-01).
