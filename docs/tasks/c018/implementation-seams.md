# C018 — текущий SV и точки подключения

Снимок подготовки 2026-12-01, до реализации: на тот момент production-код и
тесты не изменялись, runtime evidence не был получен. Последующая реализация
и scoped Linux результаты — в [итоговом отчёте](../../sv-c018-evidence.md).
Этот файл дополняет [baseline contract](source-contract.md) и
[индекс этапа](README.md), а не определяет новую игровую семантику.

Graphify query выполнен перед поиском: существующий граф показал session,
router и server-request owners, но не полный C018 контракт. Выводы ниже
уточнены по исходникам текущего дерева.

## Что существует

| Область | Production-состояние | Что требуется в C018 |
|---|---|---|
| `TARGET_INFO` ingress | `protocol/temporary-passive.c:73`: version-aware поле80/256 с NUL, но два coordinate bytes пропускаются; результат `SV_TEMP_TEXT` | Отдельный decoded update с исходными x/y и полным source text; atomic commit после complete packet |
| Target description | `session/session.c:431–454`: непустой temporary text безусловно становится local message | Собственное session-derived target presentation state; description и cursor обновляются независимо от active child; сохранение baseline `target_history` / `targetinfo_msg` |
| Session state | `session/session.h:56–78` не содержит target change/state | Узкая typed область с revision/availability и clear при teardown; UI не читает packet или legacy globals |
| Output | `protocol/protocol.c:249–263`: есть atomic two-byte MAP/LOCATE serializers; target/friendly/look sender отсутствуют | Typed serializers существующих baseline packet forms с all-or-nothing output capacity; никаких новых ACK или protocol extensions |
| Game commands | `app.c:899–909`: `*`, `(`, `l` уже относятся к local ownership; `gameplay_key:954` исполняет только MAP/LOCATE/redraw и передаёт остальные local commands будущему executor | Направить target/friendly/look в собственные semantic actions без raw key fallback |
| Input contexts | `input/input.h:5–6`: GAME, KEY_REQUEST, QUANTITY, OVERVIEW, LOCATE | Target/Look context и primitive-specific input handling; selection result отдельно от enclosing caller action |
| Native live reachability | `app.c:938–951` распознаёт M/L entry; `login/native-run.c:489–494` пропускает active map/request/temporary contexts и эти entry events | Включить entry и active Target/Look в production event gate, text/key ownership и boundary fences |
| Map indicators | `session/map.h:25`, `ui/map-renderer.c:165/250`: есть semantic target indicator и contrast cyan target rendering | Подключить server-derived target coordinates, сохранить distinct Look/candidate/manual visual roles; renderer ничего не выбирает |
| Pointer/cell geometry | `ui/map-renderer.h:6–16`, `ui/native-map.c:189–196`: общий transform map draw/hit и hover | Тот же transform для applicable target UI; hover и actual selection не смешивать |
| Cursor assets | `ui/cursor.h:5–10`: существует `SV_CURSOR_TARGET`, но native map не имеет target owner | Выбирать shape по реальному активному interaction; смена shape сама не создаёт action |

Пути в таблице относятся к `src/client/sv/`. Номера строк описывают состояние
при подготовке и могут сдвинуться при реализации.

`TARGET_INFO` сейчас покрыт временной decoder проверкой
`tests/sv/temporary-passive.inc:37/54/82`; это evidence прежнего framing,
не готового targeting. При переносе production owner этот target case надо
перенести/уточнить, а остальные passive packets оставить своим owners.

## Границы владельцев

1. **Session presentation model:** хранит exact decoded source bytes/x/y,
   availability/revision, предоставляет read-only target view. Для main-map
   indicator переводит legacy map coordinates явно: существующая карта
   принимает x13..78/y1..22 либо44 (`session/session.c:85`), native cells
   x0..65/y0..21 либо43. Координаты вне main-map не обрезаются до ближайшей
   клетки и не превращаются в выбранную сущность; исходный update сохраняется.
2. **Game interaction:** hostile/manual и Look/manual состояния, их input
   interpretation, завершение/отмена и один подготовленный output. Friendly
   остаётся baseline one-shot. Не выводить authoritative entity identity из
   glyph, hover, client candidate list или произвольного текста сообщения.
3. **Protocol:** версии и exact bytes принадлежат serializer/decoder,
   отсутствующий ответ сервера не становится error/timeout автоматически.
   Baseline hostile autotarget branch может завершить server selection без
   нового `TARGET_INFO`; новый ACK или server fix не требуется.
4. **App/router:** связывает action, output retry, request/pause suspension,
   возвращение текущего parent и session generation. Связи явные по ADR0003,
   state updates последовательны по ADR0002; SDL не получает packet API.
5. **UI:** рисует текущие semantic modes/description/cursor и передаёт actions.
   Resize/draw/font change не отправляют navigation или confirm повторно.
   C019 direction, C020 movement, C026 combat, C047 option editor и C053 macro
   runtime сохраняют собственный scope; C018 предоставляет continuation seam.

## Request, pause и stale input

