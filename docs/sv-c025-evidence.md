# C025 — Реализация предметной активации и общего Use

Дата: 2026-12-10. Реализовано и проверено на Linux, включая настоящий локальный
сервер. Принято пользователем 2026-12-11; [решение](sv-stage-c025-acceptance.md).

[Реестр6 capabilities /24 obligations](tasks/c025/implementation-evidence.json) ·
[Native UI](tasks/c025/visual-review.md) ·
[Независимая source-проверка](../.scratch/sv-c025-implementation/final-source-review.md).

## Результат

Добавлены Activation с карты (`A`), satchel (`a`) и контекстного меню,
а также общий Use (`/` и меню выбранного предмета). Сохраняются исходный slot,
uses_dir, equipped/carried/bag dispatch и server-authoritative gameplay.
Существующий Browse book не изменён. Книга и набор ловушки передаются в C024
без повторного первичного выбора; дети используют его реальные Lua rules.

Серверный PKT_SPELL использует отдельную ограниченную очередь и school
choose-only flow с SELECT. Заданная книга фиксируется; отмена без ответа.
Ответ сохраняет legacy16-bit wire semantics, не вызывает cast callbacks.
По решению пользователя серверный feature не завершается; клиентская
совместимость проверяется отдельно от недоступного штатного business result.

Native UI переиспользует UI-kit и существующие JSON-настройки. Данные и ввод
остались в C. Родительская item surface сохраняется и приостанавливается для
children. В предметном селекторе исправлен wrap стрелочной навигации;
стрелки/Num останавливаются на границах. Scoped item macros сохраняют хвост
до собственного асинхронного server child; новая команда/abort закрывает
ожидание. Chemical context привязан к сумке и очищается при её закрытии.

Изменения production ограничены `src/client/sv`; legacy, shared Lua scripts
и production server не изменены. Общий macro executor C053, combat C026 и
store C027 не объявляются завершёнными.

## Проработка интерфейсов до реализации

По прямому запросу пользователя назначены три отдельных агента:

- [Activation](../.scratch/sv-c025-implementation/design-activation.md).
- [Общий Use](../.scratch/sv-c025-implementation/design-use.md).
- [Серверный выбор заклинания](../.scratch/sv-c025-implementation/design-server-spell.md).

Все три проработки завершены до реализации соответствующих интерфейсов.
Новых продуктовых вопросов не возникло; Q1 о PKT_SPELL решён пользователем.

## Core и сборка

[Машиночитаемый результат и source hashes](../.scratch/sv-c025-implementation/core-results.json).

| Проверка | Результат |
|---|---|
| Linux tomenet-sv + существующие map-ingress/spells targets | PASS, [build-final](../.scratch/sv-c025-implementation/build-final.log) |
| Production map-ingress/items/input regressions | PASS, [core-items-final](../.scratch/sv-c025-implementation/core-items-final.log) |
| Production spells/Lua/server choose/supplied item | PASS, [core-spells-final](../.scratch/sv-c025-implementation/core-spells-final.log) |

Добавлен только необходимый минимум в существующие core checks. Они вызывают
production dispatch/app/decoder/model/sender; test-only gameplay реализации
нет. Старый cancel-only SPELL fixture заменён реальным C025 school/request
охватом в существующем spells target. Новая suite/harness не создавалась.

Во время проверки обнаружены и исправлены selector wrap, преждевременная
очистка item macro tail, очистка chemistry parent и регрессия общего spell
entry для C023 mkey0. Последняя исправлена с восстановлением старого контракта;
существующая C023 regression проходит. Финальная source-проверка также выявила
и закрыла stale-tail при смене semantic mouse owner и потерю tail у
Use→C024→server child. Для них добавлены адресные production-регрессии в
существующий core. Ранние прогоны сохранены как история; final logs относятся
к последней сборке после всех исправлений. Существующий graphify graph обновлён.

## Локальный сервер и native UI

Итоговые прогоны выполнены в
[существующем адаптированном C024 observer](../.scratch/sv-c025-implementation/live/).
Используются настоящие серверные обработчики и production SDL input loop,
изолированные network namespace, library/save/data и одноразовый профиль.
Scratch server hooks подготавливают предметы и наблюдают state, не заменяют
игровое поведение. PKT_SPELL caller/continuation не дописываются.

| Итоговый запуск | Конфигурация | Результат |
|---|---|---|
| [r9](../.scratch/sv-c025-implementation/live/r9/results.json) | normal/software | PASS, client exit0 |
| [r8](../.scratch/sv-c025-implementation/live/r8/results.json) | roguelike/OpenGL | PASS, client exit0 |

Оба связаны с одной финальной production сборкой. Проверены hashes всех154
production objects; source/resource drift отсутствует, временные server
processes остановлены. Observer hashes и полные команды находятся в реестре.

Настоящий сервер подтвердил расход ration и potion через Use, дыхание red
dragon armour с recharge, teleport Colannon с recharge, wood chips→charcoal,
mix химикатов в mixture99 и cast из выбранной книги: mana551→521 в r9,
551→523 в r8 с регенерацией; сервер сообщил об успешном заклинании.
Проверены exact packets, отмены, supplied kit→load, satchel `a`, возврат item
parent, scoped PRF, arrows/Num press/hold/release/no-wrap и disconnect cleanup.
В r9 дополнительно наблюдались расход trap kit и стрелы; полного повторного
подтверждения C024 trap gameplay этап не заявляет.

Новый SELECT проверен явно помеченным fixture-origin PKT_SPELL через production
decode/owner/UI: fixed book, описание, поиск с неизменной геометрией, навигация
и cancel без ответа. Exact reply/unknown-book проверены core. Это не штатный
server business request и не серверный игровой roundtrip.

Исторический r7 прошёл реальные gameplay flows, затем его injected SELECT
закрылся с stale notice; наблюдался только keepalive, без SPELL/ACTIVATE_SKILL.
Конкретная причина invalidation до наблюдения revision не доказана. Он не
объявляется PASS. В финальном normal r9 fixture request вводится после
завершения inventory updates; stale-проверка production не ослаблялась.

[Подробный native/server отчёт](../.scratch/sv-c025-implementation/live-report.md).

Автоматический SDL проходит через tests/sv_test_display.py в Xvfb/dummy,
без рабочего экрана, звука или фокуса. Windows/MinGW/Wine deferred.

## Границы

6 capabilities /24 obligations остаются в C025. Canonical allocation,
prerequisites и acceptance statuses не менялись автоматически.
Planning snapshot coverage.json сохраняется как planning, не как PASS.
Недоступный штатный PKT_SPELL business roundtrip и legacy irregularities
зафиксированы отдельно, без расширения текущего scope.
