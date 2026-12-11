# C016 — реализация и проверка на Linux

**C016 принят пользователем2026-12-01** в проверенных границах, включая
последние R1/N1 fixes: [решение](sv-stage-c016-acceptance.md).
Canonical registration и поздние callers сохраняют прежние границы;
исторические результаты и состояния ниже не переписываются.
Сырые `.scratch` файлы сохраняются локально и не входят в опубликованный
коммит; ссылки на них описывают локальный evidence checkout.

2026-11-30. Реализованы согласованные функции C016. Пользовательская приёмка и
canonical runtime registration отдельно; canonical JSON не изменялись.
Плановый denominator сохранён: **9 outcomes / 28 obligations**.

## Пользовательский результат

- Одна постоянная панель **All / Chat / No chat**, с независимой прокруткой.
- **Ctrl+P** открывает все сообщения, **Ctrl+O** — чат и важные. Режим панели
  не меняет источник истории. Истории оформлены как логические окна нового UI.
- Navigation/goto/horizontal scroll, Find/Mark/POSIX regex встроены в истории.
  Сохранены raw matching, старый порядок поиска, mode transitions, cancel,
  ошибки и подсветка целой строки; normal bundles имеют счётчик повторов.
- Четыре bounded sources живут отдельно от session и UI; process-level relog
  не повторяет notes/clone. Native потребитель освобождает pending64 после
  однократной обязательной обработки; панель и история ничего не исполняют.
- Application/character preference `#:` проходят реальную preparation assembly;
  порядок option/message учитывается, чужие ACTION/OPTION и queue сохраняются.
  Martyr обрабатывается по occurrences; idle имеет явный recipient/result.

## Проверки

| Проверка | Результат |
|---|---|
| `make -C src -f makefile.sv -j4 tomenet-sv` | PASS, `-Wall -Wextra -Werror` production modules |
| `python3 tests/sv_message_checks.py` | PASS, ASan/UBSan/LeakSanitizer; разрешённый запуск вне sandbox |
| `tests/sv/c016-messages.c` strict C11 + ASan/UBSan/LSan | PASS, production history/recall modules |
| Existing `tests/sv/map-ingress.c` cleanup case | RED до исправления normal22, GREEN после |
| Actual local server r9 | PASS, small / OpenGL, 16 SDL-driven steps |
| Actual local server r10 | PASS, wide / software, те же 16 steps |
| Независимый [review](tasks/c016/review-implementation.md) | Замечания исправлены в проверенных границах |

