# SV-C015-002 — открыть, перемещать и закрыть overview

Статус: **accepted — Linux core/native в проверенных границах**, 2026-11-23.
Labels: enhancement

Владеет `capability.map.view-overview`, `capability.map.pan-overview`,
`capability.map.close-overview` и всеми тремя obligations каждого outcome.
Зависимость: 001; actual native consumer — 005.

## Работа и готовность

1. Неблокирующее interaction с явным input context: открыть mode0 или forced
   world mode1 через общий semantic action, запросить MAP ровно один раз на
   принятую команду. Нормативен `cmd_mini_map`, не demo fixture.
2. Сохранить восемь direction bitmasks и `5`/Space/`r` recenter; mode0/1,
   world/floor и normal/big различаются по baseline. Resize/redraw/focus не
   отправляют повторные MAP и не двигают персонажа. Retained command при output
   pressure не теряется и не отправляется повторно после retry.
3. `M` закрывает сразу; Esc при selector сначала делегируется 003, без selector
   закрывает overview. Снять local active state и обработать queued updates в
   baseline порядке Flush_queue через существующий C008 control seam.
   Восстановить действительный parent/input policy без воскрешения закрытой
   primary surface. Late network rows не открывают закрытую карту.
4. Сохранить normal/roguelike bindings и applicable macro policy; nested chat/
   screenshot используют явную continuation к C028/C061. Поздние consumers
   пометить pending, не подделывать успешный child result. Existing server request/
   pause suspend сохраняет overview и incoming updates; reply/abort возвращает
   только актуальный parent, без повторного MAP и replay submit gesture.
5. Следовать активному bitmask baseline, включая finding Q3; исправление
   северных диагоналей не включено автоматически. Version/build gates
   selector scrolling не включать глобальным legacy macro.

6. Переключение Local / World выполняет тот же semantic action: снять старый
   selector, согласовать requested/presented mode и readiness с001, сериализовать
   MAP относительно текущего burst: один отправленный MAP и один pending action
   по решению Q2a; дальнейшее действие получает явный busy без смены mode.
   Быстрые переключения/BP не смешивают данные и не дают повторного send.
   Pending mode отображается как ожидание, а не title прежних rows; selector
   недоступен до готовности соответствующего ответа. Повторный open и переход к locate/другой primary
   проходят [общую transition policy](source-contract.md): semantic close и drain,
   либо явный reject недопустимого open, без скрытой смены owner.

Минимальная проверка production interaction→serializer: mode0/1 exact MAP bytes,
8 directions+center, один send при retry, zero send на redraw/close, restoration,
resize/focus/disconnect и stale rejection. Один сценарий может покрывать общие
lifecycle/allocation-checks для трёх outcomes; native проверка принадлежит 005.

[Coverage 7/21](coverage.json), [source contract](source-contract.md).

## Обязательная сверка с макетом

[Visual acceptance C015](visual-acceptance.md) — условие завершения native частей
всех трёх owned outcomes: Local / World, открытие/переключение, pan/recenter,
закрытие и восстановление parent/focus на actual consumer005. Проверить реальные
browser/native пары wide/small и before/during/after на final source/build.
При visual pending допустим лишь явно ограниченный core milestone. Нельзя
объявлять эту задачу полностью готовой по одному packet/input PASS.

## Результат реализации — 2026-11-20

Production путь реализован. Core и actual native host проверки, обязательные
browser/native wide/small pairs, hashes и независимые reviews собраны в
[evidence C015](../../sv-c015-evidence.md). Software и OpenGL проверены невидимо
на Linux/Xvfb; canonical registration и пользовательская приёмка не выполнены.
Поздние C028/C061/C052–C054 consumers имеют явный pending scope в evidence;
их отсутствие не выдаётся за полный PASS всех21 obligations.

2026-11-23 — [принято пользователем в составе C015](../../sv-stage-c015-acceptance.md).
Исторические pending формулировки выше относятся к моменту соответствующих проверок;
точные поздние consumers и ограничения сохраняются согласно решению о приёмке.
