# SV-C016-012 — Область чтения, прокрутка и поиск в оформлении истории

Статус: accepted — пользователь принял текущий проверенный Linux scope, 2026-12-01.
Labels: bug, ready-for-human
Приоритет: P2.

Follow-up к005/006/008, зависит от оболочки011. Без новых canonical outcomes.
[Visual review](visual-review.md): V04–V07. Read/navigation/search core уже
реализован; задача исправляет native projection и представление controls.

## Работа

1. В `src/client/sv/ui/messages.c:draw_history` устранить принудительное
   прижатие короткого списка к низу: строки размещаются под head с feed padding
   из `.message-history-feed`. Длинная история открывается на хвосте и
   сохраняет текущий anchor при поступлениях/resize. Chronological order,
   bundling и semantic line/page/goto/horizontal navigation не изменять.
2. Добавить тонкий scrollbar/track/thumb по стилю feed reference для длинной
   истории и осмысленное положение thumb по semantic history position.
   Mouse wheel/клавиши сохраняются; hit testing/drag использует существующие
   navigation actions и bounded source, не копию истории в UI. На короткой
   истории track не занимает лишнее место. Сохранить eviction notice.
3. Привести unread affordance к `.message-history-new`: counted control по
   центру нижнего края body, только при unread>0; возврат к newest сбрасывает
   счётчик через существующий путь. Постоянная LATEST справа сейчас отличается
   от макета. Для читающего старые строки latest action остаётся доступен
   через existing End; если нужен дополнительный mouse latest без unread,
   использовать тот же компактный affordance только вне following, без
   второй постоянной кнопки. Не менять поиск на next-match/wrap.
4. В нижней выделенной полосе011 компактно разместить существующие Find/Mark/
   Regex и inline query/status/help. Поиска в макете нет: это согласованное
   пользовательское дополнение, интегрируемое в его стиль, а не копирование
   prototype Message input. Вид query/normal/error спроектировать на базе
   existing text field и показать final кадрами. Сохранить limit79bytes,
   encoded glyphs/caret/selection, reset/cancel/no-match/regex semantics и
   production local error delivery без replay.
5. Типографику сравнивать при документированных effective Text font/scale:
   semantic message colours и high-byte glyph identity обязательны. Не
   подменять цветовые роли HTML message classes; не зашивать seriffont и не
   переводить recall на CSS-style word-wrap, меняющий baseline offsets.
6. После011/012 дополнить visual-review и009 disposition по каждому V01–V07.
   Основной evidence различает старый функциональный PASS и новый visual
   pending/checked, user acceptance и canonical registration отдельно.

## Приёмка и минимальная проверка

- Короткая ALL и CHAT+IMPORTANT history читается от верхнего feed padding;
  нет лишнего пустого пространства сверху. Длинный список имеет видимую
  позицию прокрутки и остаётся доступен целиком через прежние действия.
- Новые сообщения не сбрасывают scrolled anchor; появляется counted control
  по центру, один клик показывает хвост/сбрасывает unread. При following
  counted control отсутствует, пустая история не показывает ложный count.
- Query/mark/error расположены в том же окне, не перекрывают текст/controls,
  имеют понятный focus/caret. Header close и Esc сохраняют existing contextual
  query cancellation/close; запросы сервера сохраняют input priority.
- Одна панель All/Chat/No chat остаётся независимой от двух histories.
  Ctrl+P/Ctrl+O внутри истории сохраняют paging. Chat composer/send — C028,
  export/copy/capture/settings — их поздние owners.

Использовать один адресный повтор existing Linux local-server сценария с
реальными production ingress/UI, невидимо через Xvfb/dummy audio. Сохранить
final native frames wide/small при UI100%, один resize, short/long-scrolled,
query и unread; состояния совместить, без нового декартова набора. Не
генерировать отдельную test-only UI сцену. Reference history browser frame
получить разрешённым способом и лично сравнить при сопоставимых параметрах;
если он недоступен, явно оставить visual acceptance pending. Pixel-perfect
совпадение разных raster/font pipelines не требуется.

Это UI follow-up: новую core suite не добавлять. Если реализация требует
расширения набора проверок, предварительно согласовать по AGENTS. Linux
обязателен, Windows/MinGW/Wine остаются deferred.

## Comments

### Реализация и адресная проверка — 2026-11-30

