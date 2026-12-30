# SV-C023-004 — Выбор и отмена способности

Статус: принят пользователем в проверенных границах Linux, 2026-12-09.
Labels: enhancement

Возможности — `select-ability`, `cancel-ability`.
Зависимости —001, C005/C017 ввод.
[Контракт](source-contract.md#выбор-и-отмена-способности)

1. Построить список из реальных skills: mkey!=0, value>999, index order,
   dedup по mkey с первым skill ID. Не переносить builtin/demonstration
   rows из HTML. При live update повторно проверить выбранную identity.
   Сохранённый selected погасить до NONE при потере metadata/state,
   learned value, совпадения поколения или mkey; снять chosen identity
   без нового выбора/команды. Обновления других навыков и очков не
   погашают действительный выбор. Сохранить особенности named lookup
   duplicate-mkey ID и action_desc при mkey0; будущий consumer повторно
   проверяет актуальность перед использованием.
2. Сохранить страницы по20 с отображаемыми метками a..t, +/- без wrap,
   остановку Up/Down/2/8 на крайних элементах также при удержании
   (уточнение пользователя от2026-12-09),
   list toggle `*`/`?`/space и initial `always_show_lists`. Для остальных
   клавиш сохранить baseline `start + tolower(key) - 'a'` с проверкой
   границ полного списка: допустимый индекс может быть вне текущей
   страницы. Метки a..t описывают показ, а не новый фильтр ввода.
   `@` принимает
   79 payload bytes игровой кодировки с default `Cast a spell` и выбирает
   по exact case-sensitive action_desc или numeric mkey по baseline.
   Lookup идёт по всем изученным skill IDs, включая второй skill с общим
   mkey, не только по странице или дедуплицированному списку. Не подменять
   его поиском узла; немедленный Enter использует baseline default.
3. Результат — selected/cancelled, устойчивые skill ID/mkey и generation.
   Escape/отмена named choice не дают skill0 или packet. Нет активных
   навыков — сообщение и cancel. Неправильный ручной ввод повторяет выбор;
   missing/invalid safe macro делает abort/flush по caller policy.
4. Проверить обе настройки safe_macros на production caller, явно передать
   происхождение ввода/политику abort. Текущий SV macro executor ограничен;
   только необходимая интеграция skills в SV, без общего движка C053.
   Проверка policy helper или parser сама по себе не принимает caller.
   Недоступные произвольные macro chains фиксировать pending, не как PASS.
   Обычный Esc владельца сохраняет допустимый ограниченный переход к
   следующему G/m; сам по себе он не означает safe abort. Сохранять
   explicit abort при missing/invalid, named cancel и пустом списке по
   safe policy; произвольный gameplay tail не разрешать.
5. Передавать успешный результат через явную связь будущему caller C024.
   Сам selector не отправляет ACTIVATE_SKILL, не запускает Lua/spells,
   не показывает применение. До C024 UI по решению Q3 сообщает о
   недоступности выполнения и остаётся в Abilities. Macro continuation
   не должна утечь в gameplay после неподдержанного выполнения.
6. Закрытие, disconnect/abort и stale result освобождают interaction и
   восстанавливают действительного владельца/focus; сеть продолжает
   обслуживаться. Не расширять item selector до универсального selector.

Минимально проверить production-путь: learned threshold/dedup, выбор буквой
и @, отсутствие имени, safe on/off, cancel и generation. Полное выполнение
и его child prompts остаются C024; Use/предметная активация — C025.

## Результат реализации

Реализация SV подключена к production-пути. Scoped core и два финальных
прогона на локальном сервере Linux прошли; [проверенные сценарии и границы](SV-C023-006-evidence.md#результаты-проверок--2026-12-08).
Пользовательская приёмка отдельно, полный PASS всех условий canonical
обязательств не заявлен.

2026-12-09 — Исправлены находки финального review: ordinary owner Esc
сохраняет только ограниченное продолжение к G/m; explicit safe abort и
остановка после Q3 остаются. Live update инвалидирует устаревший selected
без нового sequence/packet; сохранены named duplicate ID и mkey0.
Формулировка букв уточнена по фактической арифметике legacy.
[Core RED→GREEN и локальный сервер](SV-C023-006-evidence.md#исправления-финального-review--2026-12-09).

2026-12-09 — По уточнению пользователя добавлены native Up/Down/2/8 и
удержание для перемещения выделения, Enter — для однократного выбора.
Страница и прокрутка следуют за выделением; letter/@/cancel и отсутствие
ACTIVATE сохранены. [Core RED→GREEN и локальные r61/r62](../../../.scratch/sv-c023/abilities-navigation-fix/README.md).

2026-12-09 — [Принято пользователем вместе с C023](../../sv-stage-c023-acceptance.md).
Исторические pending observations выше сохраняют дату и границы;
непроверенные автоматические сценарии не объявляются PASS.
