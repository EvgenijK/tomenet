# SV-C023-006 — Проверки Linux и evidence C023

Статус: принят пользователем в проверенных границах Linux, 2026-12-09.
[Приёмка пользователя](../../sv-stage-c023-acceptance.md) зафиксирована отдельно; полный автоматический PASS22 обязательств не заявлен.
Labels: enhancement

Зависимости —001–005. [Снимок обязательств](coverage.json).
Применять AGENTS.md и [правило платформ](../../agents/platform-validation.md):
обязателен Linux, Windows/MinGW/Wine отложены.

## Минимальные core проверки

Дополнить подходящие существующие production-path проверки необходимым
минимумом для новой логики: четыре packet consumers и fragmentation/версии,
построение дерева/search/folding, MOD/DEV exact bytes и server-authoritative
raise, ability threshold/dedup/name/letter/cancel/safe on-off, generation.
Не создавать параллельную реализацию навыков для тестов, новый broad harness
или полную матрицу старого процесса. Расширение набора согласовать заранее.

## Linux build и native проверка

Собрать затронутый SV target и выполнить только применимые существующие
core checks. Для необходимой native проверки использовать настоящий SV,
реальные входы G/m/мышью, live server updates/raise/rejection, Study
и согласованные Q1–Q3. Проверить затронутый layout/input и отсутствие
повторных действий после redraw/resize. Запускать без окон рабочего экрана,
фокуса и звука: предварительно прочитать `tests/README.sv.md`, штатные entry
points либо `tests/sv_test_display.py` с dummy/Xvfb. Ошибка невидимого
режима не разрешает переход к desktop.

## Результаты и границы

Записать ревизию/команды, actual server version, полученные результаты и
непроверенные случаи для22 obligation IDs. Planning snapshot не заменяет
implementation evidence. Не менять canonical allocation/statuses только
по факту анализа или core PASS. Отдельно указать неподключённые C024
execution, C053 arbitrary macro chains и Guide/chat/capture callers.
Согласованный unavailable response до C024 не является успешной активацией.
Если часть canonical input/lifecycle не проверена — оставить её pending.

Для Study записать actual source byte, availability и visible indicator,
затем добавить обратную ссылку в `c012/deferred-acceptance.md` для DA-05.
Не расширять приёмку C012 на не относящиеся к C023 результаты.

## Результаты проверок — 2026-12-08

Реализованы001–005. [Реестр по22 обязательствам](implementation-evidence.json)
содержит конкретные проверенные сценарии и оставшиеся границы; у каждой
записи `partial-evidence`, а не безусловный PASS всех условий canonical ledger.
Канонические allocation/statuses не менялись. Проверено на Linux x86_64.

### Сборка и core

`make -s -C src -f makefile.sv -j4 shell sv-map-ingress-check sv-map-interaction-check sv-status-check`
завершился с кодом0. [Финальный build log](../../../.scratch/sv-c023/checks/build-final.log).
Дополнительные адресные проверки DEV старого peer и output pressure
собраны в [том же существующем target](../../../.scratch/sv-c023/checks/build-wire-edges.log).
Обычные предупреждения `atol` в shared legacy headers не являются новыми
ошибками SV; общий код не изменён.

Три существующих binaries запускались через
`python3 tests/sv_test_display.py --mode headless -- <binary>`: dummy video,
software renderer и dummy audio. Все завершились с кодом0:

- [map-ingress](../../../.scratch/sv-c023/checks/map-ingress-final.log):
  четыре packets, split+sentinel, MOD old/compact/current, dev preservation,
  points, raw/packed aggregates, bounds/cycle/string/reset и Store→Skills.
- [map-interaction](../../../.scratch/sv-c023/checks/map-interaction-final.log):
  дерево/search/#/fold, exact MOD/DEV, dedup/полный named lookup/default,
  pages/upper letter/cancel/stale; настоящий PRF caller safe on/off и hybrid
  suppression. Отдельно DEV peer4.4.8.2 остаётся локальным; заполненная
  исходящая очередь удерживает MOD, пропускает incoming PTS и отправляет
  команду ровно один раз после освобождения места.
