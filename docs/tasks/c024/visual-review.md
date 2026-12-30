# C024 — Native visual/input review

Актуальная переработка от2026-12-10: [Draw a Rune](rune-layout-navigation-evidence.md),
[новые production-кадры](../../../.scratch/sv-c024/ui-feedback-v4/README.md).
Предыдущая переработка: [Mimic, поиск и выбор книги](mimic-search-books-evidence.md).
Ниже сохранена история предыдущих сборок.


Дата:2026-12-09. Проверка production SV на Linux; пользовательская приёмка и
безусловный PASS всех137 canonical obligations этим документом не объявляются.
R8/r9 сохраняются как исторические проверки одной UI-сборки до последующих
исправлений form-macro consumer и server-flags gate. R7 хранит прежние
пропорции Spellbook. Актуальные финальные запуски — r10/r11.

## Источник и метод

Компоновка сверена с локальными CSS/JS UX prototype
`/home/svechnik/Projects/github_site/tomenet_interface/`: spellbook-window,
mimic-powers-window, combat-stances-window, melee/ranged-techniques-window,
runecraft-window, dragon-breath-window и item-based flows.
Это сравнение **исходников компоновки и фактических native кадров**. Browser
inventory CUA вернул пустой список; доступного browser reference rendering
не было. Поэтому browser/native пары и точное пиксельное совпадение не заявлены.

Native кадры получены расширением существующего actual-client driver на
реальном изолированном локальном сервере. Actor подаёт SDL gestures и читает
production model/wire; правила заклинаний и отрисовка не заменены тестовыми.
Запуски — Xvfb, dummy audio, без рабочего дисплея. PNG ниже — только смена
формата исходных BMP без изменения пикселей. Полные исходные BMP hashes,
build/source/resource hashes и отсутствие изменений во время запуска — в
соответствующих `command.json`/`build.json`.

## Финальная сборка: r10/r11

| Запуск | Режим | Результат |
|---|---|---|
| [r10](../../../.scratch/sv-c024/live/r10/command.json) / [лог](../../../.scratch/sv-c024/live/r10/client-stderr.log) | wide/software/normal, load_form_macros=on |104 этапа, exit0 |
| [r11](../../../.scratch/sv-c024/live/r11/command.json) / [лог](../../../.scratch/sv-c024/live/r11/client-stderr.log) | small/OpenGL/roguelike, load_form_macros=off |104 этапа, exit0 |

Общая production executable SHA-256:
`4c88b2a66ff659b8c5569602ae6566498c667356e2ac2ef4ffab28bdf8932548`;
observer `4c876bd56b581ef17f631cf2d3be9a6dddbac055cada4796954ece453bc89e51`;
UI JSON `f207501beab8e8e0b1159ca397de34982b5dd4112e1e9f35b7d1f0a273fa2e57`.
Source/resource dictionaries между запусками совпадают; drift отсутствует,
оба заканчиваются штатным fixture disconnect. Старые observer binaries и
источники r8/r9 сохранены отдельно; они не подтверждают более поздний loader.

В новых кадрах лично просмотрены source-pane22/46/32 и form/body→Player в
r10, Rune type и resized Browse1024×768 в r11. Компоновка, перенос описания,
поля, нижние действия и source navigation сохраняют исправления раннего review;
новых блокирующих layout/input findings не обнаружено. Другие surfaces
не изменялись, их предыдущий visual review остаётся с указанными границами.

**Form macros проверены через реальный current caller.** Fixture вызывает
настоящий do_mimic_change(126/0) и Send_various, actor нажимает физический `;`.
При on Born.prf/Born^Cave orc.prf переключают реальный ACTIVATE_SKILL stance
последовательностью **0→1→1→0→2→0**: повторный Various с тем же body после
изменения файла на диске не перечитывает его; Player восстанавливает base;
новый переход в форму загружает обновлённый файл. При off та же
последовательность body transitions оставляет stance0 на всех шести триггерах.
Подтверждены exact-once bytes и авторитетные server STATE, а не только наличие
макроса в таблице. Начальные/конечные hashes PRF записаны в command.json.
Это ограниченный действующий caller, без полной приёмки arbitrary playback C053.

