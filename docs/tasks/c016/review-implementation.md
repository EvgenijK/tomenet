# C016 — review реализации

2026-11-30. Source review текущего shared worktree, без отдельной ветки/коммита.
Это проверка реализации, не пользовательская приёмка и не изменение canonical
allocation/statuses 9/28. Проверены C016-001/002/003/004/005/006/007/008/010,
`CONTEXT.md`, ADR0001–0006, решения Q1/Q2 и baseline callers.

## Результат

Незакрытых блокирующих findings в проверенном C016 scope не осталось. Выявленные
ниже дефекты исправлены до финальной проверки:

- Notes должны читать исходные wire bytes до name highlighting, clone/history —
  formatted occurrence. `SvMessageSink.deliver_source` заменяет обычный callback,
  не вызывает его второй раз. `app.c` захватывает original перед policy и
  вызывает sink после успешного apply; local prints не меняют note chain.
  Existing `tests/sv/messages.c:continuous_history_delivery` проверяет account
  Note/name Note II, raw header, notes body, clone bytes и highlighted history.
- Native Ctrl+Q внутри истории направляется её semantic owner; вне истории
  сохраняется existing quit policy. В query он не завершает родительскую history.
  Prefix cancellation, native paired/latch reset и timestamp boundary выполняются
  при смене history/query owner; resume после request/pause отсекает старый ввод.
  `SvRecall.query/open` — явное состояние production interaction; enum игрового
  router не используется как подмена history/query semantics.
- Repetition suffix normal recall, baseline `#` default0/числовой prefix/negative
  clamp, initial colour при horizontal offset, Find/Mark mode/cancel semantics
  восстановлены. Invalid regex создаёт одну local error occurrence из event
  handler; redraw не создаёт её снова. Дополнительный arrival подчиняется обычной
  tail-follow policy, отдельное правило pinning для ошибки не вводится.
- Цветовые tokens используют SV-local `messages/colours.h` по
  `common.c:color_char_to_attr`: сохранены 16 основных и extended/animated роли.
  Horizontal carry и native projection используют одну таблицу; actual RGB
  предоставляет map-effects с message scope, без вызова legacy renderer.
- Successful idle reaction selectively acknowledges собственный status sequence
  через `sv_session_ack_status_effect`; чужие body/form occurrences не удаляются.

## Lifetime и доставка

Process history создаётся в `sv_endpoint_run`, передаётся preparation до ingress
и переживает уничтожение session/app при relog. Для retained external preparation
ownership передаётся вместе с surviving owner; обычное освобождение освобождает
store один раз. `SvSession` продолжает владеть отдельной mandatory delivery queue.
App-bound history consumer применяет occurrence и sink один раз, затем ack;
смена history binding при undrained queue отклоняется. UI читает bounded copies,
не является delivery consumer и не удерживает pointers в вытесняемый ring.

Четыре rings имеют отдельные pointer/byte bounds. Ring-specific routing,
important retention и MAIN marked254 export source не объединены. Tail следует
новым строкам, scrolled anchor сохраняет identity до eviction, затем oldest
retained с notice. Search/Mark/regex/default и child seams находятся в core
interaction; texture/device reset не уничтожает query или позицию чтения.
Startup/application message ack отделён от character generation и других
preference recipients; порядок option changes относительно `#:` учитывается.

## Проверки и границы evidence

- `tests/sv/c016-messages.c`: production history/recall core, strict C11,
  ASan/UBSan/LeakSanitizer PASS. Проверены pointer/byte eviction, routing и
  repetitions, scrolled/tail/evicted anchors, navigation/goto/horizontal colour,
  case/raw/repeated/empty/no-match/invalid/zero-length regex, Mark/Find cancel,
  stale epoch. LeakSanitizer запускался вне sandbox: внутри ptrace он не работает.
- Existing `tests/sv/messages.c`: app/protocol/file integration; результат
  ASan/UBSan PASS сообщён автором ingress и зафиксирован в evidence этапа.
