# C026 — Боевые и сопутствующие действия

Статус: принят пользователем на Linux 2026-12-25. [Решение о приёмке](../../sv-stage-c026-acceptance.md).
Labels: enhancement

Игрок стреляет, бросает предметы, крадёт у соседней цели, заклинивает дверь
шипом, пьёт из фонтана, использует команду телекинеза и переключает скрытность.
Сохраняются behavior baseline, выбор предмета/направления/цели, отмена и
серверная авторитетность результата.

[Каталог этапов](../../capabilities/stages.json#L31) закрепляет ровно
**11 возможностей / 45 обязательств**. Это семь действий и четыре отдельные
отмены; у Fire дополнительно есть регрессия `no_defense_sfx`.
[Контракт](source-contract.md) · [Вопросы](questions.md) ·
[Planning snapshot](coverage.json).

## Что входит

| Возможности `capability.combat.*` | Результат | Задача |
|---|---|---|
| `fire`, `cancel-fire` | Направление или цель → стрельба. Без выбора боеприпаса. | [001](SV-C026-001-fire.md) |
| `throw`, `cancel-throw` | Предмет из инвентаря/экипировки, затем направление или цель. | [002](SV-C026-002-throw.md) |
| `steal`, `cancel-steal` | Направление → попытка кражи; допустимость определяет сервер. | [003](SV-C026-003-steal-spike.md) |
| `spike`, `cancel-spike` | Направление → заклинивание двери; отдельного выбора шипа нет. | [003](SV-C026-003-steal-spike.md) |
| `sip` | Питьё из фонтана на текущей клетке, без селектора предмета. | [004](SV-C026-004-immediate.md) |
| `telekinesis` | Исходная однобайтовая команда; текущий сервер переключает mind. | [004](SV-C026-004-immediate.md) |
| `cloak` | Запрос переключения скрытности, результат приходит от сервера. | [004](SV-C026-004-immediate.md) |

Название combat историческое: Sip и Telekinesis входят именно в C026.
Обычная атака движением остаётся C020, стойки/техники и заклинания — C024,
активация и общий Use — C025, магазин — C027, полный macro runtime — C053.

## Задачи реализации

| Задача | Зависимости и граница |
|---|---|
| [001 — Fire](SV-C026-001-fire.md) | C018/C019 target/direction, точный FIRE и регрессия `no_defense_sfx` |
| [002 — Throw](SV-C026-002-throw.md) | C021 selector, C018/C019; собственный формат dir→signed item |
| [003 — Steal и Spike](SV-C026-003-steal-spike.md) | C019, существующий Use(TV_SPIKE)/C025 sender; без повторной реализации |
| [004 — Sip, Telekinesis, Cloak](SV-C026-004-immediate.md) | Три прямых intent, без новых локальных prompts |
| [005 — Native input и lifecycle](SV-C026-005-integration.md) | Поддержка 001–004: реальные входы, родители, scoped macros и UI-kit |
| [006 — Linux evidence](SV-C026-006-evidence.md) | Минимальные production core проверки и честный результат по 45 IDs |

005 подключается вместе с первыми flows; 006 собирает результат всех задач.
001–004 можно выполнять отдельными срезами после согласования общего sender
и ownership. Это шесть задач, не требование шести модулей или новой suite.

## Результат реализации

[Общий отчёт](../../sv-c026-evidence.md) ·
[Реестр 11/45](implementation-evidence.json) · [Native UI](visual-review.md) ·
[Независимые Standards/Spec reviews](review.md).

Задачи 001–006 реализованы. Linux build, existing production map-ingress и
spells checks прошли. На настоящем локальном сервере прошли r4
normal/software/wide и r5 roguelike/OpenGL/small — по 80 native шагов с двумя
реальными клиентами. `no_defense_sfx` проверен на настоящем shield block:
false — 4 consumer/4 sound frames; true — 4 consumer/0 этих frames.
Source/object/resource drift отсутствует, временные процессы остановлены.

Повторное [ревью 2026-12-14](review.md) выявило и исправило два P2:
PRF-хвост отменённого сменой локации combat intent и открытие Skills через
HUD поверх retained Fire. После правок Linux build и existing core прошли,
включая два адресных regression case. Старые серверные r4/r5 сохраняют hashes
сборки от 2026-12-11; новые результаты приведены в [evidence](../../sv-c026-evidence.md).

У Steal реально проверены attempt/cancel/server rejection на пустой клетке;
успешный transfer не наблюдался. Полный macro C053, audio playback C055 и
Windows не получают PASS от C026.

## Исходное состояние SV

До реализации были target/direction, модель предметов, selector, typed item actions и общий
Use. SPIKE уже отправляется из Use(TV_SPIKE), однако прямой gameplay вход
требовал подключения как caller C026. Для остальных действий не было полного
production-пути action→input→sender. Распознавание команды keymap само по себе
её не реализовывало. Подробности исходного среза — в [контракте](source-contract.md#sv).

Fire/Throw сохраняют `5/10/11`; `+` может сначала отправить intent с `11`,
после которого сервер отдельно запросит направление. Отмена этого дочернего
запроса не отменяет уже отправленный intent. Для Throw порядок wire-полей
отличается от общего item sender. Bag ID нельзя превращать в другой slot:
текущий сервер может отвергнуть бросок из сумки.

## Вопросы и проверки

Блокирующих продуктовых вопросов по baseline scope не обнаружено.
[Уточнения](questions.md) закрепляют Telekinesis, Spike, отмену и границу
`no_defense_sfx`; нового поведения или серверного расширения они не вводят.

Изменения по возможности только в SV. Новые интерфейсы используют UI-kit
и JSON; данные и ввод остаются в C. Выбираемые списки: стрелки и Num4/8/6/2,
press/hold/release, обе границы без wrap. Для ability surfaces действуют
текущие правила `abilityHelp`, поиска и основного действия.

Linux обязателен, Windows/MinGW/Wine deferred. Только необходимый минимум
core через production-путь; расширение проверок согласовывается отдельно.
Автоматические SDL проверки невидимо по `tests/README.sv.md`.

При первоначальной подготовке этапа выполнялся только анализ. Текущие
результаты реализации приведены выше. Canonical allocation, prerequisites
и статусы сохранены; `coverage.json` остаётся исходным planning snapshot.

## Материалы анализа

- [Legacy](../../../.scratch/sv-c026-analysis/legacy-combat.md).
- [Текущий SV](../../../.scratch/sv-c026-analysis/sv-gap.md).
- [Canonical scope](../../../.scratch/sv-c026-analysis/scope.md).