LIMIT в обоих финальных логах: **server_flags[1]=0xB6**, бит0x08 отсутствует.
После исправления индекса gate native level-limit prompt корректно пропущен
у данного peer; native enabled branch по этим запускам не получает PASS.

| Финальный кадр | SHA-256 PNG |
|---|---|
| [r10 Spellbook/source](../../../.scratch/sv-c024/live/r10/captures/school-source-navigation.png) | `d1ca1fd24d2b45a35894d21e720ac5456bdc5ae063e7e5555951c8011b031676` |
| [r10 Rune type](../../../.scratch/sv-c024/live/r10/captures/rune-type.png) | `29ce7300d7c5d5d79af9c6ae906a51bb4972f1146a76732d7834e577cb2304e2` |
| [r10 Cave orc / form macro](../../../.scratch/sv-c024/live/r10/captures/form-macro-body.png) | `0627620e8be856c9cee74913ba30d41a7987f4b92e585f702f20cff885653605` |
| [r10 Player restored](../../../.scratch/sv-c024/live/r10/captures/form-macro-player.png) | `32d8b84e71234d9b2db76ac9edb9db2408ff4f0e074397ef328d1b2fb5c61f7f` |
| [r11 Spellbook/source](../../../.scratch/sv-c024/live/r11/captures/school-source-navigation.png) | `1462f332895daaecfbc2300df94a5ee6f8a304f96f7d2e81c077be9929950745` |
| [r11 Rune type](../../../.scratch/sv-c024/live/r11/captures/rune-type.png) | `684c1df837fd5e9b070dfd7a6e7b7f73910fba19b8a92931b32397fbfe1a69f4` |
| [r11 Browse1024×768](../../../.scratch/sv-c024/live/r11/captures/browse-resized.png) | `52cb74a875c23dea9c574df1e3a6006e827ce5d50fba784bbafe0e350df06f63` |
| [r11 Player, form macros off](../../../.scratch/sv-c024/live/r11/captures/form-macro-player.png) | `91da5dfaf27d190fd704b7998405a03285016c8e2223679f53c51bddcc5b4c37` |

## Историческая UI-сборка: r8/r9

| Запуск | Режим | Результат |
|---|---|---|
| [r8](../../../.scratch/sv-c024/live/r8/command.json) / [лог](../../../.scratch/sv-c024/live/r8/client-stderr.log) | small, OpenGL, roguelike |86 этапов, exit0, штатное отключение fixture |
| [r9](../../../.scratch/sv-c024/live/r9/command.json) / [лог](../../../.scratch/sv-c024/live/r9/client-stderr.log) | wide, software, normal |86 этапов, exit0, штатное отключение fixture |

Обе проверки используют одинаковые production executable
`629eff8052c154b033dc78190115a4070e1ee3037935c680fafb10e9a4a395e3`,
observer `9b5ad912f1af8d78f747b3ba02c110cfd7d748dd3f4553a428b4839442b20b4d`
и UI JSON `f207501beab8e8e0b1159ca397de34982b5dd4112e1e9f35b7d1f0a273fa2e57`.
Source/resource hashes совпадают между r8/r9, drift в каждом запуске отсутствует.

В этой UI-сборке лично просмотрены source-pane, Rune type, Immunity и resized Browse
в r8, source-pane/Rune/resized Browse/Stance bounds в r9; остальные surfaces
сверены по кадрам r7 и неизменившимся production UI sources. Проверено:
22/46/32 Spellbook вместо прежних22/53/25; раздельные описание/метрики/кнопки;
читаемые поля в обоих renderer; отсутствие обрезанных controls при1024×768;
source selection/scroll и реальный parent return. OpenGL имеет отличия
растеризации текста от software; pixel-equivalence не заявляется.

Оба native run повторяют source/STANCES navigation и cancel/send flows;
Browse и Ghost вызываются нормальными и roguelike bindings (`b/P`, `U/Ctrl+X`).
Новых блокирующих layout/input findings в просмотренных кадрах этой UI-сборки нет.
Исключения и непроверенные ветки перечислены в конце документа.

