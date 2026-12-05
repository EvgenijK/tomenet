# SV-C016-008 — Native Messages primary и live presentation

Статус: accepted — пользователь принял текущий проверенный Linux scope, 2026-12-01.
Labels: enhancement, ready-for-agent


Интегрирует native callers всех 9 C016 outcomes; не добавляет owned IDs.
Зависимости:001/004/005/006 и панель010; локальные сообщения 002/007 и triggers 003
подключаются к общему пути. [Q1](questions.md) решён пользователем 2026-11-30:
одна панель All/Chat/No chat; истории Ctrl+P (все) / Ctrl+O (чат + важные).
[Q2](questions.md#q2--представление-поиска) также решён2026-11-30: baseline
поиск встроить в окно истории нового интерфейса. Продуктового блокера Q1/Q2 нет.

## Работа

1. Прочитать подтверждённый UX prototype и решения C014 wide/small layouts;
   использовать существующий single-window shell, fonts, logical UI units,
   primary/input ownership и action routing. Текущий
   `/home/svechnik/Projects/github_site/tomenet_interface/js/features/messages.js`
   (актуальный sibling prototype, см. C014 visual-acceptance) показывает all/chat,
   separate scroll/unread, NEW MESSAGES, primary owner и общий чат editor; он
   не задаёт полноту baseline important/search и не является источником wire
   classification. Scratch snapshot C014 не считать автоматически новой
   утверждённой версией.
2. Реализовать native окна двух историй: Ctrl+P — все, Ctrl+O — чат и важные,
   в оформлении макета внутри единственного системного окна. Sources005/006
   независимы от All/Chat/No chat единственной постоянной панели [010](SV-C016-010-single-message-panel.md).
   Панельную реализацию здесь не повторять. Последующее решение пользователя добавляет Chat/No chat как источники того же
   окна, переключаемые ЛКМ; новых хоткеев/important-only классификации нет. Empty/unavailable/error
   показывают actual state. Scroll/NEW MESSAGES/return-to-latest макета относятся
   к текущей history kind; arrivals не выбрасывают читающего из scrolled position.
   Effective fonts/scales/opacity/layout берутся у общего владельца; Settings
   controls, draft/Save/Cancel и persistence — C044, не новый editor здесь.
   Demo Data state/Append controls не входят в product surface. Cache учитывает
   revision/font/scale/geometry; drawing не исполняет effects.
3. Подключить native mouse/keyboard actions открытия, навигации, поиска и закрытия
   с correct focus/text ownership. Мышь/клавиатура используют те же production
   interactions. Request/pause и overview parent продолжают жить по C014/C015.
   Find/Mark и applicable regex из006 встроить в само окно обеих историй,
   сохраняя логику legacy и оформление нового интерфейса. Ввод запроса,
   подсветка и переход к результату сохраняют окружающий контекст истории.
   Подключить явные history/query input contexts: entry во внешнем context,
   paging внутри истории, текст внутри query. Bounded editor не подменяет
   Find/Mark логикой input-history SV_EDIT_SEARCH. Escape из query, primary
   и gameplay не применяется сразу к двум владельцам.
4. Chat editor, Send_msg, input history и draft semantics остаются C028. C016
   даёт host/seam согласованному editor и не заявляет chat.send PASS. Экспорт
   остаётся C029. Финальный C032 caller получает read-only history seam;
   его actual evidence остаётся позднему owner.
   Ctrl-K copy имеет явный child seam с C042, Ctrl-T screenshot — с C061;
   их actual consumers остаются pending своим этапам. Решение Q1 заменяет
   prototype Ctrl+O→chat-only на legacy Ctrl+O→чат и важные.

## Готовность

Actual native live connection показывает серверные сообщения в согласованном
layout; единственная панель переключается All/Chat/No chat без replay effects,
Ctrl+P/Ctrl+O открывают правильные источники независимо от режима панели.
Recall/important reachable и выполняют действия005/006. Применимые части001–007
и010 проходят ordinary assembly, а не только test callback. Разрешённые поздние
SOUND/idle-audio branches003/007 перечисляются отдельно как pending C055;
они не становятся обратным gate и не получают PASS от наличия seam. Проверить адресным невидимым
Linux запуском wide/small, scrolled arrival, resize/recreation и return parent,
переиспользуя имеющиеся entry points; не создавать screenshot matrix/новую suite.
Source review и render inspection фиксируют checked/pending границы; пример
HTML не считается runtime evidence. Расширение core checks согласуется по
AGENTS. Windows deferred; SDL automation только по `tests/README.sv.md`.
Результаты реализации и технических проверок описаны в Comments; пользовательская приёмка не выполнена.

## Comments

### Реализация native UI — 2026-11-30

Реализованы `ui/messages.[ch]` и явная assembly в `ui/native-map.c` /
`login/native-run.c`. `SvRecall.open/query` владеют native вводом перед
overview/HUD/gameplay routing; request/pause временно получают ввод, сохраняя
историю и query. Timestamp fences и сброс paired/latch state исключают применение
одного gesture к двум владельцам. Ctrl+P/Ctrl+O имеют source-defined значение
внутри истории; Ctrl+Q закрывает history, а не приложение. Find/Mark/regex и
`#` используют production interaction, bounded query editor, caret и явный
submit/cancel. Invalid regex создаёт локальное сообщение один раз через app
ingress; чтение/draw его не доставляет.

Истории рисуются в существующем forged window style; присутствуют навигация,
горизонтальное смещение, normal `(xN)` bundling, NEW MESSAGES/return-to-latest
и source-defined highlighted rows. Сохраняются raw encoded glyph IDs выбранного
шрифта и все baseline colour roles через `messages/colours.h` и
`SV_EFFECT_MESSAGE`; glyph/projection caches ограничены и не удерживают ring
указатели. Краткая immediate caption не является второй постоянной панелью.
Process-level history создаётся до login flow и переживает relog; externally
retained preparation получает ownership до её teardown. Child chat/export/
clipboard/capture и C055 playback остаются явно pending своим поздним owners.

Адресный реальный локальный сервер, software/wide: [r2 command](../../../.scratch/sv-c016-implementation/real-server/r2/command.json),
[client log](../../../.scratch/sv-c016-implementation/real-server/r2/client-stdout.log).
Основной агент подтвердил 16 SDL steps/result0; проверены actual server messages,
Find/Mark, invalid regex, три режима панели, независимый Ctrl+O, resize и
history поверх живого overview с возвратом parent. Вид
[resized history](../../../.scratch/sv-c016-implementation/real-server/r2/captures/history-resized.png)
просмотрен отдельно. Этот run предшествует финальному расширению colour-role
mapping; финальную Linux сборку и native run фиксирует общий evidence этапа.
Syntax всех четырёх UI/native units с `-Wall -Wextra -Werror` PASS после последней
правки; это не заменяет runtime evidence. Пользовательская приёмка не заявлена.

## Итоговая интеграционная проверка — 2026-11-30

[Общий evidence C016](../../sv-c016-evidence.md): final actual local server
r9 small/OpenGL и r10 wide/software —16 steps, exit0, sourceChangedDuringRun=[];
production core с ASan/UBSan/LeakSanitizer PASS. Application/character #:
ровно по одному occurrence, clone flags off/on/off дают только среднюю запись;
непотреблённый executable action сохранён. Проверены history/query, filters,
resize и возврат к живому overview/gameplay parent. Поздние callers и границы
registry/пользовательской приёмки остаются явными в отчёте.

## Comments

2026-11-30: последующая [визуальная сверка](visual-review.md) выявила отличия
оболочки/чтения от актуального макета. Исправления запланированы в
[011](SV-C016-011-history-window-appearance.md) и
[012](SV-C016-012-history-reading-presentation.md). Предыдущий Linux
functional PASS сохраняется; visual acceptance этих расхождений pending.

### Исправления оформления историй 011/012 — 2026-11-30

011/012 реализованы, scoped actual local-server verification r3 wide/software
и r4 small/OpenGL —23 шага/exit0, неизменные sources. [Disposition V01–V07 и кадры](visual-review.md#исправления-и-проверка--2026-11-30).
Browser/native reference pair и пользовательская визуальная приёмка pending;
canonical statuses, исходный denominator9/28 и поздние owners не меняются.

## Исправление клавиатуры истории — 2026-11-30

Пользователь сообщил, что свежий Backspace в первом query и Escape в истории
не работают. Подтверждена повторная clock-проблема из pregame: native
KEY_DOWN мог иметь backend timestamp раньше `SDL_GetTicksNS` владельца,
и `ui/messages.c` отбрасывал его до editor/recall handler. Воспроизведено
через ordinary endpoint→preparation→native caller на изолированном настоящем
локальном сервере: scratch `SDL_PollEvent` wrapper ставит свежим нужным
клавишам timestamp1, повторяя ранее зафиксированный native clock pattern.
Это диагностический replay, не новая запись физических нажатий пользователя.

Раньше Find после `xy`/Backspace передавал `xy`, Escape оставлял open=true
([red Backspace](../../../.scratch/sv-c016-input-fixes/real-server/r1/command.json),
[red Escape](../../../.scratch/sv-c016-input-fixes/real-server/r2/command.json)).
Теперь свежие keyboard/text принимаются независимо от clock; при переходах
history/query/submit/cancel/close и применимых focus/resume выполняется
Pump+flush keyboard/text очереди. Pointer clock fence сохранён. Held Escape
и повторный Enter редактора не выполняют следующее действие другого владельца.
Общая/legacy реализация и recall core не менялись.

Legacy `c-xtra2.c:331–332,749–750` явно закрывает обе истории по ESC/Ktrl-Q;
query сначала отменяется отдельно. В SV сохранено это поведение.

[Final focused replay](../../../.scratch/sv-c016-input-fixes/real-server/r4/command.json)
PASS: первый Backspace во всех трёх query; submit; cancel query без закрытия
history; queued opening/submission/escape tail не протекает; held Escape не
закрывает следующего владельца; отдельный Escape закрывает ALL и IMPORTANT.
[Прежний полный сценарий](../../../.scratch/sv-c016-input-fixes/full-server/r1/command.json)
small/OpenGL —23 шага/exit0, включая invalid regex, encoded query, resize,
map parent, scrollbar и unread. Оба невидимо через Xvfb/dummy audio,126
production objects без изменений во время проверок;
[metadata/hashes](../../../.scratch/sv-c016-input-fixes/verification.json).
Новых suites/core tests не добавлено: использованы существующий actual-server
observer и его адресный scratch replay. Desktop клиент не затронут.

## Переключаемые источники — 2026-11-30

По последующему решению пользователя оба заголовка показывают четыре режима.
Клик ЛКМ меняет только соответствующий view; history source switch использует
`sv_recall_open`, отменяет незавершённый query и выполняет queue boundary.
Подробное текущее решение —[Q1](questions.md); новая проверка и снимки —
[visual review](visual-review.md). Предыдущие записи о static source и отсутствии
Chat/No chat history описывают состояние до этого решения.

### Character, клавиши и заголовок — 2026-11-30

Панель Messages перенесена под затемнение и ввод Character. Ctrl+P/Ctrl+O
выбирают источник также внутри истории; прежняя native paging semantics выше
заменена последующим решением пользователя. h/H циклически переключают видимые
вкладки Character. Заголовок истории исправлен по browser/native снимкам.
[Реализация, RED/GREEN и ограничения визуальной сверки](visual-review.md#character-клавиши-и-заголовок--2026-11-30).

### Строка карты и место ввода — 2026-11-30

Полоса сообщений привязана к верхнему краю полной области карты, а не fitted
клеткам. В истории добавлена неактивная нижняя заглушка Message по макету;
поиск/status вынесены непосредственно над ней. Полноценный chat input — C028.
[Снимки и проверка actual-server](visual-review.md#строка-карты-и-заглушка-message--2026-11-30).

## Приёмка пользователя — 2026-12-01

Задача принята в составе C016: [решение](../../sv-stage-c016-acceptance.md).
Поздние consumers и canonical registration сохраняют отдельные границы.
Предыдущий статус перед приёмкой: implemented — native UI, Linux verification PASS; пользовательская приёмка отдельно, 2026-11-30.
