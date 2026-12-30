# C026 — Реализация боевых и сопутствующих действий

Дата: 2026-12-11. Реализовано и проверено на Linux, включая настоящий
локальный сервер и production SDL input loop. Пользователь [принял этап
2026-12-25](sv-stage-c026-acceptance.md).

[Реестр 11 возможностей / 45 обязательств](tasks/c026/implementation-evidence.json) ·
[Native UI](tasks/c026/visual-review.md) ·
[Независимый source review](tasks/c026/review.md).

## Open Mind и Cloak в конце списка способностей, 2026-12-25

По выбранному пользователем размещению в Abilities добавлены две последние
строки: `Open / close mind`, затем `Toggle cloak`. Порядок, дедупликация и буквы
исходных способностей сохраняются. Новые строки используют существующие
UI-kit/JSON, поиск, мышь, Enter/USE и навигацию стрелками / Num с удержанием,
остановкой при отпускании и границами без зацикливания. Даже без изученных
способностей эти две команды доступны. Дерево Skills не расширено.

Выбор закрывает окно и вызывает существующее combat action; локальные ID
не отправляются как навыки или mkey. Исходный поиск по имени/номеру имеет
приоритет. Дополнительно поддержаны текстовые имена новых команд без регистра.
Индикаторы ON/OFF не добавлены, панель состояний остаётся без этих кнопок.

Linux build и existing map-ingress, map-interaction, spells — PASS. Изолированный
локальный сервер r2 подтвердил клики по строкам Abilities, открытие/закрытие
разума и подготовку Cloak; исходники и ресурсы не менялись во время проверки.
Независимая проработка и focused source review выполнены отдельным агентом.

[Отчёт](../.scratch/sv-c026-abilities/report.md) ·
[Проверки](../.scratch/sv-c026-abilities/verification.json) ·
[Кадр интерфейса](../.scratch/sv-c026-abilities/abilities-preview.png).

## Удаление кнопок из панели состояний, 2026-12-25

По решению пользователя кнопки Open mind и Cloak убраны из панели состояний,
вместе с их hit areas и настройками `hud.details.statusActions`.
Действия остаются доступны через существующее контекстное меню карты и клавиши
`p` / `V`. На момент удаления варианты размещения были предложены отдельно; выбранный
позже вариант Abilities реализован в последующем изменении, описанном выше.
Защита status tooltip от стирания анимацией сохранена; соответствующая проверка
existing map-interaction использует оставшиеся значки состояний.
Linux build и existing map-interaction — PASS (невидимый dummy backend).
[Проверка удаления](../.scratch/sv-c026-panel-removal/verification.json).
Материалы следующего раздела фиксируют предшествующую сборку с кнопками.

## Выбор цели мышью и панель состояний, 2026-12-25

После ручной проверки Fire/Throw устранён сетевой обмен после каждой клетки
пути курсора. Для зафиксированного кликом target goal весь ограниченный путь
принимается в очередь атомарно; подтверждение цели и команда остаются после
ответа сервера с конечными координатами. Hover и Look сохраняют свои пути.
Проверены промежуточный ответ, output backpressure, блокировка вмешивающегося
направления и отмена подтверждения при потере фокуса.

Под сеткой состояний добавлены UI-kit кнопки `p Open mind` и `V Cloak`;
размеры и стиль задаёт `hud.details.statusActions` в JSON. Отдельных HUD-полей
для этих режимов в текущем протоколе нет, поэтому кнопки не показывают ON/OFF.
Уточнение после повторного аудита: сервер передаёт сообщения об изменениях,
а для активного Cloak также меняет цвет персонажа на карте. Этот цвет не является
однозначным статусом: его могут переопределять другие эффекты.
Проработка панели выполнена отдельным агентом до реализации.
При проверке подсказок найден дополнительный дефект animation cache:
перерисовка карты могла стирать status tooltip. При такой подсказке теперь
используется полный кадр; pixel regression подтверждён RED/GREEN.

Linux build и existing map-ingress, map-interaction, spells, network-controls —
PASS. Свежий изолированный настоящий сервер: 80 native шагов, mouse Fire/Throw
и клики Mind/Cloak — PASS; для Mind наблюдались серверные flags 0→96→0,
для Cloak — подготовка 0→10. Это наблюдение fixture, не источник UI-состояния.
Повторный animation replay сохранил 18/18 кадров: полёт и AOE по 78 мс.
Замеры относятся к воспроизведению сетевых данных на тестовом стенде.

[Отчёт и границы](../.scratch/sv-c026-feedback/report.md) ·
[Проверки и hashes](../.scratch/sv-c026-feedback/verification.json) ·
[Проработка панели](../.scratch/sv-c026-feedback/status-design.md).
Исторические r4–r6 и предыдущие замеры относятся к прежним сборкам.

