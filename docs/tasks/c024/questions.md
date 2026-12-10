# C024 — Вопросы и решения

Дата: 2026-12-09. План подготовлен после анализа трёх агентов.
Большинство gameplay/protocol правил уже определены baseline; school callback
cancel и mimic form Esc не требуют повторного утверждения и не унифицируются.

## Q1 — Отсутствующие данные UX prototype и mimic form

Статус: решён пользователем2026-12-09.

Решение: **сохранять поля с «—»; для mimic оставить ввод имени/номера формы
как в legacy**. Это касается только отсутствующих данных: реальные вычисленные
shipped Lua показатели следует показывать, если у bridge есть нужные inputs.
Prototype local damage/fail/effects/learned lists и demo status не являются
данными текущего персонажа. Не выводить из них новые client-side запреты.
Решение относится к013 и соответствующим flow tasks.

## Q2 — Расширенные имена элементов дыхания

Статус: решён пользователем2026-12-09.

Решение: **также шесть дополнительных, с явными кодами**. Для TRAIT_MULTI
поиск @ сохраняет extended names: confusion7, inertia8, sound9, shards10,
chaos11, disenchantment12. Инициализировать mapping явно, не читать старые
corresp[7…12]. Сохранить исходный substring priority. Letter choices по
lineage остаются прежними:7 пунктов для MULTI,13 для POWER; новое решение
не добавляет буквы для дополнительных типов у MULTI. Проверку возможности
фактического применения выполняет сервер; клиент не объявляет успех заранее.

Причина уточнения: legacy MULTI инициализирует только corresp[0…6], но @
распознаёт ещё6 имён и читает неинициализированные entries. Manifest отдельно
упоминает extended-name behavior; решение задаёт безопасный детерминированный
wire contract вместо UB. Предложенное ограничение имён буквенным списком
пользователь не выбрал.
Источник: `src/client/c-spell.c:get_breath`, [анализ](source-contract.md#breath).
Legacy отдельно:
[SV-IMP-046](../../sv-improvements.md#sv-imp-046--определить-расширенный-поиск-элемента-дыхания-в-legacy).

## Q3 — Неизвестный тип набора ловушки

Статус: решён пользователем2026-12-09.

Сначала пользователь сохранил продолжение выбора, затем подтвердил конкретное
правило: **сообщение об ошибке → выбор без фильтра типа из inventory/equipment/
разрешённой сумки → обычная отправка выбранных слотов; проверку выполняет сервер**.
Early abort вместо продолжения не согласован.

Дополнительная сверка c-inven.c:2021–2025 показала, что штатный kit selector
очищает tval/max-weight/hook до возврата. Поэтому unknown subtype у обычного
legacy entry фактически продолжает с пустым фильтром. SV задаёт эту политику
явно и не заимствует глобальное состояние прошлого взаимодействия.
Поддержанные6 subtype mappings сохраняются. Legacy отдельно:
[SV-IMP-047](../../sv-improvements.md#sv-imp-047--уточнить-продолжение-legacy-trap-flow-при-неизвестном-kit).

## Технические решения

- SV-local Lua gameplay bridge — отдельная необходимая003. Startup Lua
  records не заменяют is_ok_spell/level/fail/callbacks. Подключать весь legacy
  generated UI/player runtime ради них не требуется.
- В school cast uppercase описывает, в legacy/ghost uppercase — index+64,
  в school browse uppercase отправляет описание в чат. Это разные bindings.
- School extra false сохраняет send с aux0, item callback cancel — с item−1;
  отмена book/spell/required direction прерывает действие.
- Mimic form E40 игнорирует boolean editor, immunity name Esc завершает flow,
  breath name Esc возвращает selector. Семантика каждого caller сохраняется.
- UI prototype modulo/wrap уступает прямому правилу пользователя:
  press/hold/release и stop на обеих границах всех списков.
- Canonical IDs, ownership и прежняя приёмка сохраняются. Scoped PRF callers
  C024 не исключаются только потому, что полный playback принадлежит C053.

## Comments

2026-12-09 — Q1 согласован во время подготовки плана. По Q2 пользователь
попросил пояснить «расширенные элементы»: это confusion/inertia/sound/shards/
chaos/disenchantment сверх lightning/frost/fire/acid/poison у multi-hued.
После пояснения согласованы explicit codes7…12 для дополнительных имён.
По Q3 пользователь сохранил
продолжение выбора с отдельным уточнением фильтра. Реализация не начата.

2026-12-09 — При реализации Q3 дополнительно уточнён по штатному cleanup
селекторa и полностью согласован пользователем. Открытых продуктовых вопросов
по Q1–Q3 нет.

2026-12-09 — По ручной проверке Q1 уточнён: в fighting techniques удалить
незаполняемые Cost/Failure/Info; в Mimic убрать current-form summary/glyph и
сделать список компактным. Эти прямые указания имеют приоритет над прежним
общим решением сохранять недоступные поля с «—». См. [SV-C024-015](SV-C024-015-manual-feedback.md).
