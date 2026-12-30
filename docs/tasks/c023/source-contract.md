# C023 — Сверка с legacy и текущим SV

Дата: 2026-12-08. Три агента независимо проверили canonical scope,
production-путь legacy и состояние SV в ревизии `e2f830e2a`.
Этот документ фиксирует source contract; результаты реализации и runtime
проверок находятся в [006](SV-C023-006-evidence.md). Реестр: 6 возможностей / 22
обязательства; точная копия исходных записей находится в [coverage.json](coverage.json).

## Получение данных

| Пакет | Данные и обязательная семантика |
|---|---|
| `SKILL_INIT` (154) | Индекс, father, order, action mkey, static flags u32, tval, name/desc/action_desc. Три строки `%S` ограничены `MSG_LEN`; не усекать пакет с потерей границы следующего. |
| `SKILL_MOD` (65, входящий) | Индекс, value, mod, dev, dynamic flags и актуальный mkey. Сервер `>4.4.4.1.0.0`: body21; старее/равно: body28 с hidden/dummy как отдельными int. Размеры без type byte. Static metadata flags и dynamic flags не объединять с потерей исходных данных. |
| `SKILL_PTS` (160) | Signed i32 нераспределённых skill points. Это источник очков для дерева. |
| `SKILLS` (57) | 12 signed shorts сводных боевых/служебных показателей, не дерево. Сохранить packed blows и infra; infra начиная с `4.7.3.1` содержит low6 value, boosted bit7, maxed bit6. Полный Character consumer остаётся C030. |

