# SV-C016-005 — Recall и important: чтение, навигация, закрытие

Статус: accepted — пользователь принял текущий проверенный Linux scope, 2026-12-01.
Labels: enhancement, ready-for-agent

Owned outcomes: `capability.messages.{recall,important}-{read,navigate,close}`
(6 IDs, по result/lifecycle/allocation-checks). Зависимость: bounded history 001,
classification 004; native presentation — 008, search — 006.

## Работа

1. Реализовать production interaction для обычного recall и important recall по
   `src/client/c-xtra2.c:do_cmd_messages/do_cmd_messages_important`. Important
   включает baseline chat и marked important; это самостоятельный источник,
   он не тождествен вкладке chat. Сохранить фильтрацию/порядок/форматирование и
   display bundling, не менять stored occurrences.
2. Line/page/top/bottom, horizontal offset, `#` jump-to-line и применимые bindings должны работать
   на semantic history source. Обновления сети продолжаются при открытой истории;
   позиция чтения не теряется от новой строки, eviction, resize или UI recreation.
   Держать stable identity/snapshot по ADR-0004 без dangling pointers в кольцо.
   По принятому retention Q7 при eviction anchor перейти к oldest retained с
   notice; не pin history бесконечно. Normal display bundling и important без
   bundling остаются разными owner правилами.
3. Открытие/закрытие доступны через semantic actions и normal/roguelike bindings
   (Ctrl+P — все сообщения, Ctrl+O — чат и важные, решение 2026-11-30).
   Выбор All/Chat/No chat в единственной постоянной панели не меняет эти sources.
   Esc закрывает interaction и возвращает действительного
   caller с его input/macro queue policy; отмена search сначала возвращает recall.
   Уточнение пользователя 2026-11-30: в native UI Ctrl+P/Ctrl+O выбирают
   All/Chat + important также внутри открытой истории, включая другой query.
   Вторая история не создаётся. При смене источника draft/query сбрасываются;
   повторный выбор текущего источника сохраняет просмотр. Переход по страницам
   остаётся на PgUp/PgDn и остальных legacy navigation bindings.
   Legacy core paging по Ctrl+P/Ctrl+O (c-xtra2.c:509–512,927–931)
   сохраняется в core, но перехватывается native выбором источника.
   Никакой universal cancel reply или gameplay command из history navigation.
4. Подключить существующий C014 history/final-review parent, сохранив его
   lifetime при close/disconnect/quit. Будущий C032 death/final-review caller
   получает явный seam, его later actual evidence не объявлять выполненным.
   Чтение process recall после relog не доставляет старые effects в новую сессию.
5. Сохранить явные child continuations: `:` chat — C028, `f/F` dump — C029,
   Ctrl-K copy — C042, Ctrl-T screenshot — C061. Отмена/результат возвращают
   к тому же recall owner. Полные поздние consumers здесь не реализуются;
   отсутствие actual clipboard/chat/export/capture отмечается pending.

## Готовность и минимальная Linux проверка

Через production app/interaction проверить оба владельца, порядок/filters и
bundling, line/page/bounds/horizontal navigation, append при scrolled view,
cancel/close→actual gameplay или C014 final parent. Переиспользовать один
bounded сценарий для eviction, redraw и stale generation без новых suites.
Native достижимость и UX принимает 008; готовность interaction не равна готовности
этих native outcomes целиком. Нет test-only реализации history.

UI режимы определены пользователем в [Q1](questions.md#q1--доступ-к-important-в-messages-primary),
2026-11-30: две истории в оформлении окон макета и одна постоянная панель.
Q1 и Q2 больше не блокируют008: поиск legacy встраивается в окно обеих историй
по отдельному решению пользователя2026-11-30.
Только необходимые production core checks; расширение согласуется. Linux
обязателен, Windows deferred; SDL automation невидимо. Реализация/PASS не заявлены.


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
