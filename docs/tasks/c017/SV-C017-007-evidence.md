# SV-C017-007 — Покрытие и результаты C017

Статус: accepted — пользователь принял текущий проверенный Linux scope, 2026-12-01.
Labels: enhancement

Сводит **9 outcomes / 27 obligations** из [snapshot](coverage.json).
Зависимости:001–006; подготовка этого файла не является evidence выполнения.

## Работа и готовность

1. Для каждого exact ID записать result/lifecycle/wire: production caller,
   applicable version/build branch, выполненный результат и artifact либо
   точный pending/deferred owner. Общий сценарий может покрывать несколько
   obligations; не создавать отдельную suite на каждый ID.
2. Использовать только необходимый минимум core checks production пути001–005:
   fragmented/chained decode и CFR version boundary; numeric grammar/range/
   cancel; STR empty/ESC/encoding/согласованная длина; CFR defaults; typed exact
   bytes, abort scope и общий pressure/lifecycle/parent flow. Старое synthetic
   KEY evidence не подтверждает AMT/NUM/STR/CFR.
3. Проверить согласованный в Q1 предел поля STR79 байт игровой кодировки и
   фактическую native reachability006. Не заменять
   пользовательский ввод screenshot одной плашки или direct encoder test.
   При отсутствии выполненных native/server results явно сохранить pending;
   enqueue reply не является доказательством authoritative gameplay success.
4. Поздние actual callers C021/C022/C024/C027/C035/C053 остаются своим этапам.
   Их отсутствие не скрывать за общим PASS9/27. Canonical statuses не менять
   автоматически из-за task completion: runtime registration и пользовательская
   приёмка остаются отдельными действиями.
5. Итоговый отчёт `docs/sv-c017-evidence.md` вести по реальным результатам,
   с final source/build identity и ограничениями. При подготовке плана он ещё
   не был создан; результат реализации приведён ниже.

Текущий scope — Linux; historical Windows conditions сохраняются в snapshot,
но Windows/MinGW/Wine deferred и не блокируют Linux приёмку. Новая harness,
broad suite или расширение проверок предварительно согласуются по AGENTS.

Существующие core места для адресных cases: `tests/sv/temporary-interactive.inc`
через `map-ingress.c`, `tests/sv/messages.c`, `tests/sv/map-interaction.c`.
Primitive quantity suite не дублировать; C017 проверяет её реальный server caller.

## Review подготовки — 2026-12-01

Три агента повторно проверили готовые документы: baseline, production seams и
allocation/границы. Уточнены точный CFR version gate и отсутствие starvation
ABORT при busy request. Snapshot программно совпал с canonical9/27 и SHA256;
все IDs назначены задачам, локальные Markdown targets существуют, diff whitespace
проверен. Это проверки документов, не runtime evidence. На момент review Q1
оставался открытым; последующим решением пользователь выбрал поле STR79 байт,
Q1 закрыт,003 готова к реализации. Код и тесты этим решением не изменены.

## Результат реализации — 2026-12-01

[Итоговый отчёт](../../sv-c017-evidence.md): Linux production core с
ASan/UBSan/LeakSanitizer PASS; scoped native UI/input probe PASS; actual local
server software r4 и OpenGL r5 — по16 запросов, exact-once replies и реальная
server ID/type consumption. Исходники во время прогонов не изменялись.
Independent review findings исправлены; финальный review — без actionable
замечаний. Исходный failed r1 из-за lifetime буфера в scratch observer сохранён
как failed и не переписан как PASS; production исправления для него не потребовались.
Финальные r4/r5 повторены после закрытия найденного feed/overview overlap;
полная карта видна, history/query и message retention сохранены. Прежние
успешные r2/r3 относятся к состоянию до этого presentation fix.
Подробные 9/27 checked/pending границы, артефакты и late callers — в отчёте.
Canonical allocation/statuses не изменены; пользовательская приёмка отдельно.

## Приёмка пользователя — 2026-12-01

Задача принята в составе C017: [решение](../../sv-stage-c017-acceptance.md).
Поздние callers и canonical registration сохраняют отдельные границы.
