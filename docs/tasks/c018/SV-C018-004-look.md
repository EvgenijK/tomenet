# SV-C018-004 — Inspection сущностей и клеток

Статус: **accepted — Linux core/native/local-server**, 2026-12-02.
[Решение пользователя о приёмке](../../sv-stage-c018-acceptance.md).
Labels: enhancement, ready-for-agent

Primary ownership: `capability.target.look`, `capability.target.look-position`,
`capability.target.close-look` (6 obligations).
Зависимость:001; общие lifecycle/router с005 и native UI006.
[Контракт](source-contract.md), [snapshot](coverage.json).

## Работа

1. Реализовать неблокирующую look interaction: start `Send_look(0)`, candidate
   navigation d; manual navigation128+d. Игрок при этом не движется и enclosing
   movement/target-confirm packet не отправляется.
2. `p` toggles local ground mode, wire128 при обоих переключениях. Inspect grid:
   `l` normal / `x` roguelike отправляет133 только в manual mode; в candidate
   mode эта команда не становится confirm. Invalid direction сигнализирует
   ошибку/retry и сохраняет inspection открытым, в отличие от hostile002.
3. Escape/q закрывает inspection, очищает prompt и возвращает точную прежнюю
   hybrid-macro/input policy без fabricated close packet. Вложенный `:` chat
   и Ctrl+T capture сохраняются как caller seams005 для C028/C061; полный
   gameplay этих поздних owners не реализовывать и не заявлять готовым здесь.
4. LOOK serializer сохраняет строгую version границу: server >4.4.9.3 — s16,
   иначе u8 direction. Не унифицировать с TARGET/Friendly до потери old branch.
   Target descriptions/coordinates приходят001, не из terminal buffer.

## Минимальная проверка и готовность

В существующем production core пути: version boundary exact bytes, start/
navigation/toggle обе стороны/manual inspect, normal/rogue special key,
invalid retry и close no-packet. Общий lifecycle case с005, native route с006.
Минимум core, Linux; новую suite/широкую matrix не добавлять.

## Реализация и проверенный результат — 2026-12-01

`SV_TARGET_LOOK` использует неблокирующий app owner: candidate/manual
navigation,128 при обоих `p`,133 только при manual inspection и close без
wire packet. LOOK serializer сохраняет строгую границу server>4.4.9.3;
normal/roguelike keys проходят существующий keymap route.

Invalid input сохраняет Look и публикует feedback. Native shell показывает
его, а также сообщения о пока недоступных `:`/Ctrl+T children, в зарезервированной
полосе описания вне клеток карты. Следующая допустимая action убирает feedback.
Actual chat/capture и полный macro runtime остаются C028/C061/C053; notice
о недоступности не выдаётся за успешный child flow. Pending look inspect133
не завершает interaction и допускает последующий deferred close.

Default Linux build, production core cases `sv-map-ingress-check` и
ASan/UBSan/LeakSanitizer run прошли: version bytes, navigation/manual inspect,
invalid retry и close no-packet. Native/server r3/r4 и visual observations
прошли; окончательные результаты — в
[итоговом evidence](../../sv-c018-evidence.md). Пользовательская приёмка и
canonical registration отдельно.
