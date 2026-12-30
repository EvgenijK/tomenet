# C016 — исправление двух замечаний и перепроверка, 2026-12-01

R1/P2 и N1/P3 из [повторного review](review-2026-12-01.md) исправлены.
Для каждого замечания один агент подготовил техническую постановку, другой
реализовал её, третий независимо проверил результат. Оркестратор проверил
общую сборку, production core и actual local-server сценарий. Незакрытых
подтверждённых findings по этим двум исправлениям не осталось.

## Постановки и изменения

**R1**, владелец012: [техническая постановка](unread-fix-spec.md).
`sv_recall_count_since` считает новые допустимые retained occurrences по
существующему owner-filtered индексу. Display bundling не объединяет счётчик
поступлений. UI хранит watermark history revision и продвигает его также после
hidden-only или other-source arrivals. При открытии, following/latest и смене
источника сохраняются предусмотренные reset semantics. UI больше не определяет
видимость по raw ring. Изменены `messages/history.h`, `messages/recall.c`,
`ui/messages.c` и один компактный case в existing `tests/sv/c016-messages.c`.

**N1**, владелец013: [техническая постановка](SV-C016-013-message-status-reactions.md).
Lamp/vegetable/Martyr/idle rules локализованы в SV-local `messages/reactions.h`.
В app step остался один post-apply вызов после mandatory delivery. Модуль
получает явные borrowed dependencies и не зависит от app/UI. Header-only
реализация сохраняет существующие standalone source lists без новой link
зависимости. Пять полей состояния имеют одного владельца; публичные плоские
поля `SvAppView` формируются как snapshot, актуальный и при observer callback
из local ingress. Close/failure/open сохраняют reset semantics.

Сохранены raw wire до highlighting, packet-only triggers, complete input order,
Martyr same-value occurrences, idle pending/confirmed disposition, emit-before-
selective-ack и соседние body/form effects. Name highlighting, topline,
timestamps и delivery не перерабатывались. Изменены `app.[ch]`, новый header
и минимальные assertions в existing `tests/sv/messages.c`.

## Подтверждение исправления

Для R1 исторический probe, утверждавший ошибочный actual, сохранён. Отдельная
scratch копия с правильным ожиданием unread0 сначала получила RED: после
`Target selected.` UI возвращал1, assertion завершил процесс exit134.
После исправления два скрытых сообщения дают видимых60/raw62/unread0.
Следующее видимое даёт1, повторный draw сохраняет1, два одинаковых видимых
occurrences увеличивают счётчик ещё на2. Anchor, End/latest/following,
независимость источников и active-mode click проверены тем же production UI.

Адресный GREEN сначала связан с двумя изменёнными production objects и
baseline остальных объектов; затем оркестратор повторил его с **общими126
актуальными production objects обоих исправлений**. Оба GREEN завершились0.
SDL использовал `tests/sv_test_display.py --mode headless`, dummy video/audio,
software renderer. Это local production ingress/UI проверка конкретного
дефекта, не запись физических нажатий и не отдельная постоянная suite.

N1 — сохраняющий поведение рефакторинг. Existing message cases и добавленные
assertions прошли на старой и новой реализации. Проверены обе idle text
ветки, rejected disposition без notice/ack, актуальность snapshot во время
local publish, packet vegetable/local exclusion и close/open reset. Existing
lamp, Martyr, raw notes/formatted clone и selective FIFO ack cases сохранены.
Искусственное функциональное падение для N1 не создавалось.

## Финальные проверки общей версии

| Проверка | Результат |
| --- | --- |
| Linux `make -C src -f makefile.sv -j4 tomenet-sv` | PASS, strict warnings |
| Existing `python3 tests/sv_message_checks.py` | PASS, ASan/UBSan/LeakSanitizer вне sandbox |
| Existing `tests/sv/c016-messages.c` + production history/recall, strict C11 | PASS, ASan/UBSan/LeakSanitizer вне sandbox |
| Адресный unread UI probe на общей сборке | PASS, исходный симптом и transitions |
| Existing actual local-server scenario | PASS,23 шага, small/OpenGL, Xvfb/dummy audio |
| Независимый R1 review | Подтверждённых findings нет |
| Независимый N1 review | Подтверждённых findings нет |