## Ускорение серверных анимаций, 2026-12-18

После ручного замечания о медленных стрелах, снарядах заклинаний и AOE исправлен
общий production FLUSH/display path. Между серверными кадрами переиспользуется
готовый интерфейс и заново рисуется актуальная карта. Изменения UI, жесты,
resize и reset отменяют переиспользование; временные эффекты HUD обновляются
через ограниченный интервал. Повторный показ того же полного кадра убран,
пауза FLUSH больше не растягивается до обычного FPS deadline.

В одинаковом сокетовом replay через настоящий native loop 18 показов заняли
356→75 мс для одиночного снаряда и 355→77 мс для области 3×3. Все кадры
показаны в порядке сервера. Это измерение клиентского display path на локальном
протокольном peer, без новой проверки игрового результата настоящего сервера.
Build, map-ingress, spells, native map-interaction и network-controls — PASS.
В existing core проверены совпадение карты с полной отрисовкой, DIRECT/restore,
обновление HUD location, resize и reset. Старый тест неподдерживаемой команды
переведён с уже реализованного Throw на deferred Guide.

[Диагностика, команды и границы](../.scratch/sv-arrow-flight/report.md) ·
[Замеры](../.scratch/sv-arrow-flight/measurements.json).
Последующие материалы r4–r6 сохраняют hashes прежних сборок.

## Повторное ревью 2026-12-14

Найдены и исправлены два P2: смена локации сохраняла PRF-хвост отменённого
combat intent; HUD level badge мог открыть Skills до enqueue retained Fire.
Теперь хвост очищается вместе с combat owner, а новый Skills owner получает
BUSY до отправки Fire. Подробности и независимые отчёты — в
[review](tasks/c026/review.md), воспроизведение до правок — в
[production probe](../.scratch/sv-c026-rereview/lifecycle.md).

После исправлений прошли Linux build, existing map-ingress и spells, включая
два адресных regression case. Команды, актуальные hashes и логи — в
[verification](../.scratch/sv-c026-rereview/verification.json).
Существующий graphify graph обновлён. Материалы ниже от 2026-12-11 сохранены
с исходными hashes; они относятся к сборке до этих двух исправлений.

[Независимый post-fix review и локальный сервер](../.scratch/sv-c026-rereview/runtime.md)
подтвердили исправления. Новый r6 normal/software/wide, no_defense_sfx=false —
PASS: 80 native шагов и 21 проверка на свежих 154 production objects;
source/object/resource drift отсутствует, временные процессы остановлены.
Новые hashes — в [r6 metadata](../.scratch/sv-c026-implementation/live/r6/command.json)
и [freshness](../.scratch/sv-c026-implementation/live/r6/freshness.json).
Два queue/HUD дефекта проверены адресным core/probe; серверный сценарий
защищает прежнее игровое поведение. r5 rogue/OpenGL/small/true после правок
не повторялся.

## Результат

Подключены Fire, Throw, Steal, Spike, Sip, Telekinesis и Cloak через реальные
normal/roguelike/raw входы и semantic actions. В текущем меню карты доступны
все семь действий. Fire не выбирает ammunition; Throw использует существующий
production item selector, сохраняет slot/revision/bag identity и передаёт
dir перед signed i16 item. Только Spike принимает готовый command_dir.

Direction/target и отмена сохраняют C018/C019. Исходный intent с dir11 и
последующий server direction — отдельные occurrences; отмена второго не
откатывает первый. Отложенная отправка владеет intent до принятого enqueue,
не повторяет ввод и очищается при смене сессии. Сервер определяет результат,
расход предметов, cloak/mind state и rejection.

Bounded combat PRF использует текущий scoped runtime. Произвольные chains,
WAIT/XWAIT и полный macro runtime остаются C053. Исходный Use(TV_SPIKE)
сохраняется. Telekinesis соответствует активному server mind handler,
без нового локального выбора предмета или завершения старой server ветки.

Production изменения ограничены `src/client/sv` и его UI JSON. Legacy и
production server не менялись. В существующий core добавлен необходимый
минимум; отдельная suite и test-only реализация поведения не создавались.

## Проработка интерфейсов до реализации

До изменений соответствующего UI отдельные агенты подготовили
[Fire](../.scratch/sv-c026-implementation/ui-fire.md),
[Throw](../.scratch/sv-c026-implementation/ui-throw.md),
[Steal](../.scratch/sv-c026-implementation/ui-steal.md),
[Spike](../.scratch/sv-c026-implementation/ui-spike.md),
[прямые действия](../.scratch/sv-c026-implementation/ui-immediate.md).
Использованы готовые UI-kit selector/direction/target и меню карты;
размеры/стили остаются в JSON, данные/ввод — C. Нового Combat primary нет.

