# План функциональных этапов SV после B

> Проверки платформ с 2026-10-28: [обязателен Linux](agents/platform-validation.md).
> Windows/MinGW/Wine сборки и проверки временно отложены для всех задач и этапов
> и не блокируют текущую приёмку; прежние matrix и результаты ниже сохраняются.

Этапы A (8 outcomes) и B (54 outcomes) заморожены. Разбиение C001–C064
от 2026-10-06 охватывало 863 outcomes прежних C–G. После исключения
подтверждения подбора 2026-12-04 в C001–C064 остался 861 outcome,
а всего в реестре 923 активных результата. Machine-readable authority —
[`capabilities/stages.json`](capabilities/stages.json), schema —
[`capabilities/stages.schema.json`](capabilities/stages.schema.json).

Каждый этап после B содержит только один namespace `capability.<block>`. Один
блок может иметь несколько последовательных slices: ранний slice содержит только
минимум для usable client, поздний принимает optional или интеграционное поведение.
Это acceptance slices, а не требование создавать отдельный архитектурный модуль.

C015: [состав этапа и задачи001–012](tasks/c015/README.md),
[baseline/production seams и вопросы](tasks/c015/source-contract.md),
[точный planning snapshot 7 outcomes / 21 obligations](tasks/c015/coverage.json).
Реализация и scoped Linux проверки выполнены 2026-11-20 тремя агентами;
[evidence](sv-c015-evidence.md) содержит core/native/software/OpenGL результаты
и точные pending границы. [C015 принят пользователем](sv-stage-c015-acceptance.md)
2026-11-23, включая финальные keyboard/hover fixes. Canonical registration
не менялась; прежняя причина EU post-ACK stall012 остаётся неустановленной. Local / World и сохранение active SDL3 version behavior
согласованы пользователем (Q1/Q2 закрыты).
[Обязательная сверка с макетом](tasks/c015/visual-acceptance.md) включена в001–006:
реальные browser/native pairs, личный и независимый image review, closure findings.
Без неё native части и итоговая готовность этапа остаются visual pending.
Canonical allocation/statuses сохранены.

2026-11-21: [повторный SDL3 parity audit](tasks/c015/parity-audit.md) выявил
пропуски глобальной карты;007–010 реализованы и адресно проверены на Linux:
[follow-up evidence](sv-c015-followup-evidence.md). Это не полная canonical
приёмка C015; пользователь принял этап позднее, 2026-11-23.
Для chat/capture/macros/audio добавлены конкретные map integrations в принимающие
C016/C028/C061/C053/C055 задачи. Evidence2026-11-20 сохраняет прежние scoped границы.

C016: [состав этапа и задачи001–013](tasks/c016/README.md),
[baseline, production seams и вопросы](tasks/c016/source-contract.md),
[planning snapshot 9 outcomes / 28 obligations](tasks/c016/coverage.json).
2026-11-27 подготовлен полный план live feed, recall/important и интеграций;
код не изменён, runtime PASS и пользовательская приёмка не заявлены.
2026-11-30 пользователь согласовал одну панель All/Chat/No chat и истории
Ctrl+P (все) / Ctrl+O (чат + важные) в оформлении макета. Последующим решением
того же дня: логику поиска legacy сохранить и встроить в окно истории нового
интерфейса. Q1/Q2 закрыты; реализация этим решением не заявлена.
[Review трёх агентов](tasks/c016/stage-distribution.md) закрепил распределение:
010 — одна постоянная панель; истории/поиск остаются005/006/008. Late callers
уточнены в C028/C029/C032/C042/C053/C055/C061, option UI — C044/C045/C047/C049.
2026-11-30: согласованный scope реализован агентами; [итоговый evidence](sv-c016-evidence.md)
фиксирует Linux core ASan/UBSan/LeakSanitizer и actual local-server r9/r10
(small/OpenGL, wide/software, по16 SDL steps). Независимый review завершён,
найденный normal22 status-row cleanup исправлен в C016. Поздние callers сохраняют
свои pending границы; canonical registration и пользовательская приёмка отдельно.

2026-12-01: [C016 и реализованные задачи001–013 приняты пользователем](sv-stage-c016-acceptance.md),
включая четыре режима обеих surfaces, финальные UI/input fixes и исправления
R1/N1 после независимой перепроверки. [Итог проверок](tasks/c016/review-fixes-2026-12-01.md).
Поздние audio/chat/export/final-review/copy/macro/capture callers остаются своим
этапам; canonical registration автоматически не меняется.

C017: [состав этапа и задачи001–007](tasks/c017/README.md),
[baseline и production seams](tasks/c017/source-contract.md),
[planning snapshot9 outcomes /27 obligations](tasks/c017/coverage.json).
2026-12-01 три агента проанализировали canonical scope, legacy semantics и
текущий SV. Подготовлены задачи для AMT/NUM/STR/CFR, REQUEST_ABORT и native
parent/input integration. [Q1 закрыт](tasks/c017/questions.md) решением
пользователя2026-12-01: поле STR ограничено79 байтами игровой кодировки;
открытых продуктовых вопросов нет. Остальная семантика определена baseline.
На момент подготовки код и тесты ещё не менялись, runtime evidence не заявлялся.

Позднее2026-12-01 C017 реализован агентами: [итоговое evidence](sv-c017-evidence.md)
фиксирует Linux core ASan/UBSan/LeakSanitizer, native child/input review и actual
local-server software/OpenGL (по16 запросов, exact-once replies и server
ID/type consumption, без source drift). Независимые findings по BP/ABORT order
и Ctrl+Q/input ownership исправлены. Найденный feed/overview overlap закрыт
в C017005/006 и повторно проверен на final software r4/OpenGL r5; финальный
review без actionable замечаний.
STR поле79 bytes сохраняет решение Q1; late gameplay/macro callers и canonical
registration остаются отдельно. [C017 и задачи001–007 приняты пользователем](sv-stage-c017-acceptance.md)
2026-12-01 после просмотра текущего клиента.

