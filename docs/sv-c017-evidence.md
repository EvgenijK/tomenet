# C017 — реализация и scoped Linux evidence

2026-12-01. Задачи [001–006](tasks/c017/README.md) реализованы; необходимый
production core и actual local-server/native сценарий прошли. Найденный при
review parent feed/overview overlap исправлен в C017 и перепроверен на final
software/OpenGL builds. [Пользователь принял этап](sv-stage-c017-acceptance.md)
2026-12-01 после просмотра клиента; canonical registration остаётся отдельно. Canonical
scope сохранён: **9 outcomes / 27 obligations**; KEY не добавлен к denominator.
[Planning snapshot](tasks/c017/coverage.json) остаётся неизменной записью
canonical rows, а не новым runtime ledger.

## Результат и источники evidence

| Проверка | Результат | Артефакты |
|---|---|---|
| Default production Linux build и existing map-ingress core | PASS | [core metadata](../.scratch/sv-c017/core/verification.json), [build](../.scratch/sv-c017/core/c017-build-final.log) |
| Тот же core, ASan/UBSan/LeakSanitizer | PASS | [metadata](../.scratch/sv-c017/core/verification.json), [build](../.scratch/sv-c017/core/c017-build-asan.log) |
| Адресный native input/layout probe через настоящий app/decoder | PASS | [native metadata](../.scratch/sv-c017/native/verification.json), [observer](../.scratch/sv-c017/native/probe.c) |
| Actual local-server, software, 16 request cases | PASS / exit0 | [r4 verification](../.scratch/sv-c017/actual-server/r4/verification.json), [command/environment](../.scratch/sv-c017/actual-server/r4/command.json) |
| Тот же actual сценарий, OpenGL, 16 request cases | PASS / exit0 | [r5 verification](../.scratch/sv-c017/actual-server/r5/verification.json), [command/environment](../.scratch/sv-c017/actual-server/r5/command.json) |
| Адресный final overview/feed/history probe | PASS | [overview metadata](../.scratch/sv-c017/native/overview-verification.json) |
| Итоговая сверка sources, binaries и linked production objects | PASS | [integrity](../.scratch/sv-c017/evidence-integrity.json) |

Core команды сохранены в metadata; existing target печатает историческое имя
`C013 production map ingress`, но вызывает новые C017 cases в
`tests/sv/temporary-interactive.inc` и `c017_abort_and_retry()` в
`tests/sv/map-ingress.c`. Отдельной новой постоянной suite не создано.
ASan/UBSan/LeakSanitizer повторён вне sandbox после ограничения ptrace LSan;
тот же headless режим прошёл, без перехода на рабочий дисплей.

Native probe проверяет production ingress, pointer caret/cancel/Yes/No,
request identity, сохранение draft/cursor/selection при resize, числовой ввод,
legacy control-key aliases и Ctrl+L clipboard adapter. Предел STR — выбранные
пользователем **79 байт игровой кодировки**, с явным feedback заполненного поля;
clipboard backquote остаётся текстом, обычный backquote сохраняет input semantics.
Проверка 800×600 в этом probe — адресная проверка fitting; она не меняет
поддерживаемый минимум клиента 1024×768.

## Actual local-server путь и изоляция

Переиспользован existing C016 actual-server harness; адаптация целиком находится
в [scratch каталоге](../.scratch/sv-c017/actual-server/). Production client
поведение связано из **126 актуальных default Linux objects**; observer задаёт
fixture credentials и native SDL gestures, наблюдает coherent app view,
transport bytes и реальные отрисованные кадры. Пройдены настоящий account login,
character creation/MOTD/preparation и `sv_session_preparation_run_live`.
Request state не внедряется напрямую в клиентскую модель.

Изолированный сервер собран как scratch binary. Копия `control.c` содержит
только harness trigger в existing admin console для вызовов настоящих
`Send_request_amt/num/str/cfr/abort`; wrappers наблюдают настоящие
`handle_request_return_*` до/после выполнения. `main/variable/files` пересобраны
в scratch, поскольку существующий `server/main.o` относился к прежнему export
experiment и не соответствовал current source. Остальные server objects
переиспользованы; [server build identity](../.scratch/sv-c017/actual-server/r5/server-build.json)
перечисляет точный состав. Production server/shared sources, objects и
`src/tomenet.server` этим harness не изменены.

Каждый запуск использует отдельный `unshare -Urn` network namespace с loopback,
свежие `lib/save`, `lib/data`, account/character и client profile. Original
save/data не копируются; внешняя сеть недоступна. Автоматический SDL запуск
выполнен через `tests/sv_test_display.py --mode virtual`, отдельный Xvfb и dummy
audio. Ограничение X11 sockets в sandbox устранено approved escalation с тем же
невидимым режимом. Actual renderer в client startup log — соответственно
`software` и `opengl`; desktop не использовался.