- [status](../../../.scratch/sv-c023/checks/status-final.log): существующая
  проверка production status/C012, включая сохранение source значений.

### Локальный сервер и native UI

Локальный TomeNET **4.9.4.0.0.0**, новые server save/data и отдельный профиль
на каждый запуск. Сетевой namespace содержит только loopback; внешняя сеть
недоступна. Xvfb/x11 и dummy audio, без рабочего дисплея. Из-за sandbox
ограничений на netlink/локальные сокеты запуск разрешён вне sandbox,
с сохранением изоляции и невидимого режима.

| Прогон | Layout / ввод / renderer | Результат |
|---|---|---|
| [r6](../../../.scratch/sv-c023/live/r6/results.json) | wide / normal / software |50 шагов, client exit0, исходники стабильны |
| [r7](../../../.scratch/sv-c023/live/r7/results.json) | small / roguelike / OpenGL |50 шагов, client exit0, исходники стабильны |

[Общий результат и wire frames](../../../.scratch/sv-c023/live/results.json):
100 SDL-шагов на одной сборке SV с SHA-256
`b0385cef6cdb1564af2865a37610bbf5bb12fc6df86a03f6b767bdcda53dedcf`.
Наблюдатель слинкован с production objects; вводит обычные SDL-события,
наблюдает UI и отправленные сокетом байты. Fixture только готовит и читает
серверное состояние; MOD/DEV обрабатывают обычные игровые handlers.
Server exit-15 — штатная очистка после успешного client exit0.

Проверены открытие Skills/Abilities кнопками, G/m, поиск и отмена search/#,
обучение клавишей и мышью, c/o, выбор letter/номер и отмена `@`, отсутствие
ACTIVATE_SKILL и сообщение unavailable с сохранением Abilities, resize до
1024×768 и очистка при реальном отключении сервера. Сервер подтвердил:
Combat1000→2000 / points3→2, Device1000→2000 / points2→1; после установки
points0 повторный MOD оставил Device2000. Запросы сверены с exact wire.

Study проверен0→1 отдельно от очков; при points0 Study1 остаётся видимым
на кнопке и в окне. Полный source byte по-прежнему принадлежит C012.
Q1–Q3 реализованы без demo relations/values/активации.

Кадры wide и small лично просмотрены основным агентом; UI-агент независимо
проверил initial/trained/unavailable/resized в r5. Критические controls,
описание и Train доступны при проверенных размерах.
[Skills wide](../../../.scratch/sv-c023/live/r6/captures/skills-trained.png) ·
[Skills small после resize](../../../.scratch/sv-c023/live/r7/captures/skills-resized.png) ·
[Abilities unavailable](../../../.scratch/sv-c023/live/r7/captures/ability-unavailable.png).
Layout/styles сверены с актуальными reference sources; их hashes в реестре.

### Найденные и исправленные ошибки

Независимый review исправил offset страницы Abilities, приоритет Store над
Skills, fence для stale model/layout и отключение pager в named prompt.
Реальный прогон r3/r4 воспроизвёл завершение сессии при открытии пустого
search: UI-kit пытался создать текстовую surface для пустой строки.
Исправлен no-op пустого label и измерение пустого префикса каретки; r5,
затем финальные r6/r7 прошли исходный сценарий полностью. Диагностические
пробы и неуспешные логи сохранены в `.scratch/sv-c023/live/`.

### Остающиеся границы

Выполнение abilities и дочерние prompts — C024; произвольные macro chains,
WAIT/XWAIT — C053. Guide/capture пока показывают unavailable. Все aliases,
комбинации cap/level/mod rejection, native focus/DPI/WM и исторические peers
не прогонялись отдельной полной матрицей. В native были6 abilities на одной
странице; страницы>20 проверены core и source review, не живым серверным
прогоном. Native PRF safe on/off combined и серверный MACRO_FAILURE отдельно
не запускались. Эти условия не выданы за PASS. Подробные границы — в реестре.

