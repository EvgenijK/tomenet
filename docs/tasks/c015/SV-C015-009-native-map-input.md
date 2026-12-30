# SV-C015-009 — полнота native map input

Статус: **accepted — Linux core/native в проверенных границах**, 2026-11-23.
Labels: bug

Уточняет actual native input consumer existing outcomes
`capability.map.view-overview`, `capability.map.locate` и
`capability.map.pan-overview`/`capability.map.select-sector`. Новых canonical
capability IDs/obligations не создаёт; allocation 7/21 сохраняется.
Реализация внесена после review технического решения; адресные runtime/visual
проверки прошли. Прежние scoped PASS
не проверяли описанные ниже native gestures и не подтверждают их полноту.

Техническое решение: [native input](technical-solution-009.md), одобрено root; изменения внесены и проверены; evidence ниже.

Зависимости: production C005 keymap core, C015 interaction002–004 и native005.
Исправления преимущественно SV-local; C005 не переоткрывается автоматически.

## Подтверждённые расхождения

### Command prefixes теряются до существующего production keymap owner

SDL3 `request_command`, `src/client/c-util.c:3612–3650`, принимает `\` как
keymap bypass и `^` как control prefix. После prefix использует либо прямую
команду (`:3637`), либо keymap (`:3659`). В roguelike поэтому `\L` открывает
locate напрямую, а `^W` преобразуется в Ctrl-W и затем в locate.

Production core SV уже реализует эти continuations:
`src/client/sv/input/keymap.c:74–90`. Но actual live dispatcher вызывает
`map_entry_event` (`src/client/sv/login/native-run.c:321–330`), который допускает
только жест, уже разрешённый в M/L через `sv_app_map_entry_key`
(`src/client/sv/app.c:668–674`). Preflight разрешает key на **копии** keymap;
`\` и `^` дают WAITING, поэтому native gate `native-run.c:418–422` вообще
не передаёт prefix в `sv_app_physical`/`gameplay_key` и не сохраняет его.
Это отсутствующий actual consumer core C005, а не отсутствие prefix алгоритма.

### Повтор удерживаемой physical direction подавляется

SDL3 `CheckEvent`, `src/client/main-sdl3.c:1397–1403`, отправляет KEY_DOWN
в `react_keypress` (`:1173–1317`) без отбрасывания `event.key.repeat`.
Physical arrows/keypad преобразуются в существующие trigger bytes/макросы.
Повторные direction inputs выполняют новые pan/selector/locate шаги.

SV native adapter безусловно возвращает из повторного KEY_DOWN
(`src/client/sv/input/native-input.c:79`) до physical encoding и map interaction.
Для printable directions существует отдельный TEXT_INPUT путь (`:58–77`),
но у physical arrows/keypad повторный KEY_DOWN теряется. Однократный fallback
этих направлений уже существует в `src/client/sv/app.c:723–736`; проблема
расположена до этого production пути.

### Invalid locate key не очищает уже накопленный input tail

SDL3 `cmd_locate`, `src/client/c-cmd.c:817–821`, при отсутствии direction
вызывает `bell()`, оставаясь в том же locate loop. `bell()` независимо от
настроек звука вызывает `flush()` (`src/client/c-util.c:1938–1956`);
следующий `inkey` очищает накопленные keypresses и sequence/macro state
(`src/client/c-util.c:1397–1415`). Поэтому invalid key не позволяет уже
стоящему за ним keyboard tail выполнить непреднамеренную LOCATE direction.

SV `src/client/sv/input/map-interaction.c:168–171` просто возвращает WAITING
для key без direction. App/native loop (`src/client/sv/app.c:758–770`,
`src/client/sv/login/native-run.c:400–423`) продолжает обработку следующих
накопленных SDL events: invalid key + already queued direction отправит
LOCATE direction вместо baseline discard. Возврат WAITING не является flush.

Отсутствующий audible bell принадлежит C055; полноценное прекращение macro tail
с его abort semantics — C053. Их отсрочка не отменяет собственный C015 keyboard
queue-tail boundary и сохранение действующего locate owner.

## Работа и критерии готовности

1. Доставлять command prefix actual native dispatcher в **существующий**
   production C005 keymap owner, который владеет continuation. Следующий key
   разрешать один раз с сохранённым prefix, normal/roguelike и применимыми
   preference mappings. Копия preflight не заменяет принятие prefix.
2. Доказать actual native `\L` и `^W` в roguelike → LOCATE5 и соответствующее
   закрытие → LOCATE0; ordinary M/L/Ctrl-W продолжают работать. Unsupported
   итог prefix не должен включать gameplay raw fallback или новые поздние
   commands. Cancel/session reset/смена актуального input owner очищают stale
   prefix по existing policy; old gesture не исполняется в новом context.
3. Сохранить SDL3 повтор **direction actions** в overview/selector/locate после
   applicable physical binding resolution. Повтор стрелки/keypad даёт
   последовательные semantic шаги с прежними masks/bounds/formulas; command
   queue/backpressure остаются bounded и once-only на принятую occurrence.
   Явный busy/retry не превращается в двойной send или потерю принятого действия.
4. Не разрешать blanket repeats всех команд. Escape, entry, Local/World,
   selector toggle, Tab/activation и session/lifecycle control сохраняют
   свою существующую once-only/freshness policy. Printable KEY_DOWN и парный
   TEXT_INPUT не должны выполнять одно действие дважды; существующие normal/
   hybrid/command macro ограничения не обходятся физическим fallback.
5. Invalid locate input очищает уже накопленный keyboard/sequence tail по
   baseline, оставляя locate активным: не отправляет LOCATE0, WALK/raw или
   следующую queued LOCATE direction. Новый key после этой границы работает
   штатно. Не путать с overview: его unknown key просто retry без данного
   `bell` branch. Input из другой session/request/paused owner не очищается
   чужим stale событием. Audible signal здесь не требуется; полный macro tail
   consumer остаётся [C053](../c053/SV-C053-001-preference-runtime.md), audio —
   [C055](../c055/README.md).
6. Не менять согласованные Local/World, северные diagonal masks, активную
   SDL3 selector formula и выключенный `WILDMAP_ALLOW_SELECTOR_SCROLLING`.
   Изменение общей keymap или legacy ради переноса не является целью задачи.

## Минимальная проверка production пути и видимый результат

Уточнить существующий focused production native/input сценарий, без новой
standalone suite: SDL prefixes → actual live gate → C005 owner → C015 owner →
точные LOCATE bytes; held physical direction с несколькими repeat occurrences →
последовательные map actions; однократные escape/entry и отсутствие дубля
printable KEY_DOWN+TEXT_INPUT. Достаточные BP/stale cases переиспользовать из
существующего owner check; тест только `sv_keymap_key` не доказывает native fix.
В том же targeted input сценарии: invalid locate key + already queued direction
не даёт LOCATE send, не закрывает interaction; свежая subsequent direction
отправляется штатно. Для macro-origin tail отдельно честно обозначить pending
C053; audible feedback не назначается этой задаче или невидимому тесту.

Адресно увидеть итог на existing native005 consumer: открытие locate prefix,
несколько direction шагов и возврат parent/focus. Evidence связывает реальные
SDL occurrences, actual state/commands и final build, не опирается на прежний
PASS других gestures. [Обязательная visual сверка](visual-acceptance.md)
сохраняется; повторяется только затронутый state/transition.

Linux обязателен; Windows/MinGW/Wine deferred. Автоматические SDL запуски только
невидимо по [tests/README.sv.md](../../../tests/README.sv.md), без desktop fallback,
звука или обращения к пользовательскому профилю. Расширение checks вне указанной
минимальной production проверки согласуется заранее по AGENTS.

Источник анализа:
[interaction audit](../../../.scratch/sv-c015-parity-2026-11-21/interaction-audit.md).

## Реализация — 2026-11-21

Ограниченный native GAME consumer использует существующий keymap prefix owner;
unsupported continuation не отправляет raw/поздние local commands. Прежний direct
Ctrl-R сохранён адресно. Повтор допускается только для semantic directions после
binding resolution; encoder не меняется, disabled command binding не оживает
через arrow fallback. Парные printable/keypad occurrences не удваивают actions.
Unknown locate key публикует discard sequence и native keyboard boundary без
аудио; overview unknown input не flush-ит. Focus/pause/request/map/session reset
не переносят незавершённый GAME prefix в другой owner.

Существующие focused core/native fixtures дополнены адресно; native additions
включаются `SV_C015_INPUT_PARITY=1`. На момент записи сборка/прогоны/изображения
не выполнены; задача ожидает coordinated root validation и visual review.

## Финальная проверка оркестратора — 2026-11-21

Адресные Linux build/core/native проверки и обязательная сверка с макетом
прошли; независимые findings закрыты. [Результаты, кадры, команды и границы](../../sv-c015-followup-evidence.md).
Это готовность реализации данной задачи к пользовательскому просмотру,
не canonical registration или принятие всего этапа7/21.

## Comments

### Ручные замечания 2026-11-22: стрелки, удержание и системная панель символов

Пользователь обнаружил неработающие стрелки selector/pan, одиночный шаг при
удержании и системные варианты символов при NumPad. Это уточнение текущей009,
не новая работа принятого C005/C014. Прежние прямые SDL fixtures не доказывали
отсутствие перехвата событий IME в пользовательской desktop session.

Production оконный regression сначала упал на активном SDL text input в World;
core regression отдельно упал на NumLock keypad, представленном printable digit.
Live owner теперь отключает text input для overview/locate, сохраняя прежний
путь вложенных requests/PAUSE и возвращая его после закрытия карты. Map adapter
принимает printable KEY_DOWN, включая NumLock и repeat; Shift/Caps учитываются
по действующей раскладке. Matching companion TEXT_INPUT не удваивает действие.

На Linux прошли существующие core и actual application-host checks: четыре
стрелки/повторы selector, arrow pan, NumLock keypad без TEXT_INPUT, selector60→65
от пяти принятых occurrences, Shift+M close, восстановление text mode и прежние
prefix/request/pause/flush cases. Финальные native кадры лично просмотрены,
сопоставлены с сохранённым browser reference; layout/rendering не менялись.
[Команды, RED/GREEN, кадры и ограничения](../../../.scratch/sv-c015-native-input-2026-11-22/report.md).
Xvfb не воспроизводит пользовательский IME: исчезновение именно его popup и
реальное удержание в desktop session остаются ручной проверкой. Новый scope
не получает полной canonical/пользовательской приёмки от этих checks.

### Пользовательская проверка 2026-11-23

Пользователь подтвердил: стрелки и удержание работают, системная панель
символов больше не появляется. Keyboard follow-up принят. Отдельное замечание
о координатах сектора (Бри32,32 отображается как40,32) требует самостоятельного
исправления текущего C015; эта запись не означает принятие всего этапа.

2026-11-23 — [принято пользователем в составе C015](../../sv-stage-c015-acceptance.md).
Исторические pending формулировки выше относятся к моменту соответствующих проверок;
точные поздние consumers и ограничения сохраняются согласно решению о приёмке.