Нового `/testreqs`, меню или ручного продуктового workflow не добавлено.
Scratch console triggers отсутствуют в production server и клиенте.

## Actual request cases

В обоих финальных запусках проверен один и тот же bounded сценарий:

| Case | Request и действие | Фактический typed reply |
|---|---|---|
| 0 | AMT `1m35`, resize1280×900→1024×768 и server message при открытом history parent | AMT1350000; draft и parent сохранены |
| 1 | AMT Escape при открытом actual overview | AMT0; тот же overview восстановлен |
| 2 | NUM `-1k5` | NUM−1500 |
| 3 | NUM значение5000000 вне bounds; retry восстанавливает predef−5, Enter | NUM−5 |
| 4 | NUM bounds1..9, Escape | NUM0 несмотря на bounds |
| 5 | STR заменить initial на `answer` | STR `answer`, NUL |
| 6 | STR принять действительно пустую строку | STR NUL |
| 7 | STR Escape | STR ESC,NUL |
| 8 | CFR strict0: Escape оставляет pending, pointer Yes | CFR1 |
| 9 | CFR default1: physical Ctrl+Q | CFR1; сессия продолжает работу |
| 10 | CFR default2: `x` | CFR0 |
| 11 | Server ABORT при AMT | AMT0 |
| 12 | Server ABORT при STR | STR ESC,NUL |
| 13 | Server ABORT при CFR default1 | CFR1 |
| 14 | Server ABORT при CFR strict0; остаётся pending, затем `n` | CFR0 |
| 15 | STR80 ASCII bytes: сохраняется79, виден hint; pointer Send | STR79 bytes,NUL |

[Verification script](../.scratch/sv-c017/actual-server/verify.py) подтвердил
для всех16 запросов точные transport bytes ровно один раз и server-side
`before=request_id/type → after=RID_NONE`. Полные записи:
[r4 server log](../.scratch/sv-c017/actual-server/r4/stdout.log),
[r5 server log](../.scratch/sv-c017/actual-server/r5/stdout.log),
[r4 client trace](../.scratch/sv-c017/actual-server/r4/client-stderr.log),
[r5 client trace](../.scratch/sv-c017/actual-server/r5/client-stderr.log).

Harness использует отдельные отрицательные IDs, поэтому доказаны настоящие
server serializer/receiver и потребление server-owned pending identity/type.
Успех donation/mail/casino/repair/quest gameplay не заявляется: такие полные
business flows остаются C035 и соответствующим поздним callers.

## Карта 9 outcomes / 27 obligations

Для каждого перечисленного outcome сохраняются три exact suffixes:
`obligation.request.<outcome>.result`, `.lifecycle`, `.wire`.
Итого9×3=27, без новых IDs или allocation changes.

| Outcome | Result / native wire evidence | Lifecycle и дополнительные branches |
|---|---|---|
| `answer-amt` | Actual0, production quantity grammar/max/all core | Actual history/resize/update; общий pressure/reset core |
| `cancel-amt` | Actual1/11: явный Escape и ABORT→0 | Actual overview return; primitive abort/core |
| `answer-num` | Actual2/3: signed factors, range retry/default | Production partial/order/range core |
| `cancel-num` | Actual4:0 вне bounds; exact wire | Core ABORT/pressure/stale generation/sequence |
| `answer-str` | Actual5/6/15: edited/empty/79+NUL | Core encoding rejection, encoded byte limit; native clipboard/caret |
| `cancel-str` | Actual7/12: ESC-string | Common reset/abort/parent core |
| `answer-cfr` | Actual8/9/10: strict/default1/default2, pointer/physical | Core CFR version boundary и input modes |
| `cancel-cfr` | Escape/abort выбирает результат конкретного default; strict0 pending | Actual8/13/14; core0/1/2 включая Escape |
| `abort-pending` | Actual11–14: real ID-less ABORT и typed responses | Core no-pending/non-generic scope, once-only flag, BP ordering и stale cleanup |

Все incoming split points и subsequent sentinel проверяются existing core.
CFR на точной версии4.5.6.0.0.1 использует absent default0; actual server
4.9.3.0.2.0 покрывает более новую ветвь. Core подтверждает, что queued ABORT
заменяет ещё не enqueued reply при output pressure, а retry не обгоняет
buffered ingress. Второй concurrent request явно исчерпывает single-owner
capacity (`SV_EVENT_OVERFLOW`), без молчаливой перезаписи или неограниченной очереди.

Это scoped Linux evidence, не автоматический canonical PASS. Полные late
item/spell/store parents C021/C022/C024/C027, business callers C035 и expanded
macro runtime C053 остаются pending у своих owners. Их отсутствие не маскируется
fixture success; canonical ledger и user acceptance этим отчётом не меняются.