| Исторический кадр | SHA-256 PNG |
|---|---|
| [r8 Spellbook / source navigation](../../../.scratch/sv-c024/live/r8/captures/school-source-navigation.png) | `9e8ba17d8d6f8feddb68a6067c4bdf9d77488fea73cd843b607e6b3099532dab` |
| [r8 Rune type](../../../.scratch/sv-c024/live/r8/captures/rune-type.png) | `7fd85f83d96e163e5916d2641cb4ca95689e5e3125b898e53ce0e4b5c54bdfcc` |
| [r8 Immunity](../../../.scratch/sv-c024/live/r8/captures/mimic-immunity.png) | `dfde9b380787dddce533965c0217d5a307d02f518bdc03891f885d5c24f65a04` |
| [r8 Browse1024×768](../../../.scratch/sv-c024/live/r8/captures/browse-resized.png) | `35b3e829a35d1b290d03773b265627c8d17e2c46d12df86eab599e8e17b7c28a` |
| [r9 Spellbook / source navigation](../../../.scratch/sv-c024/live/r9/captures/school-source-navigation.png) | `cc44dba060eb08a9c0c5039d41123ea90eb502b97a796414e709e76a9dc62cf2` |
| [r9 Rune type](../../../.scratch/sv-c024/live/r9/captures/rune-type.png) | `d069d612a3e19ef1c4eaecb5bed5f137f4d7e3499714dcab8719a1609bd49d24` |
| [r9 Browse1024×768](../../../.scratch/sv-c024/live/r9/captures/browse-resized.png) | `fcf9051904c51113892935f9e6830bc65d5de20b58fa75d2e05539d8195842da` |
| [r9 Stance bounds](../../../.scratch/sv-c024/live/r9/captures/stances-navigation-bounds.png) | `c33499bb16fdead6bee510de5657c591ad527549d67f847bcd191cc24da391f7` |

## Functional r7

[Команда и source/resource freshness](../../../.scratch/sv-c024/live/r7/command.json) ·
[Лог86 SDL-этапов](../../../.scratch/sv-c024/live/r7/client-stderr.log).
Wide/software/normal,1280×900; resize реально ограничен минимальным размером
окна1024×768. Client exit0, штатное отключение fixture; source/resource drift
отсутствует. Изоляция, authoritative outcomes и bytes подробно разбираются
в общем evidence этапа.

Наблюдения:

- Spellbook имеет действительный список четырёх carried books, список spells
  с полученными/вычисленными level/mana/fail и независимую область описания.
  Source navigation реально меняет выбранную книгу и состав spells без cast;
  mouse/keyboard используют production book adapter. Длинное описание
  переносится, описание и CAST/SHARE не перекрываются после resize.
- В Mimic — текущая форма из HUD, отдельные fixed actions и powers; имена
  четырёх действий помещаются в своей колонке. Specific form — редактируемое
  имя/номер без выдуманного learned list. Immunity — самостоятельный список
  с SET; Dragon — ELEMENT/DAMAGE/STATE и SET. Недоступные данные — «—».
- Stance/melee/ranged показывают inline detail выбранной строки и реальную
  команду APPLY/USE; demo costs/effects/rank не выдаются за данные персонажа.
- Runecraft показывает четыре шага, Back, настоящие level/mana/fail из shipped
  rules и описание. После исправления minimum detail height USE больше не
  перекрывает Failure/Info. Первый/второй rune, mode/type и backstep доступны.
- Item-based flows используют C021 child поверх приостановленного spell
  parent. Bookpicker @ control отрисовывается после исправления обязательного out-color
  аргумента UI-kit. Browse→описание/share→resize→Esc восстанавливает прежний
  список с тем же выбранным book slot0. Ghost сохраняет исходную server line
  и самостоятельные обычное/uppercase-alternate действия.