### Воспроизведение

Сначала собрать production targets выше. Затем, из корня репозитория:

```bash
python3 .scratch/sv-c023/live/prepare-server.py
python3 .scratch/sv-c023/live/build.py
SV_C023_REAL_RUN=r8 python3 tests/sv_test_display.py --mode virtual -- python3 .scratch/sv-c023/live/launch.py
SV_C023_REAL_RUN=r9 SV_C023_LAYOUT=small SV_C023_ROGUE=1 SV_C023_RENDERER=opengl python3 tests/sv_test_display.py --mode virtual -- python3 .scratch/sv-c023/live/launch.py
python3 .scratch/sv-c023/live/analyze.py
```

Номера запусков должны быть свежими. `analyze.py` проверяет закреплённые
финальные r6/r7; для новых результатов явно изменить список runs. Никаких
существующих сохранений или credentials для воспроизведения не требуется.

### Визуальная доработка Skills — 2026-12-08

По отдельному запросу исправлены девять пунктов [исходной визуальной
сверки](../../../.scratch/sv-c023/skills-visual-comparison.md). Итоговая
[повторная сверка](../../../.scratch/sv-c023/skills-visual-fixes-verification.md)
содержит парные кадры1280×900/1024×768, результаты по каждому пункту,
команды воспроизведения и оставшиеся различия растеризации SDL/CSS.

Production-сборка визуальной итерации SHA-256:
`a4d3683fd9eba3cbfca2fbd5c6bbad235817db8ceed9d6b519be9d3336581808`.
Сборка Linux и три существующих core runner прошли; добавлен один сценарий
production-пути локального фильтра в `map-interaction`. Финальные логи:
`.scratch/sv-c023/checks/*-visual-fixes-final.log`.

Повторные actual-server r10/software и r11/OpenGL завершились exit0,
по50 SDL-шагов каждый. Проверены точные MOD IDs `[1,17,17]`, DEV sentinel,
серверные результаты успешного обучения и отказа при points0; ACTIVATE_SKILL
отсутствует. SHOW/HIDE UNAVAILABLE не раскрывает HIDDEN и не добавляет
пакетов. При points0 отключённый TRAIN не активируется Enter; явная6
сохраняет серверный путь. Study независим от points, RELATED SKILLS без
данных скрыт, выполнение abilities остаётся C024. [Машинный
результат](../../../.scratch/sv-c023/live/visual-fixes-final-results.json).

Прогоны невидимые, через Xvfb с dummy audio и изолированным loopback-сервером;
открытый ручной клиент не затронут. Исходные r6/r7 и промежуточные r8/r9
сохранены. Это адресное evidence текущих изменений, без безусловной приёмки
всех22 обязательств и без расширения прежней матрицы.

### Исправления после ручного просмотра — 2026-12-08

Пользователь обнаружил некачественный отдельный blur Skills и паузы в несколько
секунд при повышении стрелкой и кнопкой. Предыдущий exit0 не измерял время
отклика и не подтверждал отсутствие этой ошибки. [Диагностика
до/после](../../../.scratch/sv-c023/freeze-diagnosis/README.md) сохраняет
воспроизводимые RED-прогоны, минимизацию и раздельную проверку причин.

В r15 повышение занимало957–961ms, пауза между кадрами достигала607ms;
около716–722ms ушли на тысячи полных `sv_skills_input_sync`. Исправлен
production-путь `input/skills`: adjacency с сохранением порядка и HIDDEN,
мемоизация активности и проекция по model revision с явной инвалидизацией
для fold/фильтра/open/reset. Selection/page/scroll продолжают сверяться.
Core-only r16 с неизменённым blur стал GREEN: отклик280–282ms,
пауза112ms, суммарный sync менее0.3ms.