## Native image review и независимая проверка

Лично просмотрены actual software кадры wide AMT1280×900, resized AMT1024×768
поверх history, CFR defaultYES, STR79/hint и actual OpenGL resized AMT,
STR79/hint, overview parent после закрытия child. Question wraps, editor/caret,
feedback и обязательные actions видны; draft и живой parent не заменяются новой
сценой. Actual screenshots:
[software AMT/resize](../.scratch/sv-c017/actual-server/r4/captures/amount-resized-draft-history-parent.png),
[software CFR](../.scratch/sv-c017/actual-server/r4/captures/request-09-visible.png),
[software STR79](../.scratch/sv-c017/actual-server/r4/captures/string-79-byte-boundary.png),
[OpenGL AMT/resize](../.scratch/sv-c017/actual-server/r5/captures/amount-resized-draft-history-parent.png),
[OpenGL STR79](../.scratch/sv-c017/actual-server/r5/captures/string-79-byte-boundary.png),
[OpenGL returned overview](../.scratch/sv-c017/actual-server/r5/captures/overview-parent-restored.png).

Отдельного generic-request HTML reference нет; это проверка принятого child
layout и actual native reachability, не заявление browser-pair/pixel parity.
В предфинальных r2/r3 review выявил existing message panel поверх значительной
части overview grid. Finding **closed** в C017005/006: feed временно скрыт под
overview; его pointer regions сняты, message ingestion/retention продолжаются.
Открытая history/query остаётся своим живым child поверх overview, request
рисуется выше. Лично просмотрены final r4/r5 returned overview: вся grid, рамка
и controls видны, постоянная панель их больше не перекрывает. Отдельный
[final targeted probe](../.scratch/sv-c017/native/overview-verification.json)
подтвердил history/input и восстановление feed после закрытия overview.
Приёмка C016 и canonical allocation не переоткрывались.

Независимый review выявил Ctrl+Q interception в normal/pending native host:
исправлены оба пути, generic request сохраняет свой control-byte owner;
actual case9 подтвердил defaultYES без выхода. Найденный другим reviewer
retry-before-ABORT ordering также исправлен и закреплён в production core.
Эти input findings и последующий parent overlap закрыты. Baseline reviewer
независимо проверил финальные app/session/input/host/UI изменения, включая
visual follow-up; итог — actionable findings **NONE**. Повторный runtime
reviewer также не нашёл открытых actionable C017 findings после final r4/r5.

Первый actual запуск [r1](../.scratch/sv-c017/actual-server/r1/command.json)
сохранён как failed: последняя SDL_TEXT_INPUT fixture ссылалась на temporary
stack buffer. Исправлен только scratch lifetime, тот же сценарий повторён
полностью в r2/r3. После найденного parent overlap тот же сценарий повторён
на исправленном build в final r4/r5; production code между final runs не менялся.

## Финальная identity и ограничения

Production executable SHA256:
`4d46dc0a1a7994cbcc98ebd2ae513c44548b99561d963fd96f54266529ae0893`.
Один final actual observer binary использован в r4/r5:
`cf020d4b78a35df22c0be6de1f43a601111a482bc6fe3dbb0d135b67b3e51e37`.
Оба command manifests фиксируют `sourceChangedDuringRun=[]`.
[Integrity audit](../.scratch/sv-c017/evidence-integrity.json) сверил current
15 core sources,3 core binaries,9 native sources,3 overview sources и201 source files/126 linked
production objects каждого final actual run: mismatches отсутствуют. Native
probe перелинкован и повторён на final objects; его metadata также фиксирует
`sourceChangedDuringRun=[]`. Предфинальные r2/r3 сохраняют историческую identity
и не подменяют final evidence.

Проверены Linux software и OpenGL в Xvfb, один wide profile с адресным resize;
реальный desktop/Wayland/GPU/DPI этим не подтверждаются. Windows/MinGW/Wine
[отложены](agents/platform-validation.md). Broad matrix, stress/soak и новые
продуктовые сценарии не добавлялись. Scratch артефакты локальны; постоянная
сводка сохраняет точные checked/pending границы.

Существующий Graphify code graph обновлён после финального изменения кода
([лог](../.scratch/sv-c017/graph-update.log)); AST update не использовал LLM.
Экстрактор сообщает частичный разбор79 существующих файлов с syntax/preprocessor
ограничениями и219 файлов без извлечённых символов. Граф используется для
навигации; выводы этого отчёта сверены по production sources и runtime artifacts.

## Приёмка пользователя — 2026-12-01

[Решение о приёмке](sv-stage-c017-acceptance.md) принимает этап и задачи001–007
в описанных проверенных Linux границах. Исторические указания на отдельную
user acceptance выше описывают технический scope доказательств, а не отменяют
последующее прямое решение пользователя. Canonical ledger не изменён.