Core проверяет routing252/253/254, partial/malformed/clear, pointer/byte eviction,
continuous burst131, notes bytes до name highlight и formatted clone после него,
нет replay при read/draw/relog, same-value Martyr, idle selective ack, option/
timestamp/topline transitions, packet→lamp (local/disabled/partial/complete),
Find/Mark/regex/empty/no-match/cancel, anchors и stale epoch. Точный перечень и
команды: [core](tasks/c016/SV-C016-005-recall-interactions.md#реализация-core--2026-11-30),
[ingress](../.scratch/sv-c016/ingress-core/README.md).

Native сценарий проходит настоящий account/birth/MOTD/preparation/live pipeline
TomeNET server4.9.3.0.2.0. Проверяет реальные сообщения сервера, обе истории,
Find по слову серверного сообщения, ошибочный regex с сохранением mark, три
фильтра, resize и history→overview parent→gameplay. Пять preference messages
(all/chat, application/character) присутствуют ровно один раз; executable action
остаётся в очереди; clone-файл равен ровно `C016 LOAD CLONED\n` при flags off/on/off.
Оба запуска используют Xvfb и dummy audio, свежие профили/библиотеки и пустые
save/data, отдельные loopback-only network namespaces. Source changes during run=[];
серверы завершены и reaped, observers exit0. Это moved-preparation native runner;
outer automatic reconnect/final-review loop дополнительно не заявляется проверенным.
OpenGL здесь Xvfb/Mesa; реальный GPU/Wayland/DPI и ручной desktop review не заявлены.

## Найденные и исправленные дефекты

Independent review исправил raw notes-before-highlight, lifetime/input fences,
Ctrl+Q ownership, pending game prefix при history entry, goto semantics,
счётчик повторов, полный colour vocabulary/selector role, целые строки small feed.
При actual small run r3 выявлено старое ограничение cleanup только big44:
сервер очищает status row и при normal22, эти CHAR clears заполняли auxiliary32.
Исправлен только predicate `protocol/map-update.c`, без увеличения очередей или
изменения negotiated viewport. Исторический r3 failure сохранён; final r9/r10 PASS.
Устаревший SDL cleanup diagnostic записан в [список улучшений](sv-improvements.md).

## Учёт outcomes

[Локальная запись всех 28 obligation IDs](tasks/c016/implementation-evidence.json)
содержит scope и remaining boundaries. Это evidence-recorded, не автоматическое
повышение canonical statuses.

| Capability | Obligations | Evidence в текущем scope |
|---|---:|---|
| `capability.messages.recall-read` | 3 | Core + native + review |
| `capability.messages.recall-navigate` | 3 | Core + native + review |
| `capability.messages.recall-search` | 3 | Core + native + review |
| `capability.messages.recall-close` | 3 | Core + native + review |
| `capability.messages.important-read` | 3 | Core + native + review |
| `capability.messages.important-navigate` | 3 | Core + native + review |
| `capability.messages.important-search` | 3 | Core + native + review |
| `capability.messages.important-close` | 3 | Core + native + review |
| `capability.messages.read-live` | 4 | Core + native + review |

## Согласованные поздние границы

- C028 chat editor/send, C029 export/exit-log, C032 actual death/final-review,
  C042 clipboard, C053 macro runtime, C061 capture используют подготовленные
  source/continuation seams; их actual consumers здесь не получают PASS.
- C055: SOUND ещё framed passive, SOUND→lightning/audio и actual idle mute
  pending. При отсутствии idle recipient не выводится выдуманный Auto-muted;
  исходная bounded body/idle очередь сохраняется для поздних C052/C055 owners.
- C044 product Settings и C045/C047/C049 option forms остаются своим этапам;
  текущие effective message options уже имеют actual consumers C016.
- Windows/MinGW/Wine deferred по правилу проекта. Пользовательская приёмка
  и canonical registry отдельные действия.

## Воспроизведение и provenance

База: `5cdfc56e1a1008d877d7fbfa0bd17b9ae7dc2da3` + рабочие изменения C016.
Native binary SHA256: `76df22faf8a39d0eb6e328e1603f441777c8a7e9b3f794806dac88cd1e3b81b6`.
Observer SHA256: `35f1c4e92588443bb1710038c6ade5017da625ed4cf85b8f29e7b8f2e081a311`.

Все exact argv, hashes126 linked objects, sources/captures и namespace metadata:
[build.json](../.scratch/sv-c016-implementation/real-server/build.json),
[r9](../.scratch/sv-c016-implementation/real-server/r9/command.json),
[r10](../.scratch/sv-c016-implementation/real-server/r10/command.json).
Сохранены [build log](../.scratch/sv-c016-implementation/build-final.log),
[core log](../.scratch/sv-c016-implementation/message-core-final.log),
[r9 trace](../.scratch/sv-c016-implementation/real-server/r9/client-stderr.log),
[r10 trace](../.scratch/sv-c016-implementation/real-server/r10/client-stderr.log).
Fixture credentials только синтетические; auth wire dumps не используются как
публикуемая семантическая сводка.

```sh
python3 .scratch/sv-c016-implementation/real-server/build.py
SV_C016_REAL_RUN=rNEW SV_C016_LAYOUT=small SV_C016_RENDERER=opengl python3 tests/sv_test_display.py --mode virtual -- python3 .scratch/sv-c016-implementation/real-server/launch.py
```

`rNEW` заменить на свежий `r` + число; существующий run не перезаписывается.
Для wide/software убрать `SV_C016_LAYOUT` и `SV_C016_RENDERER`.
При sandbox запрете локальных сокетов повторяется та же invisible команда через
разрешённый запуск вне sandbox. Graphify обновлён после code changes.

## Исправления оформления историй 011/012 — 2026-11-30

[011](tasks/c016/SV-C016-011-history-window-appearance.md) и
[012](tasks/c016/SV-C016-012-history-reading-presentation.md) реализованы локально
в `ui/messages.[ch]`: reference-derived geometry/material/head/close, верхнее
выравнивание короткой истории, scrollbar/drag, centered unread и inline search
footer. [Disposition V01–V07 со снимками](tasks/c016/visual-review.md#исправления-и-проверка--2026-11-30).
Source-зона информационная, нового switching action нет.

Адресные actual local-server [r3 wide/software](../.scratch/sv-c016-visual-fixes/real-server/r3/command.json)
и [r4 small/OpenGL](../.scratch/sv-c016-visual-fixes/real-server/r4/command.json):
по23 шага/exit0, same observer SHA256
`fe7ce137530209aa17f09b3b24cef825b934c262dd64fdd333163eec3e9e5473`,
126 текущих production objects, `sourceChangedDuringRun=[]`. Production binary
SHA256 `06a3446deb81fef16270973501a1cb3165db7b1df31f6b8f47387ceb3775087e`.
Xvfb/dummy audio, UI100%; старые16 шагов сохранены плюс bounded long/unread/
thumb scenario. 60 реальных штатных8ball server broadcasts и1 при прокрутке
проверены как `local=false`; anchor41 сохранён, unread1, click latest сбрасывает
count, thumb drag приводит к42/count73. Server binary/scripts не менялись;
console credentials только синтетического изолированного fixture. Копии build/
object manifests и [итоговый metadata](../.scratch/sv-c016-visual-fixes/verification.json)
сохранены рядом с runs. Ранние r1/r2 failed scratch fixture attempts сохранены,
не считаются успешными проверками.

Сборка Linux PASS. Core production behavior не менялся, новая test suite не
добавлялась. Исходный functional evidence выше остаётся историческим; scoped
native frames лично просмотрены. Browser/native reference pair недоступна по
прежнему browser restriction и остаётся pending, как и пользовательская
визуальная приёмка/canonical registration. C028 и остальные поздние owners
не расширены и PASS от этих кадров не получают.

[Независимый review исправлений](tasks/c016/review-visual-implementation.md):
открытых findings нет, source и выбранные final native кадры просмотрены.
Существующий Graphify обновлён после code freeze:
[лог](../.scratch/sv-c016-history-fixes/graph-update.log).

## Keyboard clock и feedback поиска — 2026-11-30

После ручного просмотра исправлена обнаруженная пользователем фильтрация
свежих Backspace/Escape по несопоставимому backend timestamp в history UI.
Переходы владельца ввода отделены очисткой keyboard/text очереди, как уже
применялось в pregame; matching/retention/wire и legacy код не менялись.
Escape соответствует явным веткам обеих legacy histories: query отменяется,
следующее отдельное нажатие закрывает историю.

[008: red/green и точные границы replay](tasks/c016/SV-C016-008-native-messages-ui.md)
и [012: выбранный постоянный feedback](tasks/c016/SV-C016-012-history-reading-presentation.md).
[Сводка](../.scratch/sv-c016-input-fixes/verification.json): old path RED
на Backspace/ESC; final native replay PASS для трёх query, queue tail/held key
и обеих историй. Прежний actual-server small/OpenGL сценарий повторён:23шага,
exit0. Все SDL запуски Xvfb/dummy audio; обе final assemblies содержат126
current production objects, sourceChangedDuringRun=[]. Пересобран обычный
`src/tomenet-sv`; выбранные final screenshots просмотрены.

Проверка clocks — диагностический replay свежих SDL events с timestamp1,
не новая desktop запись физических нажатий. Новых suites/core tests нет.
[Graph update](../.scratch/sv-c016-input-fixes/graph-update.log) выполнен после
финального source freeze. Canonical registration, user acceptance, browser
reference pair и ранее распределённые поздние callers остаются отдельно.

## Четыре режима и widget style — 2026-11-30

По последующему решению пользователя все четыре retained sources доступны
ЛКМ в обоих заголовках, без новых Chat/No chat hotkeys. Panel/window view state
независимы, title открывает источник панели, Ctrl+P/Ctrl+O сохраняются.
Production recall разрешает CHAT/NO_CHAT; existing core check минимально
проверяет новые readers/search. Messages переиспользует material/border
Character и widget header/body роли; glyph cache учитывает размеры panel/history.

[Личная сверка макета, before/after и native source switching](tasks/c016/visual-review.md),
[metadata](../.scratch/sv-c016-modes-panel/verification.json). Свежий опубликованный
HTTPS макет получен и просмотрен; старое ограничение локального file URL не
обходилось. Scoped wide/software и full small/OpenGL — по23шага/exit0;126
production objects, sourceChangedDuringRun=[]. Minimal core RED→ASan/UBSan/LSan
GREEN; Linux build и graph update PASS. Canonical9/28/registration не менялись;
пользовательская приёмка и поздние callers остаются отдельно.

## Исправления Character/history — 2026-11-30

Постоянная панель сообщений помещена под затемнение и ввод Character.
Ctrl+P/Ctrl+O выбирают источник в открытой истории, h/H циклически переключают
новые вкладки Character. Заголовок истории сверен снимками с опубликованным
макетом и исправлен. Подробности, RED/GREEN и ограничения —
[визуальная сверка](tasks/c016/visual-review.md#character-клавиши-и-заголовок--2026-11-30).
Артефакты: `.scratch/sv-c016-modal-followup/`, Linux build и изолированные
actual-server/Xvfb прогоны: modal r5, hotkeys r6, h/H r7, full small/OpenGL r1.

## Строка карты и placeholder — 2026-11-30

Исправлена привязка topline к полной области карты. Добавлена нижняя заглушка
Message по макету с сохранением поиска отдельной строкой. Chat send остаётся C028.
[Сверка и снимки](tasks/c016/visual-review.md#строка-карты-и-заглушка-message--2026-11-30).
Артефакты `.scratch/sv-c016-composer-placement/`: RED server/r2, GREEN server/r3,
existing full-server/r1 small/OpenGL. Linux build PASS, production object hashes
проверены; новые постоянные тестовые suite не добавлены.

## Исправления повторного review — 2026-12-01

R1/P2 (ложный unread скрытых сообщений) и N1/P3 (частные реакции в app step)
исправлены по отдельным техническим постановкам. Для каждого замечания
постановку, реализацию и независимый review выполнили разные агенты.
Сборка общей версии, existing core с ASan/UBSan/LSan, адресный UI RED→GREEN
и actual local-server small/OpenGL23 шага прошли; новых findings нет.
[Итог, точные границы и evidence](tasks/c016/review-fixes-2026-12-01.md).
Canonical9/28/registration и пользовательская приёмка остаются отдельно.