Затем удалены исключительно собственные framebuffer readback/resample и
scene texture Skills. Оставлен тот же UI-kit fill/dim, что в Abilities,
quantity и остальных native modals; остальные согласованные стили сохранены.
На общем неизменившемся участке фона sharpness ratio Skills/Abilities
изменился с0.34 до1.0 в обоих renderers. [Сравнение с
изображениями](../../../.scratch/sv-c023/freeze-diagnosis/blur-baseline.md).
Это замена прежнего blur по пользовательской обратной связи, а не утверждение
полного совпадения с CSS backdrop-filter макета.

Финальная сборка SHA-256:
`36bfabd448acfc6696fd1f2ab3949aa4ac45d743f41b5ebba83effe667d29033`.
Linux build и три прежних core runner прошли. r17/software и r18/OpenGL
повторили100 SDL-шагов на локальном сервере; [машинный
результат](../../../.scratch/sv-c023/live/post-bugfix-results.json).
Минимальный timing-loop r19 стал GREEN: стрелка249ms, кнопка237ms,
пауза между кадрами во время обучения88ms. Сервер подтвердил оба повышения;
ровно два MOD, без DEV/ACTIVATE в минимальном сценарии. Исходный полный
timing-сценарий и текущие source hashes проверены в диагностическом отчёте.
Повтор этого исходного полного сценария r20 также GREEN: стрелка240ms,
кнопка242ms, пауза между кадрами во время обучения86ms при том же пороге500ms.

Новые широкие suites не добавлены. Автоматические SDL-прогоны выполнены
невидимо через штатную обвязку/Xvfb и изолированный локальный сервер;
пользовательский профиль и ручное окно не затронуты. Данные, Study,
скрытый RELATED SKILLS и границы C024/C053 не менялись. Исторические результаты
прошлых сборок сохранены; пользовательская приёмка остаётся отдельной.

### Круглые маркеры и удержание клавиши — 2026-12-09

Ручной просмотр выявил искажение кругов и отсутствие повторного повышения
при удержании клавиши. В [визуальном RED-replay](../../../.scratch/sv-c023/leaf-repeat-fix/circles.md)
яркое тело обученного leaf имело5×6px вместо6×6 в reference; заливка полосами
без AA и отсутствие непрозрачного halo делали видимой линию внутри точки.
Листья переведены на общий UI-kit circle с coverage-AA и ограниченным кешем
renderer. Filled/hollow сохраняют игровой источник; размеры, outline, halo,
glow и цвета задаются JSON. Финальные software/OpenGL кадры дают6×6/32px,
полые маркеры и1024×768 проверены визуально. Pixel-perfect равенство SDL/CSS
не заявляется.

[Repeat RED-loop](../../../.scratch/sv-c023/leaf-repeat-fix/README.md) r21
передавал RIGHT keydown, два repeat=true и KEYUP: до исправления получен
один MOD и Combat2000/points2 вместо трёх MOD и4000/points0. Фильтры
SDL-адаптера и app отвергали repeat в Skills. Теперь только разрешённая
команда повышения6/l проходит после binding resolution; RIGHT/KP6 сохраняют
обычный физический маршрут. Запрещённый COMMAND не обходит фильтр через
fallback стрелки. Поля, fold и Abilities не активируются повторно, companion
TEXT_INPUT не дублирует MOD. Добавлен один production-native сценарий в
существующий `map-interaction`, RED до исправления и GREEN после.

Финальная production-сборка SHA-256:
`4cb9e46307ff2e998a5834482b2f2939881e17a4a587b26e9a26ab1c737bbce7`.
Linux build и три прежних core runner прошли. r25/software и r26/OpenGL
повторили исходный hold-loop: ровно три MOD, серверные Combat4000/points0,
после KEYUP команд и изменений больше нет. r27 повторил штатный полный
50-шаговый сценарий, включая MOD/DEV, Study, filter/HIDDEN и отсутствие
ACTIVATE. [Сводный машинный результат](../../../.scratch/sv-c023/live/leaf-repeat-final-results.json).
Предыдущая latency-проверка r28 также GREEN: стрелка256ms, кнопка269ms,
пауза между кадрами105ms при прежнем пороге500ms.