Текущий `app.c:157–183` уже вычисляет map context, не заменяя его при pending
request; `pump_map` останавливает отправку navigation на время child/pause.
После C017 `refresh_request` и completion восстанавливают действующий context;
`REQUEST_ABORT` в `session/session.c:417–423` относится только к generic
KEY/AMT/NUM/STR/CFR. Target/Look нельзя включать в этот generic abort scope.

C018005 должен включить новый owner в эти существующие точки, сохранив:

- network/model target и map updates во время request/pause;
- mode/parent selection при suspension, а не новый init packet при возврате;
- caller result success/cancel отдельно от generic request reply;
- prepared output под pressure без повторного confirm и повторного local
  completion; новая generation не принимает старую команду;
- stale native events по generation, interaction identity/epoch и context,
  включая SDL KEY_DOWN/TEXT_INPUT companions и repeats;
- реальное скрытие перекрывающего primary и возврат его актуального состояния,
  без создания тестового-only parent.

В `login/native-run.c:280–340` retained native event сейчас защищён generation,
request/pause identity, map epoch и temporary owner. `live_request_boundary:287`
очищает modifier latch/paired text и обновляет `since_ns`. Новый Target/Look
должен участвовать в аналогичной boundary логике; проверять только общий
`view.revision` нельзя, иначе обычный map update будет отменять валидный ввод.

При request child поверх Target/Look keyboard/pointer принадлежит child;
подлежащая карта продолжает обновляться. Ctrl+Q и прочие global shortcuts
сверяются с baseline соответствующего context, а не обходят owner из-за того,
что новый enum не включён в существующий gate.

## UX reference и его применимость

Существующий внешний prototype:
`/home/svechnik/Projects/github_site/tomenet_interface/`.

- `index.html:219–228`, `css/look.css`, `js/features/look.js`: самостоятельный
  Look map mode с head/help, description, automatic/manual cursor; отдельная
  Look card и context menu показаны в этом же prototype.
- `index.html:239–245`, `css/windows.css:325–374`: target-cell outline и hint
  при возврате из Throw к карте; target-cell appearance уже используется
  C007 renderer (`ui/map-renderer.c:171`).
- `docs/capabilities/item-policy.md:114–120`: map targeting временно скрывает
  перекрывающий primary, HUD/live feed остаются; child, finish/cancel/retry
  и возврат selection следуют baseline.

Нормативны подтверждённые appearance/layout, не completeness или поведение
demo. В `look.js:30–66/104–140/218–260` local interesting points, tile names,
camera, simulated120ms request, cache и blind/hallucinating switches являются
демонстрацией. Их нельзя использовать вместо server availability/description
или вводить как новые C018 wire/interaction требования. Текст подсказок в SV
должен описывать фактические baseline keys (включая command differences),
а не безусловно копировать demo Enter/click behavior.

Baseline directional protocol не доказывает прямой authoritative inspection
любой клетки по click. Дополнительные mouse bindings для уже реализованных
actions допустимы; произвольный click-to-select, local entity inference,
optimistic cursor acceptance и новый coordinate packet этим планом не
согласованы. Их отсутствие не маскируется fake result. Если требуется полный
direct-cell UX prototype, нужен отдельный вопрос о доступном совместимом
протоколе и принятой input semantics.

Для C018006 есть reference основных visual roles. Friendly one-shot не требует
нового выбора/layout. Если при реализации для нового состояния не найдётся
подтверждённого counterpart, фиксируется конкретный UX gap; новую сцену нельзя
объявить approved только по этой подготовке. Существующие accepted C013/C017
не переоткрываются; найденный текущий integration defect исправляется в C018.

## Порядок реализации и проверки

001 сначала вводит target-info state и typed ingress/output seam. Затем
002 hostile/manual/cancel, 003 friendly, 004 Look/manual/close могут
развиваться после фиксации общей action/state границы. 005 связывает их с
production router/parent/lifecycle. 006 даёт native reachability и применимый
UX. 007 сводит проверенные results и реальные remaining boundaries.

Только необходимый минимум core cases через существующие production entry
points `SvApp`/protocol/session: fragmented/chained modern+old target ingress,
retained x/y/source text и empty text branch; exact target/friendly/look
commands по baseline; cancel без invented packet; один связанный pressure,
request/pause/update/resume/stale-generation flow. Использовать существующие
`tests/sv/map-ingress.c`, `temporary-passive.inc` и подходящий core consumer;
не создавать отдельную duplicate behavior модель или suite на каждый outcome.

Полный macro runtime/callers C019/C026/C053 не заменять fake parent acceptance.
Actual native input/visual и server proof должны честно оставаться pending,
пока не выполнены в согласованном scope; адресный core PASS не является
доказательством native reachability. Новую broad suite/runtime matrix заранее
согласовать по AGENTS. Текущая обязательная платформа Linux; Windows/MinGW/Wine
deferred. Автоматический SDL запуск только невидимо через штатные entry points
либо `tests/sv_test_display.py` после чтения `tests/README.sv.md`.

Продуктовые решения для baseline8 outcomes из текущего анализа не требуются;
уточнение необходимо только при расширении до неподтверждённого direct-cell
mouse flow либо отсутствии конкретного approved UX counterpart. Generation,
bounded output retry, native event fences и интерфейсы modules — техническая
работа в рамках существующих ADR, не отдельные permission gates.