[Legacy INIT/PTS/MOD](../../../src/client/nclient.c#L2996),
[SKILLS](../../../src/client/nclient.c#L6150).
Для сервера `>4.4.6.2.0.0` dev=-1 означает сохранить раскрытие; 0/1 меняют
его. Старые ветви должны повторять правила receiver. Не добавлять в SV
decode старые server→client форматы, выбранные в серверном sender по версии
**клиента**, как будто это дополнительные ветви по версии сервера.

До реализации C023 в SV работали [temporary_receive_stub](../../../src/client/sv/protocol/protocol.c#L240)
и `SV_CHANGE_NOOP` для этих четырёх типов; framing находится в
[startup-prefix.c](../../../src/client/sv/protocol/startup-prefix.c#L104).
001 заменил их полноценными изменениями модели. Startup prefix и live
stream должны применять одинаковые frames в исходном порядке.
Декодировать пакет целиком до публикации; неполный пакет не меняет модель.
Сохранять bounds индексов, строк и иерархии, reset/revision/generation.
UI читает session presentation model, без legacy globals и `Term`.

## Дерево, навигация и раскрытие

[Построение дерева](../../../src/client/skills.c#L60): root father=-1,
порядок `order`, HIDDEN скрыт. `hide_unusable_skills` скрывает полностью
непригодную ветвь с учётом активных потомков. DUMMY остаётся структурным
узлом. Значения fixed-point (`SKILL_STEP=1000`), обычный максимум 50000;
специальные caps/automatic выводятся из реальных flags, а не demo данных.

[Вход G](../../../src/client/c-cmd.c#L369),
[legacy interaction](../../../src/client/skills.c#L288):

- 2/8, j/k перемещают с остановкой на первом/последнем элементе;
  Home/g/7 и End/G/1 — границы. По уточнению пользователя от2026-12-09
  циклический переход legacy в SV заменён остановкой на краю списка.
  Удержание Up/Down,2/8,j/k и KP2/KP8 повторяет навигацию после разрешения
  фактического binding; само перемещение не отправляет MOD/DEV.
  PageDown/n/space/3 и PageUp/p/b/9 используют legacy шаг
  `(число видимых строк + 3)/4`, а не полный экран.
- `#` — строка с 1, clamp по границам; отмена остаётся в дереве.
- `s`/`/` — case-insensitive substring по имени навыка, server order,
  без HIDDEN. Найденный узел и предки раскрываются через тот же production
  путь DEV. Отмена поиска не закрывает дерево. Search подавляет hybrid
  macros. Для E80 хранить минимум81 byte, сохранив80 payload bytes:
  [утверждённая байтовая политика](../../capabilities/session-policy.md#L76).
- Enter переключает dev выбранного узла, c/o сворачивают/раскрывают ветви.
  c сбрасывает cursor/scroll. Выделение хранить по skill ID и проверять при
  изменении видимых строк; не активировать другую строку по устаревшей позиции.
- Esc/Ctrl+Q возвращают игру. `?` вызывает Guide для навыка (rune child →
  Runecraft), `:` — чат, Ctrl+T — capture. Полные late consumers не входят
  в C023; реальные подключения и оставшиеся границы отражать в evidence.

`SKILL_DEV` = type + signed i32 index + byte dev, только серверу
**строго новее 4.4.8.2.0.0**; на старом сервере раскрытие локальное.
Для всего дерева sentinel index=-1. [Sender](../../../src/client/nclient.c#L8000),
[receiver](../../../src/server/nserver.c#L13849).
Legacy c/o повторяет одинаковый sentinel в цикле по видимым строкам и
локально меняет только их. Отдельная возможность оптимизации записана в
[списке улучшений](../../sv-improvements.md); C023 не требует общего
рефакторинга или бездоказательного изменения локальной семантики раскрытия.
При реализации зафиксировать поведение скрытых потомков и число отправок
через production-путь; canonical контракт требует sentinel, dev и cursor
semantics, но отдельно не предписывает число одинаковых пакетов.

## Повышение навыка

6/l/Right отправляет `SKILL_MOD` = type65 + signed i32 skill index.
[Вход](../../../src/client/skills.c#L479),
[sender](../../../src/client/nclient.c#L7993).
Legacy не списывает points и не увеличивает value локально. Сервер проверяет
очки, mod, level+2 и caps, обновляет связанные навыки либо возвращает отказ
с authoritative data. [Сервер](../../../src/server/skills.c#L913).
Кнопка Train использует ту же команду; demo optimistic train и автоматическое
вычисление значений из уровня не переносить. `/undoskills` — серверная slash
команда через чат, не локальный undo/reset дерева и не новая кнопка C023.

## Выбор и отмена способности

[Вход m](../../../src/client/c-cmd.c#L370),
[selector](../../../src/client/skills.c#L535): skill indices1..127,
`action_mkey != 0 && value > 999`, dedup по mkey с первым skill ID.
По20 на страницу с отображаемыми метками a..t; +/- без wrap. Для остальных
клавиш legacy вычисляет `start + tolower(key) - 'a'` и проверяет границы
всего списка, а не только текущей страницы. Поэтому при достаточном числе
способностей `u` на первой странице выбирает индекс20, а `[` на второй —
индекс14. SV сохраняет эту арифметику совместимости; описание меток a..t
не означает запрета остальных допустимых индексов. `*`, `?`, space
переключают список, начальное состояние `always_show_lists`.

Уточнение пользователя от2026-12-09 для native Abilities: Up/Down и2/8
перемещают выделение с остановкой на границах, включая удержание;
KP2/KP8 эквивалентны. Переход на противоположный край исключён.
Навигация следует страницей за выделением; +/- выделяют первый элемент
страницы. Enter однократно выбирает выделенную способность. Навигация не
создаёт choice/packet; повтор Enter и букв не делает выбор. j/k остаются
буквенными индексами, не навигацией. Это дополнение native UI к baseline;
прочая арифметика букв, @, list toggle и серверная семантика сохранены.
По тому же уточнению карточка показывает только action_desc без подписи.

`@` принимает79 bytes игровой кодировки с начальным текстом `Cast a spell`,
сопоставляет точное case-sensitive `action_desc` или номер mkey по legacy
`atoi`. Lookup сканирует **все изученные skill IDs**, не только страницу
или дедуплицированный список: совпадение action_desc второго навыка с общим
mkey возвращает его собственный skill ID. Это отличается от substring
поиска имени навыка и от case-insensitive поиска в макете. Немедленный Enter
в named prompt сохраняет смысл начального текста.
Нет active skills → сообщение и cancel. Неправильная буква/имя в safe macro
прерывает выбор и flush; вручную или без safe macros — повтор выбора.
Проверять обе настройки через настоящий caller; C053 не снимает это
обязательство C023.

Обычный Esc владельца не равен ошибке safe macro. В уже поддержанной
ограниченной PRF-цепочке сохранить переход после закрытия Skills/Abilities
к следующему G/m с начальными Esc. Продолжение разрешено только к этим
владельцам; произвольный gameplay tail остаётся вне C023. Missing/invalid
safe choice, отмена named choice при safe macro и отсутствие доступных
abilities при safe macro прерывают очередь. После успешного выбора с
недоступным пока выполнением Q3 очередь также останавливается независимо
от safe_macros, чтобы оставшиеся байты не попали в gameplay.

Результат — явный selected/cancelled с skill ID, mkey и поколением сессии.
Сохранённый selected действителен при совпадении поколения и mkey,
наличии metadata/state выбранного ID и learned value>=1000. Live update
с потерей этих условий погашает результат до NONE и снимает chosen identity;
это не новый выбор и не пользовательский cancel. Обновление очков,
другого навыка или metadata с прежним mkey не погашает действительный выбор.
Named lookup сохраняет baseline identity, в том числе второй ID с общим
mkey и совпадение action_desc при mkey0. Будущий C024 consumer перед
использованием результата также проверяет его поколение и актуальность.
При отмене не отправлять активацию.
Обнаружено расхождение: отмена `@` в
[legacy](../../../src/client/skills.c#L624) возвращает FALSE/0, а
[caller](../../../src/client/skills.c#L1084) отсекает только -1 и зовёт
`do_activate_skill(0,-1)`. Generic branch может отправить mkey нулевой записи.
В SV выполнять явный canonical cancel; исправление legacy вынесено отдельно.

[Выполнение после выбора](../../../src/client/skills.c#L971) — C024:
generic activation, item/direction follow-ups, spell schools, mimic, traps,
runes, stances, techniques, breath и `Send_activate_skill`.
Селектор C023 не отправляет этот пакет и не заявляет успешное применение.
Временный UI до C024 согласован в [Q3](questions.md#q3--результат-выбора-до-c024):
сообщить о недоступности выполнения и остаться в Abilities.
C025 владеет item activate/Use/`PKT_SPELL`, полный arbitrary macro playback — C053.

## Native UI и Study

Актуальный reference:
`/home/svechnik/Projects/github_site/tomenet_interface/`: `index.html`,
`css/skills-window.css`, `css/abilities-window.css`,
`js/features/skills-window.js`, `js/features/abilities-window.js`.
Путь закреплён в [C014](../c014/visual-acceptance.md#L33).
Использовать Skills/Abilities composition и UI-kit; styles/layout —
`lib/xtra/sv/ui/widget-settings.json`, данные/поведение/ввод — C.
HTML не определяет eligibility, сетевую семантику и authoritative values.

Description, value/mod и специальные max/automatic flags доступны. Проценты
RELATED SKILLS из demo не передаются. Показывать выдуманные связи нельзя;
адаптация правой detail без RELATED согласована пользователем в Q2.
Полная Guide navigation принадлежит C041; server desc можно читать здесь.

Study уже хранится в C012 как unsigned source byte; availability=`byte!=0`.
Настоящие skill points приходят отдельным SKILL_PTS. Приёмка C012-DA-05
реализована и проверена в C023 (пользовательская приёмка отдельно),
protocol/model ownership C012 сохраняется; новых Character blocks
не добавлять. Placement Q1 согласован: кнопка Skills/G и окно Skills.
Исторический deferred контракт
сохранён в [README](README.md#отложенная-приёмка-c012).