- Просмотрен лог actual local-server native r2:
  `.scratch/sv-c016-implementation/real-server/r2/client-stderr.log`,
  `C016 ACTUAL MESSAGE ROUNDTRIP stage=16 result=0`: panel filters, обе истории,
  query, resize и возврат gameplay/overview parent. Он предшествует последним
  узким colour/idle corrections; финальный rebuild/runtime фиксирует основной
  агент в evidence, этот review не выдаёт r2 за проверку более позднего binary.

C028 chat send, C029 export publication, C032 actual death/final-review UI,
C042 clipboard, C053 full macro runtime и C061 capture остаются поздними callers;
C016 предоставляет read/source/continuation seam и не заявляет их runtime PASS.
SOUND→lightning и idle/audio actual recipient остаются явными зависимостями C055,
без ложного mute/playback успеха. Это согласованное распределение этапов,
не обратный gate текущей приёмки C016. Linux обязателен; Windows deferred.

## Финальный scoped re-review — 2026-11-30

Дополнительно проверены production changes после первоначального отчёта:

- `protocol/map-update.c` распознаёт только подтверждённый legacy raster cleanup:
  graphics1, single nondirect nonrow dark-space, `y=rows+1`, `13<=x<66`, без self
  marker. Источник — `server/cave.c:5164–5184`, `prt_map` перед PR_EXTRA. Это
  применимо к22 и44 строкам; session сохраняет sequencing, не меняя native
  map/HUD. Nearby nonblank/attribute/direct/self/row и unconfirmed modes остаются
  обязательными auxiliary inputs. Existing `tests/sv/map-ingress.c` проверяет
  обе высоты и эти границы; правило не становится общим discard вне карты.
- Native history rows ограничены реальным clip area; NULL texture destruction
  не загрязняет SDL error state. Repetition counter placement учитывает правую
  границу, не меняя stored occurrences или normal/important bundling.
- Existing `tests/sv/messages.c:packet_lamp_trigger` использует текущую версию
  4.9.3.0.2.0: local print и disabled option не включают lamp, partial packet
  ничего не применяет, завершённый packet вызывает production effect, чтение
  сообщения не перезапускает его. Полный existing message runner с default
  LeakSanitizer завершился PASS (`message-core-final.log`).

Логи r5/r6/r7/r8 actual local-server roundtrip просмотрены: каждый содержит
`C016 ACTUAL MESSAGE ROUNDTRIP stage=16 result=0`. Они относятся к проверкам
small/OpenGL и wide/software, перечисленным в общем evidence этапа. Исторический
r3 failure normal22 не переписан как PASS: после source-correct cleanup
проверены более поздние сборки. Это адресные проверки исправления, не новая
обязательная matrix и не утверждение о Windows.

Финальная UI consolidation также проверена по исходникам: marked rows используют
baseline `TERM_SELECTOR`59, счётчик повторов — semantic white1 через тот же
bounded glyph/effective-palette путь. Return/KPEnter/Backspace направляются в
baseline recall navigation; физические keypad2/4/6/8 не применяются повторно из
парного TEXT_INPUT. Query editor продолжает владеть своим вводом и не передаёт
эти bindings gameplay. Scoped review перечисленных финальных изменений не
выявил новых actionable defects; незакрытых blockers в текущем C016 scope нет.
Новых process gates или требований к поздним owners этот review не добавляет.

## Финальный runtime и encoded query — 2026-11-30

После последней сверки query/goto draft переведён на literal encoded glyph path:
80-byte bounded field больше не передаёт Latin1 bytes в UTF-8 label renderer.
Основной агент проверил финальную сборку: r9 small/OpenGL и r10 wide/software,
по16 steps/exit0; один native frame содержит UTF-8 input é, декодированный в E9
через production text field и отрисованный без ошибки (font fallback допустим).
Core interleaved map/request/pause case и packet→lamp case проходят полный
ASan/UBSan/LeakSanitizer. [Итоговый evidence](../../sv-c016-evidence.md) содержит
точные binary/source/object hashes и remaining boundaries.