Исправление реализовано локально в `ui/messages.[ch]`. Финальные actual-server
r3 wide/software и r4 small/OpenGL прошли по23 шага на одной сборке production
objects; sources во время runs не менялись. [Итог и кадры](visual-review.md#исправления-и-проверка--2026-11-30),
[общий evidence](../../sv-c016-evidence.md#исправления-оформления-историй-011012--2026-11-30).
Новых core tests/suite и изменений canonical9/28 нет. Browser/native pair
по-прежнему pending из-за недоступности разрешённого reference frame;
пользовательская приёмка не заявлена.

## Явное применение после Enter — 2026-11-30

Пользователь выбрал «постоянный статус и отметка режима». После submit нижняя
полоса сохраняет `Find applied`, `Highlight applied` или `Regex applied` с
запросом; кнопка применённого режима остаётся выделенной. Пустой mark сообщает
`Highlight cleared`; no-match явно сообщает о результате и сохранении прежней
подсветки, ошибка regex имеет отдельное error presentation. Cancel также
показан явно. Новое открытие истории сбрасывает feedback и active indicator.
Фактические mark/mode/no-match/cancel правила core не менялись. Feedback
с raw encoded запросом рисуется через literal glyph path, а не UTF-8 renderer.
Error/eviction/late-consumer notice сохраняют приоритет.

Лично просмотрены final actual-server frames:
[Find](../../../.scratch/sv-c016-input-fixes/real-server/r4/captures/find-applied.png),
[Mark](../../../.scratch/sv-c016-input-fixes/real-server/r4/captures/mark-applied.png),
[Regex](../../../.scratch/sv-c016-input-fixes/real-server/r4/captures/regex-applied.png),
[no match](../../../.scratch/sv-c016-input-fixes/real-server/r4/captures/no-match.png).
Проверки keyboard/input и прежнего полного native сценария — в
[008](SV-C016-008-native-messages-ui.md) и
[metadata](../../../.scratch/sv-c016-input-fixes/verification.json).
Linux build PASS; browser reference pair и пользовательская приёмка отдельно.

## Повторный review — 2026-12-01: R1, P2

Прежний статус2026-11-30: implemented, scoped Linux native checks PASS;
пользовательская приёмка отдельно. Исторические результаты выше сохраняются.

**Дефект:** `ui/messages.c:309–313` считает новые occurrences в raw retained
ring, хотя ALL recall исключает `Target selected.` и `Map sector ` через
`messages/recall.c:24–28`. При чтении старых строк скрытые сообщения увеличивают
`NEW MESSAGES`, не добавляя ни одной строки в просматриваемую историю.

**Воспроизведение:**60 обычных сообщений → Ctrl+P → стрелка вверх → входящее
`Target selected.` → `Map sector 2,3`. Число видимых сообщений остаётся60,
raw ALL растёт60→61→62, unread ошибочно0→1→2. Ожидается unread0. Подтверждено
через production `sv_app_local_message` и `sv_messages_ui_draw/event`, dummy
video/audio, текущие126 production objects; это адресный UI probe, не сетевой
или desktop прогон и не новая постоянная suite.

**Необходимое исправление:** учитывать поступления, доступные в текущей
семантической проекции истории, сохранив occurrence semantics, anchor,
following/latest reset и независимость режимов. Проверить скрытые поступления
и следующее обычное видимое сообщение через тот же production путь; не менять
retention/filtering baseline ради счётчика.

[Повторный review и evidence](review-2026-12-01.md). В рамках review код не исправлялся.

### Исправление R1 и перепроверка — 2026-12-01

По [отдельной технической постановке](unread-fix-spec.md) другой агент добавил
production `sv_recall_count_since`: подсчёт идёт по существующему filtered
occurrence index до display bundling. UI использует history revision как
watermark, установленный при открытии; hidden-only/other-source поступления
продвигают границу без увеличения unread. Фильтр в UI не дублируется.

Expected-unread0 probe сначала упал на исходном UI, затем прошёл на исправленном
и на общей сборке с013. Проверены hidden→visible, repeated draw, два одинаковых
occurrences, anchor, following, End/latest и source changes. Existing recall
core дополнен одним компактным case; финальные ASan/UBSan/LSan проверки прошли.
Независимый агент замечаний не нашёл. Existing actual local-server сценарий
small/OpenGL завершил23 шага невидимо в Xvfb/dummy audio.

R1 закрыт в проверенном scope; [полный результат и hashes](review-fixes-2026-12-01.md).
Исторический первоначальный finding выше сохранён. Приёмка пользователя отдельно.

## Приёмка пользователя — 2026-12-01

Задача принята в составе C016: [решение](../../sv-stage-c016-acceptance.md).
Поздние consumers и canonical registration сохраняют отдельные границы.
Предыдущий статус перед приёмкой: implemented — R1 исправлен, scoped Linux checks и независимый review PASS; пользовательская приёмка отдельно, 2026-12-01.