Все автоматические SDL-прогоны невидимые через штатную обвязку/Xvfb и
изолированный локальный сервер, пользовательский ручной клиент не затронут.
Согласованные данные и серверные лимиты не менялись. Новая широкая suite
не добавлена; исторические RED и промежуточные успешные сборки сохранены.

### Остановка после длительного удержания — 2026-12-09

Пользователь выявил заметное продолжение видимых повышений после отпускания
клавиши при удержании около2s. Предыдущий короткий тест с тремя событиями
и тремя очками этого не проверял. [Новый feedback-loop и
диагностика](../../../.scratch/sv-c023/hold-stop-fix/README.md) сохраняют
независимый producer SDL-событий20Hz, timestamp KEYUP, socket MOD writes,
серверные изменения, ingress и фактически показанные кадры. Очки100 и
level50 исключили раннюю остановку по лимиту.

Before r29:40 повышений за2s, после release не было новых MOD/серверных
повышений, но11 поздних ingress updates продолжались699ms. Сокращённый r31
при30 повышениях за1.5s подтвердил видимый хвост:9 кадров с изменением
значения, последний через610ms. Это очередь ответов, а не продолжающаяся
генерация клавиатурных команд. FLUSH в измеренном интервале отсутствовал.

Узкое исправление находится в `login/preparation.c`: полностью собранный
известный C023 frame передаётся `sv_app_receive` целиком. Его точная длина
определяется существующим `sv_skill_packet_decode` той же версии peer;
production decoder/apply по-прежнему обрабатывает каждый пакет. Для
частичного/ошибочного frame сохранён побайтовый путь. FILE, QUIT/RELOGIN,
startup prefix и поколения не пересекаются; размер ограничен входным
буфером и receive capacity. Частота ввода и число MOD не ограничивались,
входящие пакеты не пропускались, новые очереди/таймеры не добавлялись.

Финальная production-сборка SHA-256:
`23de826eb1920f68f848f3ce4e352bb0261a386f256493a2f21e7c0bd846a103`.
Linux build и три прежних core runner прошли. Тот же минимальный loop r32
стал GREEN:30 команд и серверные значения сохранены, видимый хвост100ms.
Исходный2s/40 loop r33/software и r34/OpenGL также GREEN: все40 MOD,
Combat41000/points60, видимый хвост68/156ms при прежнем пороге500ms.
Штатный полный r35 повторил50 SDL-шагов: MOD/DEV, Study, filter/HIDDEN,
cancel и отсутствие ACTIVATE сохранены. [Машинный
результат](../../../.scratch/sv-c023/live/hold-stop-final-results.json).

