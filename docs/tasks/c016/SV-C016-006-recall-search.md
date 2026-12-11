# SV-C016-006 — Поиск и подсветка в recall/important

Статус: accepted — пользователь принял текущий проверенный Linux scope, 2026-12-01.
Labels: enhancement, ready-for-agent

Owned outcomes: `capability.messages.recall-search`,
`capability.messages.important-search`, по result/lifecycle/allocation-checks.
Зависимость:001 и005; native controls —008.
Решение пользователя2026-11-30: сохранить логику поиска старого клиента и
встроить её в окно истории нового интерфейса ([Q2](questions.md#q2--представление-поиска)).

## Работа

1. Перенести применимые search/highlight ветки
   `src/client/c-xtra2.c:do_cmd_messages/do_cmd_messages_important` в production
   interaction, сохранив различия owner, case/direction и REGEX_SEARCH.
   Сохранить `/` Find (подстрока без учёта регистра), `=` Mark (подсветка
   целых подходящих строк без перехода, пустой Mark снимает подсветку) и `r`
   для applicable regex. Обход идёт от старейшей retained записи к более новым
   до текущей позиции; повторный запрос может вернуть тот же результат.
   Успешный Find размещает результат ближе к верху с контекстом и устанавливает
   подсветку; отдельную команду next-match не изобретать.
   Disabled REGEX branch не доказывает enabled branch.
2. Работать по правильному retained recall source, не по шести строкам feed
   или HTML demo text. Formatting/control bytes сохраняются у владельца;
   display search/highlight не меняет payload и classification.
3. Failed/cancelled search, invalid regex и отсутствие match оставляют history
   owner живым с корректной позицией; Esc не закрывает одновременно search и
   recall. Новые arrivals, eviction, resize/recreation безопасны и не повторяют
   effects. Stale search result не меняет новый interaction/generation.

## Точность source contract — аудит2026-11-30

`c-xtra2.c:254–306,376–492,675–724,794–910` задаёт отдельные query/mark/mode:

- Matching использует raw formatted строку выбранного owner после его baseline
  filtering/ведущего marker handling. Не нормализовать её в plain visible text
  до поиска. Highlight проверяет горизонтально сдвинутый view, убирает цветовые
  пары для отображения и выделяет всю подходящую строку.
- `/` устанавливает literal mode даже при no-match. Валидный `r` устанавливает
  regex mode даже при no-match; invalid regex сохраняет прежние mark/mode/position.
  `=` меняет mark, наследуя текущий literal/regex mode.
- Regex: POSIX REG_EXTENDED|REG_ICASE, zero-length match отвергается. Текущий
  Linux baseline включает REGEX_SEARCH (`defines-features.h:888`); эту ветку
  принять в применимой сборке, а не объявлять отложенной до другого этапа.
- Пустой literal Find допускается baseline и может перейти к старейшей записи,
  снимая mark; пустой Mark снимает подсветку. No-match сохраняет старый mark
  и позицию, с изменением mode по правилам выше и baseline bell intent.
- Esc из Mark очищает mark; Esc из Find/r очищает query default, сохраняя
  прежние mark/mode/position и открытую историю. Основа: `askfor_aux`
  (`c-util.c:2715,3281,3356`) редактирует буфер in-place. Не заменять это generic
  cancel, который восстанавливает всё.
- При новом открытии interaction query/mark пусты, mode literal. Внутри одного
  просмотра query используется как default следующего ввода; bound79 bytes.
  Это lifetime interaction, а не process retained history.

008 может переиспользовать bounded text editor, но `SvTextField.SV_EDIT_SEARCH`
ищет input history по cyclic wildcard semantics и не заменяет recall search.
Regex storage/resources обязаны быть безопасными; legacy ошибки памяти не
воспроизводятся. Изменение matching или добавление next-match — отдельное
улучшение, не скрытая часть переноса.

## Готовность и минимальная Linux проверка

К existing production recall flow 005 добавить match/case/direction, failed и
cancelled query и адресный enabled REGEX_SEARCH case, если ветка включена в
текущей Linux сборке. Проверить обе history kinds без отдельного search harness.
Последовательность redraw/query не увеличивает число occurrences/sink writes.
В том же минимальном flow различить raw/visible matching, regex→Mark, empty/
no-match и cancel Mark/Find; не создавать отдельную suite или полную permutation
matrix. Описать точные проверенные build branches и pending, без общего parity PASS.

Presentation согласовано в [Q2](questions.md#q2--представление-поиска): запрос,
controls и подсветка внутри окна обеих историй в новом интерфейсе. Q2 закрыт. Минимум
core production checks; расширение согласуется. Linux обязателен, Windows
deferred; SDL automation невидимо. Реализация/PASS не заявлены.


## Реализация core — 2026-11-30

Production SV-local `src/client/sv/messages/history.[ch]` и `recall.c` реализуют
четыре bounded baseline rings и interaction normal/important. Recall хранит
identity anchor и derived age index по revision, возвращает ограниченные копии
строк; не удерживает ring pointers и не исполняет file/audio effects.
Normal owner фильтрует baseline clutter и bundles storage-reused repetitions;
important owner не bundles. Tail следует newest, scrolled anchor переживает
append, при eviction переходит к oldest retained с признаком notice.
Navigation включает line/ten/page/ends/horizontal/goto и context bindings;
поздние chat/export/copy/capture обозначаются явным child result.

Find/Mark/POSIX regex работают по raw formatted owner source, с baseline
oldest→current scan, query defaults/79-byte limit, no-match/mode changes и
разными cancel Mark/Find. Regex resources освобождаются на success/no-match;
invalid mark после mode transition обрабатывается безопасно без unsafe regexec.
Обычное открытие history сбрасывает query/mark/mode, epoch отсекает stale submit.
Horizontal rows передают начальный цвет отдельно от raw tail.

Минимальный production-core case: `tests/sv/c016-messages.c`; unchanged C003
`tests/sv/messages.c` не подменяется. Проверены routing четырёх sources, pointer
и byte pressure, повторные occurrences/storage reuse, independent important
retention, live tail/scrolled anchor/eviction, navigation/goto/horizontal colour,
normal/important bundling, raw/case/repeated/no-match/invalid/zero-length regex,
mark/cancel и stale epoch. Команда (Linux, без SDL/окон):

```sh
cc -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -fno-omit-frame-pointer -g -Isrc/client/sv src/client/sv/messages/history.c src/client/sv/messages/recall.c tests/sv/c016-messages.c -o /tmp/c016-messages-asan
/tmp/c016-messages-asan
```

ASan/UBSan/LeakSanitizer PASS; из sandbox LeakSanitizer завершился ptrace error,
тот же binary успешно проверен разрешённым запуском вне sandbox. Это evidence
модуля, не ordinary native caller, не runtime registry PASS всех obligations и
не пользовательская приёмка. App/native binding и parent continuation принимает
общая интеграция008/009; поздние child consumers остаются своим owners.

## Итоговая интеграционная проверка — 2026-11-30

[Общий evidence C016](../../sv-c016-evidence.md): final actual local server
r9 small/OpenGL и r10 wide/software —16 steps, exit0, sourceChangedDuringRun=[];
production core с ASan/UBSan/LeakSanitizer PASS. Application/character #:
ровно по одному occurrence, clone flags off/on/off дают только среднюю запись;
непотреблённый executable action сохранён. Проверены history/query, filters,
resize и возврат к живому overview/gameplay parent. Поздние callers и границы
registry/пользовательской приёмки остаются явными в отчёте.

## Приёмка пользователя — 2026-12-01

Задача принята в составе C016: [решение](../../sv-stage-c016-acceptance.md).
Поздние consumers и canonical registration сохраняют отдельные границы.
Предыдущий статус перед приёмкой: implemented, Linux core/native verified; поздние callers и пользовательская приёмка отдельно, 2026-11-30.
