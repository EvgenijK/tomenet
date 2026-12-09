# SV-C023-005 — Native Skills/Abilities и признак Study

Статус: принят пользователем в проверенных границах Linux, 2026-12-09.
Labels: enhancement

Зависимости —001–004. Показывает все6 возможностей C023;
совместная приёмка C012-DA-05 сохраняет ownership C012.
[Контракт](source-contract.md#native-ui-и-study) · [Решения](questions.md)

1. Подключить Skills по G и существующим входам мышью, Abilities по m.
   Взять композицию актуальных Skills/Abilities из
   `/home/svechnik/Projects/github_site/tomenet_interface/`: дерево/колонки,
   detail, prompts, footer и список abilities. Все новые controls/scroll/
   focus/hit testing используют UI-kit; стили и layout — JSON-конфиг,
   C владеет данными и вводом. Не воспроизводить `Term` surface.
2. Отобразить настоящие values/mod/points/flags, смысловые состояния
   hidden/dummy/unavailable/max/automatic и selection. Train вызывает003,
   раскрытие/поиск —002, ability choice —004. Соблюсти keymap/normal и
   roguelike пути, не пропускать gameplay под primary surface. Mouse,
   keyboard и повторные обновления вызывают одну игровую семантику.
3. Решение Q2: в detail показать server description и достоверные
   value/mod/max flags; RELATED SKILLS скрыть без авторитетных данных.
   Не переносить synthetic relations, demo points/values и optimistic
   train/auto values JS. Guide navigation C041 остаётся отдельной интеграцией.
4. Решение Q1: показать Study availability **на кнопке Skills/G и в окне
   Skills**, отдельно от числа skill points. Availability берётся как
   nonzero из уже сохранённого source byte C012. Не менять его значение
   или protocol ownership; не добавлять новый Character block. Проверить
   переходы0→nonzero→0, позднее обновление и повторное открытие.
5. Решение Q3: пока C024 не подключён, после валидного выбора сообщать
   о недоступности выполнения и оставаться в Abilities. Не показывать
   успешное применение или fake child/toggle. Удержать выбранную identity
   для будущего caller, с проверкой поколения/актуальности.
6. Проверить доступность controls и длинных строк при wide/small/resize,
   scroll/focus, возврат из search/name prompts и close/disconnect.
   Серверный request сохраняет свой приоритет и родителя. Оформление
   сверить с актуальным reference в затронутых сценариях Linux.

Сохранение Study data уже принято технически в C012. Здесь принимается
видимый результат; после проверки добавить evidence обратной ссылкой в
реестр C012, не менять его прошлую приёмку и не заявлять PASS заранее.

## Результат реализации

Реализация SV подключена к production-пути. Scoped core и два финальных
прогона на локальном сервере Linux прошли; [проверенные сценарии и границы](SV-C023-006-evidence.md#результаты-проверок--2026-12-08).
Пользовательская приёмка отдельно, полный PASS всех условий canonical
обязательств не заявлен.

2026-12-09 — Прямое уточнение пользователя имеет приоритет над двухстрочной
карточкой макета: в Abilities оставлены только буквенная метка и название
способности, height30px. Navigation/held navigation и корректный Enter после
мыши проверены через production UI/SDL на локальном сервере. [Результаты](../../../.scratch/sv-c023/abilities-navigation-fix/README.md).

2026-12-09 — [Принято пользователем вместе с C023](../../sv-stage-c023-acceptance.md).
Исторические pending observations выше сохраняют дату и границы;
непроверенные автоматические сценарии не объявляются PASS.