Все прогоны невидимые на изолированном локальном сервере. Прежние RED
сохранены, пользовательская приёмка и статусы22 обязательств не менялись.
Обобщение пакетной передачи на прочие frames оставлено отдельно в
[SV-IMP-045](../../sv-improvements.md#sv-imp-045--оценить-пакетную-передачу-прочих-известных-live-frames).

### Исправления финального review — 2026-12-09

По отдельному поручению пользователя два агента исправили macro caller и
актуальность выбранной ability, третий проверил результат на локальном
сервере. Основной агент уточнил документацию и выполнил финальные build/core
checks. Production delta относительно предыдущей проверенной сборки23de:
только `app.c`, `input/skills.c` и `.h`. Legacy/common/server production,
ресурсы и согласованный визуал не менялись. Взаимный review агентов и
независимая сверка основного агента не выявили новых замечаний.

**Макросы.** Обычный Esc владельца больше не стирает допустимый остаток
scoped PRF с переходом к G/m. Другой gameplay tail не допускается.
Missing/invalid/named-cancel/empty-list safe policy сохранена; после
успешного выбора с недоступным пока выполнением Q3 хвост всегда погашается.
При safe off named cancel может продолжить следующий допустимый G/m —
это отличается от обязательного stop после успешного выбора Q3.

**Результат выбора.** SELECTED сверяется с generation, metadata/state,
learned value>=1000 и exact ID/mkey. Потеря актуальности даёт NONE,
снимает chosen identity и увеличивает view revision без новой команды
или sequence. Восстановление skill не воскрешает результат. Нерелевантные
обновления сохраняют выбор, включая named duplicate ID и mkey0.
Будущий C024 consumer также обязан проверить результат перед использованием.

**Документация.** Уточнено, что a..t — отображаемые метки страницы,
а допустимость ввода в обоих клиентах определяется baseline-арифметикой
по полному списку. Новый фильтр букв в production не вводился.

Обе ошибки сначала воспроизведены RED через production-path existing core:
[макрос](../../../.scratch/sv-c023/final-fixes/macro-fix.md) и
[live choice](../../../.scratch/sv-c023/final-fixes/choice-fix.md).
Старая23de сборка также дала actual-server RED r37 для EscEscm из Skills.
После исправления существующие `map-ingress`, `map-interaction`, `status`
прошли на одной финальной сборке; логи `final-fixes/*-final.log`.
Нового test suite и общей матрицы не добавлялось.

Финальная production SHA-256:
`9d448fcd1264c2260ece4bf27011761196e7ef5ddda2cfcf1284799e3cb813bc`.
Команда сборки:
`make -s -C src -f makefile.sv -j4 shell sv-map-ingress-check sv-map-interaction-check sv-status-check`.
Core binaries запущены через `tests/sv_test_display.py --mode headless`;
фактический сервер TomeNET4.9.4.0.0.0 — через Xvfb/dummy audio и отдельный
network namespace с одним loopback, без рабочего дисплея.

| Прогон | Адресная проверка текущей сборки | Результат |
|---|---|---|
| r38 | safe_macros=off, normal PRF из Skills/Abilities, Q3 EscG6 tail, live OTHER/mkey15/mkey0/value0, missing name |25 шагов PASS, нет MOD/DEV/ACTIVATE |
| r40 | Те же25 шагов при safe_macros=on, включая safe abort |PASS, нет MOD/DEV/ACTIVATE |
| r41 | Прежний полный сценарий: обучение/отказ, DEV, Study/filter/HIDDEN, выбор/cancel, resize/disconnect |50 шагов PASS |
| r42 | Прежний software hold/release,2s/40 events,100points/level50 |40 MOD, Combat41000/points60, GREEN; видимый хвост88ms, после release нет новых MOD/server raises |

R36 сохранён как ошибка scratch executable bit. R39 прошёл целевые
исправления, но завершился из-за лишнего Esc fixture в уже закрытом
gameplay: по штатной семантике он открыл Settings. В r40 fixture отправляет
Esc только для ещё открытого Abilities; assertions не ослаблены.
Эти промежуточные запуски не выдаются за PASS.

[Подробные результаты и provenance](../../../.scratch/sv-c023/final-fixes/README.md).
Для финальных прогонов сверены текущий executable,271 production source
и3 ресурса; во время запусков они не менялись. Исторический evidence и
RED-прогоны сохранены. Graphify обновлён после изменений.

Адресные native PRF safe on/off и live identity checks выше теперь имеют
свежее evidence; это не подтверждает все macro/input/lifecycle сочетания.
Native server MACRO_FAILURE, Skills↔chat roundtrip, >20 native abilities,
часть aliases/mod-level-cap отказов, historical peers и WM/DPI остаются
непроверенными в прежних границах. Все22 canonical записи сохраняют
`partial-evidence`; безусловная приёмка ими не заявляется. Ручная приёмка
текущего результата и Study/C012-DA-05 остаётся отдельно. C024/C053 и
отложенные Windows-проверки этой доработкой не реализовывались.

### Удержание навигации Skills — 2026-12-09

По ручной обратной связи исправлен repeat guard, разрешавший только
повышение6/l. Теперь Up/Down и aliases2/8/j/k/KP2/KP8 повторяют
перемещение после binding resolution. Fold/Enter/Abilities/prompt и
blocked COMMAND не получают повторной активации. Production delta —
один guard/comment в `app.c` и комментарий API в `app.h`; ресурсы,
legacy, протокол и серверный авторитет не менялись.

[RED→GREEN и команды](../../../.scratch/sv-c023/navigation-repeat-fix/README.md).
Существующий `map-interaction` дополнен только необходимой проверкой этого
native-пути; он и `map-ingress` прошли headless на финальной сборке SHA
`52afccde4fe7fec7490f6cd2ed43caa30db13607e29c53f44982249c39338deb`.
Локальный r43 отдельно подтвердил обычный Down, repeat Down/Up, стабильный
выбор после KEYUP и отсутствие MOD/DEV от навигации, затем прошёл прежние
50 шагов с exact wire/server state. Source/resources совпали с текущими.
Запуск — Xvfb/dummy audio/private loopback; ручной клиент не затронут.
Прежний evidence и все22 `partial-evidence` сохранены.

### Знаки раскрытия дерева +/− — 2026-12-09

По присланному кадру сверены production Skills и свежий HTML reference.
Раньше SV заменял шрифтовый знак полоской длиной в половину14px рамки:
минус7px с центромY7 против5px/Y5 в макете. Теперь используются глифы
UI-kit, bundled Liberation Mono, JSON `nodeFont`/`nodeTextSize`/
`nodeTextOffsetY` и pixel snapping только bitmap знака. Основной шрифт,
компоновка строк, рамки/листья, hit testing, ввод и protocol не менялись.
Новые поля наследуют builtin defaults в старом внешнем конфиге.

[RED, сравнение обоих знаков и результаты](../../../.scratch/sv-c023/node-mark-fix/README.md).
Final SHA `081ce867c8a9bfadef1f7a3304e44ae0d4d0ad7884c0451de09505843429c63a`.
Существующие ingress/interaction runner прошли headless без новых тестов.
Локальные r52/software и r53/OpenGL дали100 шагов PASS с exact MOD/DEV и
серверным состоянием. Финальный r54 сохранил40/40 повышений, без новых MOD
после generated KEYUP, видимый хвост55ms. Проверки невидимые на изолированном
локальном сервере; source/resources совпали с final build.

Небольшие различия AA coverage SDL_ttf/Skia описаны в отчёте. Pixel-perfect,
desktop DPI, пользовательская приёмка и все22 obligations не объявляются PASS.

### Стилизация Abilities — 2026-12-09

Сверен свежий HTML prototype. Прозрачные строки Skills заменены отдельными
карточными стилями Abilities, исправлены отступы/шрифты/шапка/prompt/footer.
Высота для6 строк382.8px вместо684px, полоса PAGE1/1 скрыта. Стили и метрики
находятся в JSON `skills.abilities`; старый внешний config без этой секции
наследует builtin defaults. Общие прежние Skills styles/settings сохранены.
Bitmap текста Abilities выравниваются по пикселям, без изменения геометрии
строк/кликов и без правок общего UI-kit или поведения ввода/протокола.

[RED→GREEN, сравнение и ограничения](../../../.scratch/sv-c023/abilities-style-fix/README.md).
Final SHA `c52a1952deb3ca545f2e80263be1995ed80f3af81d5aecb2791a5f18aec66ca9`.
Два существующих core runner прошли headless без новых тестов. Final
r59/software и r60/OpenGL дали100 шагов PASS на изолированном локальном
сервере, exact MOD/DEV/server states, no ACTIVATE_SKILL. Источник/ресурсы/
executable/149 production objects совпали с текущими. Просмотрены окна,
поиск по@ и сообщение о недоступности; рабочий экран не использовался.

Содержание вторичной строки остаётся серверным именем навыка; demo descriptions
и индикаторы active/inactive без серверных данных не добавлены. */?/Space
сохраняют list toggle baseline; C024 выполнение не реализовано. Общий backdrop
сохранён. Pixel-perfect/DPI/ручная приёмка и22 canonical obligations не
объявляются PASS. r55–r58 — промежуточные сохранённые варианты.

### Навигация Abilities и одна строка — 2026-12-09

По ручной обратной связи воспроизведены два последовательных RED через
production SDL/core: не работал обычный Down, после исправления interaction
не проходил repeat Down. Добавлены native Up/Down/2/8/KP2/KP8 с wrap и
страницей за выделением; repeats ограничены навигацией после binding
resolution, Enter/буквы выбирают однократно. j/k остаются буквами. UI
следует прокруткой за выбором и сбрасывает старый row focus, чтобы Enter
после мыши/стрелки выбирал текущую строку. Подпись убрана, карточка30px по
прямому уточнению пользователя, имеющему приоритет над прежним макетом.

[Диагностика, кадры, результаты и границы](../../../.scratch/sv-c023/abilities-navigation-fix/README.md).
Final SHA `e6f68720a54e4c60d16cd91ce934f4d9eeaf8253180781d3265832b9f7f20edc`.
Два существующих core runner прошли headless. Минимальный existing regression
дополнен обычной/повторной навигацией, paired text, bindings, wrap и Enter;
interaction проверяет переход через20 элементов. Новых suites нет.

r61/software и r62/OpenGL: по50 stages; внутри Abilities дополнительно40
Down events/около2s, обычный и повторный Up, KEYUP и250ms стабильного выбора,
затем click→Down→Enter и подавление repeated Enter. MOD/DEV от навигации0,
choice sequence не меняется до выбора. Exact server MOD/DEV/state и
отсутствие ACTIVATE подтверждены прежним сценарием. Все current source/
resource/executable/149 object hashes совпали; фон/шрифты/прочие согласованные
решения сохранены. Xvfb/private loopback/dummy audio, desktop не затронут.

Физическая клавиатура/OS autorepeat, native >20 scroll, desktop DPI и полная
canonical приёмка отдельно.22 partial-evidence и Study/C012-DA05 сохранены.

### Остановка на границах Skills/Abilities — 2026-12-09

По прямому уточнению пользователя индексы навигации ограничиваются первым/
последним элементом вместо циклического перехода. Обычные и повторные
Up/Down проверены для обеих поверхностей через existing core regression
(RED каждой ветки → GREEN). Interaction/ingress прошли headless без новых
suites. Final SHA `34c6ff1817fff39e0e77ea0634da9d1eddb1eb3cf81e3ba3b6cc8a3e52c9f2d3`.

[Результаты и команды](../../../.scratch/sv-c023/navigation-bounds-fix/README.md).
Локальный r63/software/Xvfb: Skills20 repeats у каждого края, Abilities40
Down/40 Up с остановкой на обоих краях, KEYUP/stable150–250ms. MOD/DEV от
навигации0, click→Down→Enter и repeat Enter suppression сохранены. Прежний
50-stage сценарий, exact wire/server state, Study/filter и no ACTIVATE
прошли. Current source/resource/executable/149 object hashes совпали.

AGENTS.md и актуальный контракт уточнены; исторический wrap evidence сохранён
как история прежнего решения. Правка реализации ограничена Skills/Abilities;
полная проверка всех списков, физическая клавиатура и canonical приёмка отдельно.

2026-12-09 — [Принято пользователем вместе с C023](../../sv-stage-c023-acceptance.md).
Исторические pending observations выше сохраняют дату и границы;
непроверенные автоматические сценарии не объявляются PASS.