Серверный сценарий прошёл настоящий account/birth/MOTD/preparation/live путь,
истории/поиск/regex/source switches, resize, overview parent, длинную историю,
scrollbar/unread/latest и preference/clone delivery. Сервер и scripts не
изменялись. Запуск изолирован network namespace и свежими profile/library;
original save/data не копировались, внешний network недоступен. Все23 steps
завершены, `clientExitCode=0`, `sourceChangedDuringRun=[]`; тестовый сервер
штатно остановлен SIGTERM после клиента и reaped. Это Linux Xvfb/Mesa OpenGL,
а не проверка реального GPU, Wayland или рабочего дисплея.

Build manifests связывают integrated UI probe и server observer с текущими126
objects, текущими source hashes и executable. Несовпадений нет. Четыре canonical
JSON имеют прежние hashes; denominator9/28 и registry не менялись.

## Evidence и воспроизведение

Каталог `.scratch/sv-c016-review-fixes-2026-12-01/`:

- [verification.json](../../../.scratch/sv-c016-review-fixes-2026-12-01/verification.json)
  и [точный diff этих исправлений](../../../.scratch/sv-c016-review-fixes-2026-12-01/implementation.diff)
  относительно сохранённого начала работы;
- [R1 implementation](../../../.scratch/sv-c016-review-fixes-2026-12-01/unread/implementation.md),
  [RED](../../../.scratch/sv-c016-review-fixes-2026-12-01/unread/red.log),
  [integrated GREEN](../../../.scratch/sv-c016-review-fixes-2026-12-01/unread-integrated.log);
- [N1 implementation](../../../.scratch/sv-c016-review-fixes-2026-12-01/reactions/implementation.md),
  before/extended-before/after logs и verification рядом;
- [Независимый R1 review](../../../.scratch/sv-c016-review-fixes-2026-12-01/verify-unread/review.md),
  [независимый N1 review](../../../.scratch/sv-c016-review-fixes-2026-12-01/verify-reactions/review.md);
- [message core](../../../.scratch/sv-c016-review-fixes-2026-12-01/message-core-final.log),
  [recall core](../../../.scratch/sv-c016-review-fixes-2026-12-01/recall-core-final.log);
- [actual-server command](../../../.scratch/sv-c016-fixes/server/r1/command.json),
  [client trace](../../../.scratch/sv-c016-fixes/server/r1/client-stderr.log),
  [linked object manifest](../../../.scratch/sv-c016-fixes/server/r1/build.json).

```sh
make -C src -f makefile.sv -j4 tomenet-sv
python3 tests/sv_message_checks.py
python3 tests/sv_test_display.py --mode headless -- .scratch/sv-c016-review-fixes-2026-12-01/unread-integrated
python3 .scratch/sv-c016-fixes/server/build.py
SV_C016_REAL_RUN=rNEW SV_C016_LAYOUT=small SV_C016_RENDERER=opengl python3 tests/sv_test_display.py --mode virtual -- python3 .scratch/sv-c016-fixes/server/launch.py
```

Для сервера заменить `rNEW` свежим `r` + числом, не перезаписывая r1. Для
повторного UI probe сначала собрать его из текущих объектов: exact argv
сохранён в `unread-integrated-build.json`. Sandbox ограничения LSan/Xvfb/network
namespace требуют того же разрешённого невидимого запуска, не перехода
на desktop. Исходники и тесты после freeze не изменялись.

Production изменения ограничены SV. Новых постоянных suites, broad matrix или
legacy/common изменений нет. C028/C029/C032/C042/C053/C055/C061 и остальные
поздние владельцы сохраняют прежние границы. Пользовательская приёмка и
canonical registration остаются отдельными действиями.

Существующий code graph обновлён после source freeze:
[graph-update.log](../../../.scratch/sv-c016-review-fixes-2026-12-01/graph-update.log),
exit0,15288 nodes/46083 edges. Это AST update исходников; semantic graph новых
документов не заявляется обновлённым. Предупреждения parser о macro-heavy
источниках не подменяют результаты strict compiler и source review выше.