В picker исправлена Num-навигация списка Bags; Left/Right и Num4/6
перемещают source tabs с ограничением на краях. Меню карты также не
зацикливает выбор и умеет показывать видимый срез при недостаточной высоте.
Fire/Throw получили защищённый mouse direction/target path; Steal/Spike
не превращены в ranged map-click команды.

## Сборка и core

[Команды, результаты и hashes](../.scratch/sv-c026-implementation/core-results.json).

| Проверка | Результат |
|---|---|
| Linux tomenet-sv, map-ingress, spells | PASS, [build-final](../.scratch/sv-c026-implementation/build-final.log) |
| Existing production map-ingress + C026 callers | PASS, [map-ingress-final](../.scratch/sv-c026-implementation/map-ingress-final.log) |
| Existing production spells regression | PASS, [spells-final](../.scratch/sv-c026-implementation/spells-final.log) |

Core проверяет native map_entry_only, оба keysets/raw, семь wire форматов,
отмены, Throw policy/identity/NAME/VERIFY, Spike-only preset, target cancel,
dir11/server child, backpressure/exact-once, stale generation и scoped macros.
Новые cases вызывают production app/native/selector/protocol.

Первичная source-проверка выявила два lifecycle finding: independent ITEM
opener мог открыться до retained combat enqueue; stale Throw не очищал scoped
macro tail. Оба исправлены, сборка/core повторены после исправлений,
включая адресную stale-tail regression. Финальные независимые Standards и
Spec reviews — по нулю незакрытых замечаний. Существующий graphify graph обновлён.

## Настоящий локальный сервер

Использован [адаптированный существующий observer](../.scratch/sv-c026-implementation/live/).
Каждый запуск имеет изолированные library/save/data, одноразовые профили,
network namespace только с loopback и два настоящих SV-клиента Born/Shield.
Scratch hooks готовят состояние и печатают наблюдения; игровые handlers,
targeting, shield block, option sync и sound sender остаются штатными.
Town PvP подготовлен штатным blood_bond. Direct target state не подделывался.

| Итоговый запуск | Конфигурация | Результат |
|---|---|---|
| [r4](../.scratch/sv-c026-implementation/live/r4/results.json) | normal/software/wide, no_defense_sfx=false | PASS, 80 native шагов |
| [r5](../.scratch/sv-c026-implementation/live/r5/results.json) | roguelike/OpenGL/small, no_defense_sfx=true | PASS, 80 native шагов |

Оба использовали одну production сборку от 2026-12-11, 154 актуальных на момент
запуска production objects; source/resource drift во время запусков отсутствовал.
Оба клиента завершились с code0,
временные серверы останавливаются. Полные команды, observer/server build
hashes и наблюдения — в [live report](../.scratch/sv-c026-implementation/live-report.md).

Подтверждены реальный Throw с расходом исходного стека, сохранение bag ID
с серверным отказом, Fire6/5/10 и separate11→server direction, настоящий
shield block, Steal без цели с серверным rejection, успешный Spike с расходом
шипа и изменением двери, его raw preset, Sip fountain и отказ на обычной
клетке, mind open/close, cloak start/stop и class rejection. Есть отмены,
selector/menu arrows/Num press/hold/release/bounds, длинное поле имени,
активация из меню, отсутствие утечки held v и очистка active Throw при disconnect.

Отдельное обязательство Fire `no_defense_sfx` проверено через реальный consumer:
в r4 четыре shield-block occurrences вызывают sound и дают четыре входящих
sound104 frames; в r5 четыре таких occurrences при option95=true не вызывают
этот sound и не дают этих frames. Это наблюдение server option→gameplay→wire,
а не вывод из отсутствия слышимого playback. Драйвер вывода остаётся dummy;
полный audio playback C055 этим не принимается.

## Исторические попытки и границы

r1/r2 остановились на неверном ожидании TARGET_INFO как обязательного ACK
после обычного `*`; исходная сцена также уточнялась по освещению. r3 прошёл
дальше, но queued SDL_TEXT_INPUT использовал перезаписываемый буфер, из-за чего
проверка raw Spike не отправляла ожидаемый ввод. Дополнительно town hostility
требовала blood bond. Эти причины относятся к fixture/observer, исправлены
без ослабления production guards. Failed attempts сохранены, PASS им не присвоен.

Successful transfer при Steal не наблюдался: проверены направление, отмена,
точный пакет и реальный серверный отказ на пустой клетке. Полная gameplay/
version/input matrix, sanitizers и аппаратный desktop/GPU review не запускались.
Результаты по 45 IDs фиксируют этот проверенный объём, а не безусловный полный PASS.

Автоматические SDL проверки прошли через tests/sv_test_display.py в
dummy/Xvfb, без рабочего окна, фокуса и звука. Windows/MinGW/Wine deferred.
Canonical allocation/prerequisites/statuses и planning snapshot не изменены;
Все 11 возможностей остаются в C026.