C018: [состав этапа и задачи001–007](tasks/c018/README.md),
[baseline и protocol contract](tasks/c018/source-contract.md),
[текущие production seams и UX reference](tasks/c018/implementation-seams.md),
[planning snapshot8 outcomes /20 obligations](tasks/c018/coverage.json).
2026-12-01 три агента проанализировали target/inspection scope и подготовили
задачи: TARGET_INFO state, hostile/manual/cancel, friendly one-shot, look,
parent/router lifecycle, native map UI и evidence. [Блокирующих продуктовых
вопросов для baseline scope не обнаружено](tasks/c018/questions.md).
Существующий Look reference задаёт оформление; demo direct-cell/cache не
заменяют серверную семантику. Отдельное server browsing наблюдение вынесено
в [SV-IMP-019](sv-improvements.md#sv-imp-019--исследовать-server-target-info-при-явном-выборе-цели).
Код и тесты не изменены, runtime evidence/приёмка не заявлены;
canonical allocation, prerequisites и statuses сохранены.

Позднее2026-12-01 C018 реализован агентами: [итоговое evidence](sv-c018-evidence.md)
фиксирует Linux default production core и ASan/UBSan/LeakSanitizer PASS,
actual local-server с двумя SV clients: OpenGL/small/rogue r3 и
software/wide/normal r4, lawful hostile/friendly/stationary targets, exact wire
и server consumption, Look без движения, C017 child/resume и resize.
Независимые Spec/Standards и image review завершены; findings закрыты,
source/object drift отсутствует. Неуспешные fixture attempts r1/r2 сохранены.
2026-12-02 [C018 и задачи001–007 приняты пользователем](sv-stage-c018-acceptance.md)
после ручных исправлений и успешного входа новым персонажем. Поздние
gameplay/chat/macro/capture callers и canonical registration остаются отдельно;
canonical allocation/statuses не изменены.

C019: [состав этапа и задачи 001–005](tasks/c019/README.md),
[контракт](tasks/c019/source-contract.md), [вопросы](tasks/c019/questions.md)
и [снимок 6 outcomes / 16 obligations](tasks/c019/coverage.json).
2026-12-02 подготовлен план выбора направления, вложенного targeting C018
и ответа на `PKT_DIRECTION`. Блокирующих продуктовых вопросов по
текущему scope не обнаружено. Задачи 001–005 реализованы и проверены на Linux.
[Evidence](sv-c019-evidence.md) включает default core, ASan/UBSan/LeakSanitizer,
локальный сервер software/OpenGL, отмену и disconnect. Вызов Bash из
игрового ввода остаётся за C020.
[C019 и задачи 001–005 приняты пользователем](sv-stage-c019-acceptance.md)
2026-12-02. Ручная проверка отложена до подключения игровых команд.

C020: [состав этапа и задачи 001–006](tasks/c020/README.md),
[контракт](tasks/c020/source-contract.md), [вопросы](tasks/c020/questions.md)
и [снимок 19 outcomes / 57 obligations](tasks/c020/coverage.json).
2026-12-02 подготовлен план движения, действий с соседними клетками, подбора
на месте, поиска и отдыха, лестниц, местоположения и управления очередью
действий. Блокирующих продуктовых вопросов по текущему scope не обнаружено.
Задачи 001–005 реализованы. [006](tasks/c020/SV-C020-006-evidence.md) фиксирует
результаты Linux core и локального сервера, включая проверенные сценарии и
границы evidence для [57 обязательств](tasks/c020/implementation-evidence.json).
После повторной сверки с legacy SDL3/X11 и сервером уточнены правила
привязок, Bash, отдыха, оглушения, переходов и серверной очереди.
[Контракт C020](tasks/c020/source-contract.md).
[C020 и задачи 001–006 приняты пользователем](sv-stage-c020-acceptance.md)
2026-12-02 в проверенных границах Linux.

C021: [состав этапа и задачи 001–007](tasks/c021/README.md),
[сверка с legacy](tasks/c021/source-contract.md), [вопросы](tasks/c021/questions.md)
и [снимок 23 возможностей / 96 обязательств](tasks/c021/coverage.json).
2026-12-03 реализованы данные инвентаря, экипировки, сумок и пола, newest,
выбор предмета и ответ на запрос сервера, автонадписи, списки с прямой отправкой
в чат и серверные подробности предмета. [Отчёт 007](tasks/c021/SV-C021-007-evidence.md)
фиксирует проверки ядра и два прогона на локальном TomeNET.
[Реестр проверок](tasks/c021/implementation-evidence.json) содержит результаты
и остающиеся границы по каждому обязательству.
[C021 и задачи 001–007 приняты пользователем](sv-stage-c021-acceptance.md)
2026-12-03 в проверенных границах Linux. Принятая сборка включает ввод чата
и команд над картой, совмещаемые рамки выбора и новейшего предмета и `+`
с отступом рядом с буквой слота.

C022: [состав этапа и задачи](tasks/c022/README.md),
[сверка с legacy](tasks/c022/source-contract.md), [вопросы и решения](tasks/c022/questions.md)
и [снимок 45 возможностей / 182 обязательства](tasks/c022/coverage.json).
2026-12-03 подготовлен план обычных предметных действий. 2026-12-04
пользователь перенёс отмену активации вместе с самой активацией
в [C025](tasks/c025/README.md) и
[исключил диалог подтверждения подбора](tasks/c022/questions.md#подтверждение-подбора-на-сервере).
Обычные предметные действия подключены в SV. [Отчёт 010](tasks/c022/SV-C022-010-evidence.md)
фиксирует проверки ядра и игрового поведения на локальном сервере Linux,
а [реестр проверок](tasks/c022/implementation-evidence.json) содержит
границы доказательств по каждому обязательству.
В C022 также реализованы [виджеты Inventory и Equipment и временная вкладка
видимости правой панели](tasks/c022/README.md). В том же этапе реализован
[виджет Bags с переключателем видимости](tasks/c022/SV-C022-014-bags-sidebar-widget.md).
Продуктовая замена временной вкладки входит в
[SV-C044-006](tasks/c044/SV-C044-006-product-widget-settings.md).
[C022 и задачи 002–008, 010–014 приняты пользователем](sv-stage-c022-acceptance.md)
2026-12-05 в проверенных границах Linux.

C023: [состав этапа и задачи001–006](tasks/c023/README.md),
[сверка с legacy и текущим SV](tasks/c023/source-contract.md),
[снимок6 возможностей /22 обязательств](tasks/c023/coverage.json).
2026-12-08 три агента проанализировали данные и дерево навыков, повышение,
раскрытие и выбор/отмену abilities. Пользователь согласовал
[Q1–Q3](tasks/c023/questions.md): Study на кнопке Skills/G и в окне;
detail только с достоверными данными; до C024 сообщение о недоступности
выполнения и сохранение Abilities. Задачи001–005 реализованы в SV. [Итог006](tasks/c023/SV-C023-006-evidence.md)
фиксирует core PASS и два финальных прогона на локальном TomeNET4.9.4.0.0.0:
wide/software и small/roguelike/OpenGL,100 SDL-шагов на одной стабильной сборке.
[Реестр evidence](tasks/c023/implementation-evidence.json) фиксирует22 scoped
dispositions без безусловного полного автоматического PASS.
[C023 и задачи001–006 приняты пользователем](sv-stage-c023-acceptance.md)
2026-12-09 после ручной проверки финальной сборки; совместная приёмка
Study/C012-DA-05 закрыта в проверенных Linux границах.
Canonical allocation/statuses сохранены. Применение выбранной способности
остаётся C024, item activation/Use — C025.

C024: [состав этапа и задачи001–019](tasks/c024/README.md),
[сверка с legacy и точки подключения SV](tasks/c024/source-contract.md),
[planning snapshot34 возможностей /137 обязательств](tasks/c024/coverage.json).
2026-12-09 три агента проанализировали school/realm spells и книги,
special abilities, текущий SV и UX reference. Подготовлены metadata consumer,
C023 execution dispatch, SV-local Lua gameplay bridge, игровые flows,
parent/scoped macro lifecycle, native UI и необходимый Linux evidence.
[Q1 согласован](tasks/c024/questions.md): сохранять недоступные поля с «—»,
mimic form — имя/номер как в legacy. По Q2 extended breath names сохраняются
с явными кодами7–12. По Q3 unknown trap kit продолжает
выбор без фильтра типа, с окончательной server validation. Legacy улучшения — отдельно
SV-IMP-046–052. Реализация C024 выполнена в SV; Linux core, sanitizers и
настоящий локальный сервер проверены в [указанном объёме](sv-c024-evidence.md).
[Реестр реализации34/137](tasks/c024/implementation-evidence.json) сохраняет
границы evidence. [C024 и задачи001–019 приняты пользователем](sv-stage-c024-acceptance.md)
2026-12-10 после ручной проверки последней сборки на своём сервере.
Canonical allocation/statuses и исторические scoped dispositions сохранены.
Последние изменения: единый help, компактный Mimic/стойки, исправленный ввод,
поиск и книги/spells, Rune без прокрутки; пустые Damage/State дыхания удалены
по последнему решению пользователя.

C026: [состав этапа и задачи 001–006](tasks/c026/README.md),
[baseline и production seams](tasks/c026/source-contract.md),
[planning snapshot 11 возможностей / 45 обязательств](tasks/c026/coverage.json).
2026-12-11 три агента сверили legacy combat, текущий SV и canonical allocation.
Подготовлены Fire/Throw, Steal/Spike, Sip/Telekinesis/Cloak, native input/
parent/scoped macro integration и необходимый Linux evidence. Fire не выбирает
ammo; Throw сохраняет dir→signed item; прямой Spike использует существующий
путь и command_dir; Telekinesis соответствует активному server mind handler.
[Блокирующих продуктовых вопросов нет](tasks/c026/questions.md).
Ограничение legacy bag throw отдельно записано в SV-IMP-055.
При исходной подготовке код и тесты не менялись, runtime/приёмка не заявлялись;
canonical allocation, prerequisites и statuses сохранены.

Позднее 2026-12-11 C026 реализован агентами после предварительной проработки
интерфейсов. [Evidence](sv-c026-evidence.md) фиксирует Linux build/core PASS,
actual local-server r4 normal/software/wide и r5 roguelike/OpenGL/small
(по 80 native шагов), обе ветви реального Fire `no_defense_sfx` consumer,
отсутствие source/object/resource drift и cleanup. Финальные независимые
Standards/Spec reviews — без замечаний. [Реестр 11/45](tasks/c026/implementation-evidence.json)
сохраняет scoped границы: Steal проверен на отказе, успешный transfer не
наблюдался; полный C053/C055 и Windows отдельно. Задачи 001–006 реализованы
и проверены в этом объёме.

2026-12-25 пользователь [принял C026 на Linux](sv-stage-c026-acceptance.md).
После ручных проверок ускорены анимации и выбор цели мышью для Fire и Throw.
Команды Open Mind и Cloak размещены в конце списка Abilities.

2026-12-30 пользователь [принял C027 на Linux](sv-stage-c027-acceptance.md).
[Задачи 001–013](tasks/c027/README.md) охватывают обычные магазины, дом,
музей и отдельное отображение банковского остатка в гильдии (C012-DA-07).
[Отчёт](sv-c027-evidence.md) сохраняет объём проверок на локальном сервере.

## Найденные доработки принятых этапов

Решение пользователя2026-11-21: в уже принятые этапы новые работы не добавляются.
Пропуск, найденный во время текущего этапа, оформляется задачей текущего этапа;
canonical ownership/IDs и состоявшаяся приёмка прежнего этапа сохраняются.
Будущим этапам назначаются их собственные функции и проверки подключения,
без откладывания уже найденного текущего дефекта. Для текущего C015 graphics
compatibility fix — [010](tasks/c015/SV-C015-010-graphics-version-compatibility.md),
а не новая работа C011.

## Дополнительный presentation этап B2

По запросу пользователя от 2026-10-28 между принятым B и C001 запланирован
[B2 — native startup UI по веб-макету](sv-stage-b2-spec.md),
[implementation tickets](tasks/stage-b2/README.md). Это перенос visual/layout
существующих B screens с нулём новых capability IDs; отдельной строкой
canonical stage catalog он не становится. Таблица C001–C064, порядок и counts
ниже сохраняются. B accepted и снятые проверки B не переоткрываются.
B2 принят пользователем 2026-10-30: [решение](sv-stage-b2-acceptance.md).

## Последовательность

| Этап | Блок | Outcomes | Scope |
|---:|---|---:|---|
| A | `baseline` | 8 | Frozen synthetic foundation |
| B | `baseline` | 54 | Frozen pregame baseline |
| C001 | `platform` | 1 | Запуск установленного клиента |
| C002 | `settings` | 6 | Bootstrap settings data без UI |
| C003 | `files` | 10 | Core resources и persistence |
| C004 | `preferences` | 3 | Preference loading без macro precedence |
| C005 | `input` | 3 | Keymap, quantity, raw key |
| C006 | `fonts` | 11 | Text/map fonts и fallback |
| C007 | `rendering` | 15 | Визуальный игровой rendering |
| C008 | `network` | 6 | Оставшиеся network controls |
| C009 | `lua` | 1 | Startup Lua reload |
| C010 | `transfer` | 5 | Server file transfer |
| C011 | `session` | 5 | Session preparation |
| C012 | `status` | 27 | Live HUD/status |
| C013 | `world` | 1 | Основная live-карта (`world.read-map`) |
| C014 | `session` | 4 | Live session lifecycle |
| C015 | `map` | 7 | Overview/locate карта |
| C016 | `messages` | 9 | Live и historical messages |
| C017 | `request` | 9 | Server requests |
| C018 | `target` | 8 | Targeting и inspection |
| C019 | `direction` | 6 | Direction selection |
| C020 | `world` | 19 | World movement и interaction |
| C021 | `items` | 23 | Inventory data и item-selection surfaces |
| C022 | `items` | 45 | Ordinary item actions |
| C023 | `skills` | 6 | Skills и abilities |
| C024 | `spells` | 34 | Spells и special abilities |
| C025 | `items` | 6 | Spell-dependent item actions |
| C026 | `combat` | 11 | Combat actions |
| C027 | `store` | 28 | Ordinary stores без `store.service` |
| C028 | `chat` | 6 | Chat |
| C029 | `exports` | 2 | Data export |
| C030 | `information` | 43 | Information surfaces |
| C031 | `documents` | 21 | Documents |
| C032 | `session` | 8 | End-of-session flows |
| C033 | `housing` | 11 | Housing |
| C034 | `special-store` | 12 | Special-store presentation |
| C035 | `server-flow` | 15 | Server-driven gameplay flows |
| C036 | `store` | 1 | `store.service` |
| C037 | `credentials` | 1 | Credential update |
| C038 | `account` | 4 | Account management |
| C039 | `character` | 5 | Character ordering |
| C040 | `birth` | 2 | Birth DNA persistence |
| C041 | `admin` | 46 | Administration |
| C042 | `clipboard` | 4 | Clipboard |
| C043 | `social` | 23 | Party, guild и hostility |
| C044 | `settings` | 22 | [Продуктовый Settings и замена временной вкладки](tasks/c044/README.md) |
| C045 | `options` | 32 | Input, messages и alert options |
| C046 | `options` | 35 | HUD, lighting и visibility options |
| C047 | `options` | 44 | Map identity, animation, movement и targeting options |
| C048 | `options` | 41 | Item handling и session options |
| C049 | `options` | 32 | Audio и client-integration options |
| C050 | `alerts` | 5 | Game alerts |
| C051 | `imports` | 8 | Legacy import |
| C052 | `preferences` | 1 | Macro preference precedence |
| C053 | `input` | 3 | Macro input runtime |
| C054 | `macros` | 35 | Macro management |
| C055 | `audio` | 25 | Audio |
| C056 | `configuration` | 34 | Editable client configuration в [продуктовом Settings C044](tasks/c044/SV-C044-006-product-widget-settings.md) |
| C057 | `platform` | 5 | Optional platform capabilities |
| C058 | `lua` | 1 | Local Lua execution |
| C059 | `files` | 1 | Shared INS files |
| C060 | `os` | 2 | OS integration |
| C061 | `screenshots` | 3 | Screenshots |
| C062 | `guide` | 14 | Guide core без bookmarks |
| C063 | `files` | 2 | Guide bookmark persistence |
| C064 | `guide` | 3 | Guide bookmark actions |
| **C001–C064** | **46 namespaces** | **861** | Активные outcomes прежних C–G |

C013: [спецификация основной live-карты](sv-stage-c013-spec.md),
[план задач 001–005](tasks/c013/README.md),
[точный planning snapshot 1 outcome / 3 obligations](tasks/c013/coverage.json).
План подготовлен 2026-11-13. Реализация и scoped Linux core/native/actual peer
checks + HTML comparison выполнены17.11: [evidence](sv-c013-evidence.md).
C013 принят пользователем17.11 в scoped Linux core/native границах:
[решение](sv-stage-c013-acceptance.md). Canonical registration отдельно;
self-highlight отложен по решению пользователя, late branches сохраняют владельцев.

C001: [спецификация запуска установленного клиента](sv-stage-c001-spec.md),
[задачи и ownership](tasks/c001/README.md). План подготовлен 2026-10-31;
реализация и [техническое Linux evidence](sv-c001-evidence.md) выполнены
2026-11-04; [C001 принят пользователем](sv-stage-c001-acceptance.md) в тот же день.
Canonical registry status
сохраняется pending до отдельной регистрации evidence.

C002: [спецификация bootstrap настроек](sv-stage-c002-spec.md),
[задачи и ownership](tasks/c002/README.md). План подготовлен 2026-11-05;
реализация и [Linux evidence](sv-c002-evidence.md) выполнены в тот же день.
Initial audio и CLI boundary разрешены; исправленный birth fixture прошёл
`waiting/partial/ack` 2026-11-07. [C002 принят пользователем](sv-stage-c002-acceptance.md)
2026-11-07, включая задачи 001–004. Canonical registry status сохраняется pending
до отдельной native-runtime registration.

C003: [спецификация файловой основы](sv-stage-c003-spec.md),
[задачи и ownership](tasks/c003/README.md). План 2026-11-07; решением пользователя
2026-11-09 утверждены core и текущие production consumers, без расширения границ
поздних этапов. Обязательства интеграции перенесены непосредственно в документы
владельцев ниже: они самостоятельны и не требуют общего verification списка.
Current core реализован и проверен на Linux: [evidence](sv-c003-evidence.md),
[C003 принят пользователем](sv-stage-c003-acceptance.md) 2026-11-09, включая
задачи 001–006, без ожидания late flows. Поздние integrations/исправления
выполняются в соответствующих этапах и не переоткрывают C003 автоматически; allocation,
obligations и registry статусы сохранены.

| Этап | Документ планирования интеграции с C003 | Обязательство |
|---|---|---|
| C006 | [План C006](tasks/c006/README.md) | FI-01: effective map font и reporting |
| C007 | [План C007](tasks/c007/README.md) | FI-02: effective graphics и reporting |
| C014 | [План C014](tasks/c014/README.md) | FI-06: quit/relog parent и independent input-history save |
| C016 | [План C016](tasks/c016/README.md) | Live/recall/important, FI-03 notes/clone, preference messages и C012 notifications |
| C028 | [План C028](tasks/c028/README.md) | FI-04: accepted chat input и account history |
| C029 | [План C029](tasks/c029/README.md) | FI-05/06: реальные exports и exit-log child |
| C032 | [План C032](tasks/c032/README.md) | FI-07: final-review/tomb callers |
| C061 | [План C061](tasks/c061/README.md) | FI-08: screenshot producer и safe publication |

Таблица перечисляет целевые C003 integration/evidence obligations. C006 теперь
имеет полный план ниже; остальные ссылки остаются целевыми дополнениями, пока
их собственный документ не заявит полный scope. При разработке своего этапа читать его
документ и относящиеся tickets; прежний verification список сохраняет только
историческую навигацию. Canonical порядок и prerequisite PASS не изменены.

C004: [спецификация preference loading](sv-stage-c004-spec.md),
[задачи и порядок реализации](tasks/c004/README.md),
[сверка baseline и текущих SV callers](tasks/c004/source-contract.md).
План подготовлен 2026-11-09 по анализу трёх агентов: ровно три outcomes и девять
obligations сохранены в planning snapshot. Предлагается единый SV-local PRF owner
поверх C002/C003; normal load effects/includes и startup order сохраняются.
Current core реализован и проверен на Linux 2026-11-09: [evidence](sv-c004-evidence.md),
[решение и техническая сверка](sv-stage-c004-acceptance.md). Следующим решением
2026-11-09 пользователь завершил и принял C004/001–004 сейчас, поручив перенести
оставшиеся доработки и проверки в [планы следующих этапов](tasks/c004/README.md#самостоятельные-обязательства-следующих-этапов):
C005/C006/C007/C011/C014/C016/C044–C055. Работа обязательна своим owners,
не блокирует и не переоткрывает C004 автоматически; возврат evidence в C004
служит трассировке и не является gate его завершения. Поздние этапы не приняты,
реальные flows не получают PASS по parser/queue evidence. Canonical allocation,
prerequisites и registry statuses не меняются.
Пользователь затем явно подтвердил приёмку C004: «этот этап считаем принятым».

C005: [спецификация базового игрового ввода](sv-stage-c005-spec.md),
[задачи и порядок реализации](tasks/c005/README.md),
[точный planning snapshot](tasks/c005/coverage.json). План подготовлен анализом
трёх агентов 2026-11-09: keymap, quantity и raw-key, ровно три outcomes и девять
obligations. Задачи 001–003 реализуют production primitives, 004 собирает минимальное
Linux evidence. Прежнее C004 keymap addendum включено в полный план; C004 остаётся
accepted, поздние session/macro/action callers сохраняют своих владельцев.
Core C005 и задачи 001–004 реализованы и проверены на Linux в тот же день:
[evidence](sv-c005-evidence.md). [C005 и задачи 001–004 приняты пользователем](sv-stage-c005-acceptance.md)
2026-11-09. Canonical runtime registration остаётся отдельным workflow;
canonical JSON не изменён.

C006: [спецификация шрифтов и подготовки ресурсов](sv-stage-c006-spec.md),
[задачи и порядок реализации](tasks/c006/README.md),
[source contract](tasks/c006/source-contract.md),
[точный planning snapshot](tasks/c006/coverage.json). Полный план подготовлен
анализом трёх агентов 2026-11-09: 11 outcomes, 34 obligations, задачи 001–007.
Existing map resource/preference obligations 001/002 сохранены; добавлены PCF/TTF
loaders, independent selection/preview/Save, startup/live policy, resource
filters/outline/tile-fallback и asset validation. C006 доказывает собственный
production rendering/resource результат, C007 завершает полную игровую композицию
и coupled graphics lifecycle. Linux core реализован агентами и интегрирован 2026-11-09:
[evidence](sv-c006-evidence.md), production font/resource editor на F6. Build,
пять focused ASan/UBSan core checks, existing login parser и native software
startup прошли; 51 fonts и 6 sheets проверены. [C006 и задачи 001–007 приняты
пользователем](sv-stage-c006-acceptance.md) 2026-11-09 с известными ограничениями
TTF ASCII profile и временного F6 UI. Продуктовая замена — C044. Canonical registry
не изменён; backend/profile limits и поздние flows отмечены в evidence.

C007: [спецификация игрового rendering](sv-stage-c007-spec.md),
[задачи и порядок](tasks/c007/README.md),
[source contract](tasks/c007/source-contract.md),
[точный planning snapshot](tasks/c007/coverage.json). Полный план подготовлен
анализом трёх агентов 2026-11-09: 15 outcomes, 45 obligations, задачи 001–007.
Сохранены C003/FI-02 и C004 graphics preference integrations 001/002; добавлены
semantic composition, palette/lighting/animation, geometry/indicators и
weather/effects/raw-picture owners. Текущий C006 bootstrap переиспользуется.
Полный map ingress и позднее packet-derived evidence остаются C013; weather
production decoder входит в C007. Linux core реализован агентами и подключён к
native resource consumer; build, focused ASan/UBSan, editor/login и bounded native
smoke прошли: [evidence и ограничения](sv-c007-evidence.md). [C007 и задачи
001–007 приняты пользователем](sv-stage-c007-acceptance.md) 2026-11-09 в представленных
границах Linux core; live карта остаётся C013. Непроверенные hardware/submission
условия и поздние flows сохраняются; canonical registry не изменён.

C008: [спецификация network controls](sv-stage-c008-spec.md),
[задачи и порядок](tasks/c008/README.md),
[source contract](tasks/c008/source-contract.md),
[точный planning snapshot](tasks/c008/coverage.json). План подготовлен анализом
трёх агентов 2026-11-09: 6 outcomes и 18 obligations. Core реализован агентами и
проверен на Linux: [evidence](sv-c008-evidence.md). Atomic recovery/diagnostic,
actual draw/SDL present, pause freshness, bounded flush pacing и ordered
confirmation проверены через production core. [C008 и задачи 001–004 приняты
пользователем](sv-stage-c008-acceptance.md) в текущих границах core 2026-11-09.
Оставшаяся обязательная работа закреплена в
[C011-002](tasks/c011/SV-C011-002-network-control-preparation.md),
[C013-001](tasks/c013/SV-C013-001-network-control-live-map.md),
[C014-003](tasks/c014/SV-C014-003-network-control-lifecycle.md) и
[C053-001](tasks/c053/SV-C053-001-preference-runtime.md): actual live preparation,
map ingress/submission, lifecycle/deferred callers и macro waits. Она не блокирует
и не переоткрывает C008 автоматически; непроверенные flows не получают PASS.
Canonical allocation и pending runtime statuses сохранены.

C009: [спецификация startup Lua reload](sv-stage-c009-spec.md),
[задачи и ownership](tasks/c009/README.md),
[source contract](tasks/c009/source-contract.md),
[точный planning snapshot](tasks/c009/coverage.json). План подготовлен анализом
трёх агентов 2026-11-10: один outcome и три obligations, задачи 001–003.
Настоящий Lua runtime, overlay, reload lifecycle, Guide metadata и audio restart
warning; wire/file publication остаётся C010, actual preparation — C011.
Пользователь 2026-11-10 выбрал сохранение baseline: reload после последнего END
выполняется и при ошибке сохранения, с отдельными transfer/reload results.
Решение закреплено в source contract. Production core и задачи 001–003
реализованы агентами и проверены на Linux 2026-11-10:
[evidence](sv-c009-evidence.md). Build, одна focused ASan/UBSan проверка и bounded
native early startup прошли. Actual C010/C011/C014 consumers остаются своим
этапам. [C009 и задачи 001–003 приняты пользователем](sv-stage-c009-acceptance.md)
в текущих границах Linux core 2026-11-10. Оставшиеся обязательные работы закреплены
в [C010-001](tasks/c010/SV-C010-001-lua-reload-integration.md),
[C011-003](tasks/c011/SV-C011-003-lua-startup-preparation.md) и
[C014-004](tasks/c014/SV-C014-004-lua-runtime-lifecycle.md), не блокируют и не
переоткрывают C009 автоматически. Pending flows не получают PASS;
canonical runtime registration остаётся отдельным workflow.

C010: [полный план и задачи](tasks/c010/README.md),
[baseline и границы переноса](tasks/c010/source-contract.md).
Пять transfer outcomes, включая upload core и интеграцию принятого Lua owner C009,
реализованы в текущем Linux startup/core 2026-11-10. Production build и связанная
core-проверка прошли: [evidence и disposition 20 obligations](sv-c010-evidence.md).
Пользователь [принял C010 и задачи 001–006](sv-stage-c010-acceptance.md)
2026-11-11 в проверенных границах Linux startup/core. Pending faults и
C011/C014/C041 consumers не получают PASS; canonical allocation/statuses сохраняются.

C011: [полный план и задачи 001–006](tasks/c011/README.md),
[baseline/source contract](tasks/c011/source-contract.md),
[planning snapshot пяти outcomes / 18 obligations](tasks/c011/coverage.json).
Реализован и проверен Linux preparation/core 2026-11-11: profile/resources,
controls/handoff contract, startup readiness/failure, accepted identity/prefix и
redraw. [Evidence всех 18 obligations](sv-c011-evidence.md): 11 native core
cases, production build и isolated actual-server startup/visual check прошли.
Оставшиеся собственные проверки C011 закрыты, найденные дефекты исправлены.
[C011 принят пользователем](sv-stage-c011-acceptance.md) 2026-11-11, включая задачи
001–006 в проверенных границах preparation/core. Actual live adoption остаётся
C014, canonical allocation и pending runtime statuses сохранены.


C012: [спецификация live HUD/status](sv-stage-c012-spec.md),
[план и задачи 001–007](tasks/c012/README.md),
[production/source contract](tasks/c012/source-contract.md) и
[planning snapshot 27 outcomes / 81 obligations](tasks/c012/coverage.json).
Реализован и проверен тремя агентами и оркестратором 2026-11-11 в границах
Linux status core/native HUD; [evidence 81 obligations](sv-c012-evidence.md).
Core задач 001–005 проверен. После замечания пользователя native UX 006 переработан; повторный structural/semantic review 007 и standalone Linux X11 проверки прошли. Иконки и оформление затем доведены по текущим HTML/CSS/SVG; независимый appearance review прошёл. Пользовательская приёмка pending.
C013/C014/late recipients и canonical runtime statuses сохраняются.



C014: [полный план и задачи 001–011](tasks/c014/README.md),
[baseline и текущий production-путь](tasks/c014/source-contract.md),
[planning snapshot 4 outcomes / 12 obligations](tasks/c014/coverage.json).
План подготовлен тремя агентами 2026-11-17: enter-game, reconnect,
portal-relogin и quit. Existing 001–004 сохраняют обязательные интеграции;
005 уже имеет scoped first native-map activation evidence, не полный lifecycle.
Новые 006–009 покрывают четыре outcomes, 010 — C012-DA-01/06,
011 — минимальное Linux evidence. Placement self AFK/extra/Probability Travel
согласован пользователем 2026-11-20 по варианту A прототипа (задача 010);
production placements и scoped Linux lifecycle/visual проверены в
[итоговом evidence C014](sv-c014-evidence.md).
[Обязательная сверка C014 с макетом](tasks/c014/visual-acceptance.md)
закреплена в 006–011: реальные пары, final build, visual review и closure findings.
C014 и задачи001–011 **приняты пользователем2026-11-20**: Linux core/native,
visual evidence и проверенный вход Thistle/Vortex на EU. [Решение о приёмке](sv-stage-c014-acceptance.md)
сохраняет пределы evidence; полные macro/export/final-review consumers остаются
своим поздним этапам. Canonical JSON/allocation/prerequisites и runtime
registration не повышаются автоматически.


## Текущая приёмка платформ

Правило [Linux-only проверок](agents/platform-validation.md) применяется к каждой
строке A/B/C001–C064 и ко всем последующим implementation tickets этих slices.
Windows-specific outcomes сохраняют IDs и allocation, но их Windows-сборка и
проверка отложены; они не являются текущим prerequisite/gate для Linux slices.
Windows-only проверочная работа остаётся отложенной, а не принимается без evidence.

## Правила slices

1. Prerequisite другого блока принимается раньше, а не включается скрыто в scope.
2. Повтор namespace продолжает production-путь предыдущего slice.
3. Перенос меняет порядок acceptance, но не behavior description, implementation,
   evidence status или evidence obligations.
4. Сумма C001–C064 составляет 861 активный outcome. Каждый активный C–G
   outcome назначается один раз. Каждый Cnnn владеет не более чем 50
   outcomes. Замороженный B54 является явным исключением. A/B rows
   сохраняются semantic deep-equal.
5. `stageCatalogSha256` ledger связывает schema v3 с exact bytes каталога.

## Late-block policy

После core gameplay намеренно расположены social/party, UI настроек, game options,
alerts, import, macro runtime/management, audio, editable configuration, optional
platform/Lua/INS, OS integration, screenshots и Guide. Ранние settings, files и
preferences только загружают необходимые данные. Визуальная погода относится к
rendering, звуковая — к позднему audio.

## Prerequisite metadata corrections

При reallocation удаляются только hard-dependency edges, которые ошибочно делают
optional invocation/integration prerequisite самого пользовательского outcome:

- из `session.load-profile-input` удаляются `input.macro-*`, `macros.load`,
  `preferences.macro-precedence` и `items.autoinscribe-on-update`; обязательные
  profile/settings/input data остаются;
- `input.macro-match` удаляется из ordinary action outcomes, но сохраняется у
  `macros.*` и внутри C053; `macro-wait/xwait` явно требуют `macro-match`, тогда
  как macro invocation обычного action является альтернативным binding;
- `rendering.weather` больше не зависит от `audio.weather`: оба являются
  независимыми consumers semantic weather state;
- `world.walk/run/open` не зависят от downstream store surface, а
  `world.stay/stay-one` — от downstream pickup interaction;
- `store.service` не зависит от `screenshots.capture`;
- `chat.send/history` не зависят от optional `clipboard.paste`;
- core font select/filter outcomes не зависят от поздней settings transaction UI;
- credential update C037 предшествует account password management C038.

Полный детерминированный список удалённых edges печатает
[`tools/reallocate_functional_stages.py`](../tools/reallocate_functional_stages.py).
Script также проверяет counts каталога, один block на post-B stage, A/B equality и
общие суммы. Stage-order validator дополнительно проверяет, что каждый оставшийся
prerequisite находится в том же или более раннем этапе.

`capability.map.*` означает overview/locate. Основная игровая карта —
`capability.world.read-map`, поэтому она отдельно принята в C013.


C012 appearance recheck2026-11-11: после сверки только с текущими HTML/CSS/JS/SVG общий appearance PASS отозван. Задачи006/007 повторно открыты: dynamic widths, condition colours, IDLE→Resting mapping и icon downscale/filter path. Core evidence сохраняется в прежних границах; подробности — в последних разделах C012 spec/tasks/evidence.


C012 R1–R4 correction2026-11-11: задачи006/007 скорректированы до реализации, найденные width/state/palette/raster defects исправлены. Frozen source проверен existing Linux core runner, production icon gallery, matched offscreen scenarios и двумя текущими X11 native runs; independent review новых findings не оставил. Ранние X11 timeout attempts сохранены в evidence. Пользовательская приёмка и canonical statuses pending.


C012 browser visual correction2026-11-12:006/007 скорректированы до реализации и проверены по реальным локальным HTML/SV normal+Character primary парам1932×1208. Исправлены card/Ping rhythm, оформление, Character widget/primary/backdrop/scroll/input; small label clipping найден и устранён. Frozen Linux build/core и четыре bounded runs PASS, независимый review применимой C012 части новых блокирующих findings не оставил. CascadiaMono UI согласован, deferred surfaces/demo data не имитируются; пользовательская приёмка/canonical runtime statuses pending. Снимки/команды/исключения — последний раздел `docs/sv-c012-evidence.md`.


Final C012 widget-header correction2026-11-12: root обнаружил после первого review отдельное расхождение header правого widget; восстановлены две HTML секции `PROFILE / SKILLS` + `RESISTS`, primary сохраняет три. Новый frozen source повторно проверен build/core, четырьмя native кадрами и независимым visual review; прежний snapshot сохранён, приёмка пользователя pending.


C012 Character reopened2026-11-12: пользователь принял общее окно, но не Character. Новые реальные HTML/SV tab-аудиты выявили инертные SKILLS / RESISTS / DUMP и незакрытые Profile findings; прежний общий Character appearance PASS отозван.006/007 переведены вCharacter correction open, [план](../.scratch/sv-c012/browser-visual/tabs-audit-2026-11-12/correction-plan.md) сохраняет27/81, Linux core evidence и отдельные C030 requirements. В этом проходе production не менялся; полный Character ещё не принят.


## C012 Character — итог адресной корректировки 2026-11-12

Freeze5 исправляет реальные вкладки, их композицию/геометрию, связанный виджет и оформление. [Текущее evidence](sv-c012-evidence.md) содержит парные снимки и результаты ввода. Пользователь отклонил дополнительный StatusDetails: он удалён, нового маршрута не добавлено. Unknown RESISTS/disabled DUMP одобрены. Wide visual/input review и Linux build/core прошли; пользовательская приёмка не заявлена. После удаления списка самостоятельный видимый вывод study/AFK/extra/martyr/audio-idle и ряда supplemental values остаётся открытым; backendPASS не закрывает эти UI gaps. Canonical allocation/статусы не изменены.


## C012 — отложенная приёмка интерфейса, 2026-11-13

По решению пользователя интерфейс в C012 больше не дорабатывается. [Реестр C012-DA-01–10](tasks/c012/deferred-acceptance.md) и обратные ссылки принимающих этапов закрепляют: live HUD/согласованные placements статусов при C014; Character/small/resize при C030; settings layout при C044, option forms при C046; Study совместно с C023 после semantic решения; bank при C027; warnings C050, messages C016, idle audio C055. Полные RESISTS C030 и export C029 остаются их собственными возможностями.

Перенесены приёмки, не canonical ownership или вся реализация C012. Allocation27/81, prerequisites и runtime statuses сохранены; PASS не заявлен. C012 сохраняет финальный минимальный focused core check текущего implementation candidate, semantic Study/stat-index решения, сохранность/доставку данных и событий и disposition обязательств. Техническая часть не ждёт отложенной визуальной приёмки. Последние existing-slots freeze3 изменения уже внесены; окончательные core и affected visual проверки остановлены и не возобновляются этой правкой документов. Предыдущие C012 visual gates выше относятся к истории; новых блоков Character не добавлять.


## C012: закрытие технической части — 2026-11-13

Невизуальный остаток C012 закрыт: финальные existing Linux build/status core checks, documented Study/stat-index semantics, data/event boundary и [81 scoped dispositions](tasks/c012/final-disposition.md). Интерфейсные приёмки остаются в [DA-01–10](tasks/c012/deferred-acceptance.md) у согласованных consumers; ожидание этих проверок не блокирует техническое завершение C012. Full canonical runtime PASS/registration и пользовательская приёмка интерфейса не заявлены. Canonical IDs/allocation/prerequisites/statuses не менялись.


## C012 принят — 2026-11-13

Пользователь подтвердил этап в проверенных границах Linux status/core. [Решение о приёмке](sv-stage-c012-acceptance.md), [итог 27/81](tasks/c012/final-disposition.md). Задачи001–007 приняты; [отложенные приёмки C012-DA-01–10](tasks/c012/deferred-acceptance.md) остаются открытыми у принимающих этапов. Canonical allocation/runtime statuses не меняются.
