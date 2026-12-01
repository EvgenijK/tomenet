# C016-012 R1 — техническая постановка подсчёта новых сообщений

Статус: implemented — отдельный исполнитель и независимая перепроверка, 2026-12-01.
Labels: bug, ready-for-human
Владелец: [SV-C016-012](SV-C016-012-history-reading-presentation.md).
Основание: [повторный review, R1/P2](review-2026-12-01.md#r1--p2-скрытые-сообщения-увеличивают-счётчик-новых-строк-истории).
Новых ticket/capability IDs эта постановка не создаёт; canonical9/28 сохраняется.

## Проблема и причина

В `ui/messages.c:309–313` unread считает новые occurrences непосредственно
в retained ring. ALL recall скрывает `Target selected.` и `Map sector ` через
собственную функцию `visible` в `messages/recall.c:24–28`. Поэтому raw arrival
не всегда добавляет сообщение в выбранную историю, а UI показывает ложный count.

Воспроизведение уже подтверждено:60 видимых сообщений → Ctrl+P → стрелка
вверх → `Target selected.` → `Map sector 2,3`. Видимая история остаётся60,
raw ALL растёт60→61→62, unread ошибочно0→1→2. Probe и actual output сохранены
в `.scratch/sv-c016-rereview-2026-12-01/unread-probe.c` и `unread-run.log`.
Исходный probe проверяет ошибочный actual; его exit0 не означает исправление.

## Требуемая семантика

Unread — число новых **retained occurrences, доступных выбранной истории**,
поступивших после последнего учтённого watermark, пока пользователь читает
старые сообщения. Это не число wire packets, raw slots или отрисованных строк.

| Источник истории | Что учитывается |
| --- | --- |
| All | Occurrences из ALL ring, прошедшие существующий recall `visible`; скрытые target/map-sector записи не увеличивают count |
| Chat | Каждое новое occurrence CHAT ring; ALL-only suppression сюда не переносится |
| No chat | Каждое новое occurrence NO_CHAT ring; ALL-only suppression сюда не переносится |
| Chat + important | Каждое новое occurrence IMPORTANT ring; прежний состав ring и отсутствие important bundling сохраняются |

Одинаковые допустимые сообщения считаются по occurrence IDs: два поступления
дают+2, даже если normal recall объединяет их в одну display row с `(x2)`.
`text_identity`, содержимое строки и `repetitions` не служат счётчиком доставки.
Чтение/перерисовка не подтверждает mandatory delivery и не запускает effects.

1. При открытии истории уже накопленные сообщения не объявляются новыми:
   unread=0, текущий watermark устанавливается как исходная граница.
2. При scrolled history hidden-only arrivals дают+0. Граница всё равно
   продвигается; следующий обычный arrival добавляет ровно+1. Повторный кадр
   без arrivals не увеличивает unread.
3. Смешанный batch скрытых/видимых arrivals даёт число допустимых occurrences,
   независимо от числа промежуточных кадров или вызовов `sv_recall_sync`.
4. При following unread=0; watermark также продвигается. Возврат к newest через
   End/кнопку latest сбрасывает unread существующим путём. Последующий scroll
   не делает уже просмотренные arrivals новыми.
5. Смена источника/новое открытие сбрасывает unread и устанавливает новую
   исходную границу. Панель и история остаются независимыми; смена панели не
   сбрасывает unread открытой истории. Нажатие уже активного режима сохраняет
   действующий view/query согласно текущему контракту.
6. Scrolled anchor сохраняется при новых arrivals; при eviction применяется
   прежнее oldest-retained/notice правило. Не вычислять delta как разность
   `recall.count`: при заполненном ring count постоянен, хотя arrivals новые.
7. Если reader пропустил больше arrivals, чем удерживает ring, считаются только
   ещё доступные новые occurrences; утраченные сообщения не восстанавливаются
   в UI-копии. Existing eviction notice сохраняется. Сам unread может сохранять
   накопленное число с момента scroll до latest/reset, как сейчас; исправление
   не вводит отдельную новую политику его уменьшения при последующем eviction.

## Изменение production-пути

Владелец фильтра и semantic occurrence projection — `messages/recall.c`.
UI не должен повторять `strstr("Target selected.")`/`strstr("Map sector ")` или
читать raw ring для самостоятельного решения о видимости.

Добавить один узкий reader в `messages/history.h` / `messages/recall.c`, например:

```c
size_t sv_recall_count_since(SvRecall *recall,
                             const SvMessageHistory *history,
                             uint64_t after_id);
```

Контракт: синхронизировать recall существующим `sv_recall_sync`, затем вернуть
число допустимых retained occurrences с `id > after_id` для `recall.kind`.
Использовать существующий newest-first индекс `recall.ages` и `read_at`, где
owner filtering уже применён. Не использовать `sv_recall_rows`: он зависит от
позиции/страницы, horizontal/query formatting и display bundling. При недоступном
reader возвращать0 по образцу существующего bounded rows reader; точную форму
API исполнитель может уточнить, сохранив этот контракт и явную документацию.

UI хранит watermark **глобальной history revision**, которая совпадает с
монотонным occurrence ID при append (`history.c`). На изменившейся revision
он запрашивает допустимый delta и затем продвигает watermark до текущей revision
в том числе при нулевом delta/arrivals только другого источника. Main thread
не изменяет history между этими операциями. Нулевую исходную границу нельзя
использовать как повод объявить все старые сообщения новыми при open.
Предпочтительно устанавливать границу непосредственно в `open_history`;
revision0 легитимна для пустой history и не должна означать запрет подсчитать
первые arrivals. Подсчёт должен одинаково работать, если навигационный action
уже вызвал `sv_recall_sync` до следующего draw.

Использовать понятное имя поля вместо нынешнего misleading `last_newest`, если
оно хранит уже revision, а не id новейшей raw строки выбранного ring.
Состояние unread/following остаётся у native UI, semantic filtering — у recall.
Существующий `sv_recall_sync` может обновить position/anchor обычным способом;
новый reader сам не меняет navigation/query/mark и не перемещает пользователя
на latest ради подсчёта.

Стоимость: один bounded rebuild O(N) на изменившуюся revision и один проход
по newest-first допустимым occurrences до `id <= after_id`, N≤8191.
Не читать все display pages по очереди и не вызывать full sync для каждого
occurrence. При неизменившейся revision не сканировать весь ring каждый кадр.
Новые неограниченные списки, заимствованные ring pointers и отдельный event bus
не нужны. Retention/routing, storage format и legacy не меняются.

Ожидаемые файлы: `src/client/sv/messages/history.h`,
`src/client/sv/messages/recall.c`, `src/client/sv/ui/messages.c` и минимальное
дополнение существующего `tests/sv/c016-messages.c`. Если выбран иной столь же
узкий seam, исполнитель фиксирует причину в implementation evidence.

## Минимальная проверка и приёмка

Сначала изменить **scratch копию** существующего unread probe так, чтобы она
проверяла expected unread0 после обеих скрытых arrivals. Зафиксировать RED
на текущем production UI, затем GREEN после исправления. Исторический probe,
который assert'ит ошибочный actual, не переписывать как будто он был regression
test. Не создавать новую постоянную UI suite.

В `tests/sv/c016-messages.c` добавить один компактный production-core case
нового reader: hidden-only/mixed arrivals; одинаковые visible occurrences;
четыре kind с существующим routing; заполненный ring с eviction и неизменным
count. Проверять delta/IDs и сохранение semantic anchor, а не копировать
visibility algorithm в тест. Нужен RED-capable case на реальном seam.

Один адресный existing scratch UI scenario после исправления проверяет:

- исходный60→hidden→hidden даёт unread0, следующий visible даёт1;
- повторный draw не меняет1, два одинаковых visible дают ещё2;
- End/latest сбрасывает0, новый source/open не наследует чужой unread;
- retained anchor и выбранный режим не меняются от одного подсчёта.

Сборка Linux и existing `python3 tests/sv_message_checks.py` подтверждают
сохранение delivery/effects пути; existing recall core запускается с
ASan/UBSan/LeakSanitizer по доступной среде. Все SDL probes — только через
`tests/sv_test_display.py --mode headless` или `--mode virtual`, dummy audio,
по [tests README](../../../tests/README.sv.md). Sandbox ограничения Xvfb/LSan
обходятся разрешённым invisible запуском, не рабочим экраном. Новая matrix,
системные окна, broad suites и Windows checks не требуются.

Исправление принимается по GREEN конкретного симптома и минимальным проверкам
production core/UI. Владелец evidence связывает результат с текущими sources/
objects, сохраняет RED отдельно и обновляет012/review. Canonical registration,
пользовательская приёмка и C028/C029/C032/C042/C053/C055/C061 не входят в fix.

## Результат — 2026-12-01

Постановка реализована отдельным агентом; другой агент провёл независимый review.
Описанный reader и watermark внедрены, RED/GREEN и минимальные core/UI проверки
прошли. Общая сборка с013, полные санитайзеры и23 шага existing local-server
сценария проверены оркестратором. [Результаты](review-fixes-2026-12-01.md).