Клавиатура r7: одиночная навигация, повторные SDL keydown, явный keyup и
остановка на обеих границах без wrap адресно проверены на Stances и book
source pane; после keyup выбор стабилен, пакетов активации от навигации нет.
Source0→1→3→0 проверяет отдельную и удерживаемую навигацию и Left/Right pane
transition. Enter/letters/name, describe/share pointer controls, cancel,
required direction и invalid-choice feedback проходят фактический native loop.
Это не отдельный повтор всех комбинаций удержания на каждой иной поверхности.

## Исправления по visual/input review

1. Rune detail157px оставлял недостаточно места для метрик и USE. Минимум
   теперь рассчитывается из JSON text/line/inset/button geometry; r7 показывает
   раздельные Info и USE.
2. Первый source pane показывал только декоративный текущий book. Заменён
   действительным списком carried/equipped TV_BOOK с проверкой slot identity,
   повторной навигацией, мышью и возвратом к caller.
3. Размеры колонок Spellbook сначала получались22/53/25: detailRatio считался
   после отделения books. Для финальной сборки JSON detailRatio=.410256
   восстанавливает подтверждённые CSS22/46/32. R7 хранит прежние пропорции;
   соответствующие кадры — в r8/r9.
4. Immunity/Dragon получили собственные picker/table layouts вместо общей
   карточки с неподходящими cost/failure полями. Mimic summary и отсутствие
   demo data согласованы с Q1.
5. В r6 bookpicker draw выявил NULL out-color в новом UI-kit вызове. Caller
   исправлен; r7 проходит этот же production draw и продолжает весь сценарий.
   Общий UI-kit не менялся.

## Кадры r7 и SHA-256 PNG

| Кадр | SHA-256 |
|---|---|
| [Spellbook/source navigation](../../../.scratch/sv-c024/live/r7/captures/school-source-navigation.png) | `6b58537600bf8479f25cd1a022c95f832d75e077b338006c7ae563448eb6d139` |
| [Rune type, без overlap](../../../.scratch/sv-c024/live/r7/captures/rune-type.png) | `c7a9da826fe7b7219d203e9b394e77542af1431485d0a078d4c710dfad3477f6` |
| [Mimic](../../../.scratch/sv-c024/live/r7/captures/mimic-powers.png) | `4137c3b48cd8d53793573fc94250871d0ea81eb1f3eef8a82c8d3f941b2acf50` |
| [Immunity picker](../../../.scratch/sv-c024/live/r7/captures/mimic-immunity.png) | `b0f20e3daaa5cac63db067b2f068071ad387db7c2591ec85ce274b76b30d6d76` |
| [Dragon elements](../../../.scratch/sv-c024/live/r7/captures/dragon-elements.png) | `2204b016c6af9bd58ca79a898beb18d9208f3ca3bbdb3a7ba3437ed1d80c605f` |
| [Browse resize](../../../.scratch/sv-c024/live/r7/captures/browse-resized.png) | `cfd4d3a0ab423fa0c194131589e5df590db09e0736e8008b06a024cc6c4cdbb5` |
| [Browse parent return](../../../.scratch/sv-c024/live/r7/captures/browse-parent-return.png) | `8a5d68eb9525de10592df7cfd6038510e258519a84adc371825b7c61f850174e` |
| [Ghost](../../../.scratch/sv-c024/live/r7/captures/ghost-powers.png) | `963f1b3609cb07e3fade0710b26bf56110891211f8c472315874898b15a3f974` |

## Границы

Не подтверждены browser/native pixel pairs, desktop WM/DPI/Wayland, Windows,
каждая комбинация focus/hold/resize каждой поверхности и исторические peers.
В r7–r9 native level-limit prompt пропускался при неверном индексе слова
server flags. В финальных r10/r11 gate исправлен на word1, фактическое значение
0xB6 не рекламирует LIMIT_SPELLS; native enabled branch по-прежнему не проверена.
Ordinary mimic powers в этих кадрах отсутствуют в текущей авторитетной форме;
это не native подтверждение их применения. Unknown trap subtype не подменён
проверкой известного bow kit. Отдельные protocol/input/core evidence и поздние
C025/C027/C053 callers сохраняют свои границы.
