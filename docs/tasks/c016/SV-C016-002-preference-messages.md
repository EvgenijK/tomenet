# SV-C016-002 — Реальная доставка load-time messages

Статус: accepted — пользователь принял текущий проверенный Linux scope, 2026-12-01.
Labels: enhancement, ready-for-agent
Тип: обязательная поздняя интеграция принятого C004; не новые capability IDs.

C016 подключает `#:` preference effects к настоящему normal/chat presentation
и historical occurrence source. Существующая задача C003 recall/file effects
сохраняется и используется для общей однократной доставки.
C004 `preferences.load.result/failure-lifecycle/allocation-checks` получают здесь
message caller evidence; loading/parser allocation остаётся у C004.

## Production seam и работа

1. В `settings/preferences.h` эффект `SV_PREF_MESSAGE` содержит уже подготовленные
   bytes, `chat`, source/line и generation. Подключить его из application assembly
   к семантическому локальному message ingress и существующему C016 recall/live
   маршруту, не к renderer и не к `Send_msg`. Marker253 задаёт локальный chat
   route; colour255 и literal braces после decoding не преобразовывать повторно.
2. Принять startup/global эффекты из owner `login/native-run.c` и character/reload
   эффекты из session owner, связанного [C011](../c011/README.md)/
   [C014](../c014/SV-C014-002-preference-lifecycle.md). Сейчас startup только
   сообщает retained counts и затем отменяет effects; это не показ сообщения.
   До session handoff нужен пригодный application recipient либо явная передача
   pending occurrence, без потери bootstrap messages и без replay на retry.
3. Создавать одну semantic occurrence на одну load-time message запись. Два
   одинаковых легитимных `#:` остаются двумя occurrences. Recall/search/redraw,
   перестройка UI и inspection `sv_preferences_effect` не повторяют сообщение
   или C003 clone/notes effects. Source bytes/order и normal/chat routing
   сохраняются независимо от шести строк live feed.
4. Согласовать acknowledge с другими recipients: `clear_effects` удаляет весь
   batch и action queue, поэтому message completion не уничтожает ещё не принятые
   option/actions. Старое поколение не добавляет сообщения в новую сессию.

## Минимальные Linux проверки и завершение

Production startup и существующий file-load→message ingress доставляют normal
`#:` с colour/literal brace и chat `{+` payload в реальный message model;
проверить exact route/content, порядок двух одинаковых occurrences и последующее чтение recall. Redraw/observer
и retry не увеличивают число occurrences/sink writes. Отмена до доставки и stale
generation не меняют новый model; action/option эффекты соседнего batch сохраняются
для их получателя. Не создавать отдельный test-only message consumer.

Готовность C016 этой связки: native application/session assembly действительно
показывает/сохраняет сообщения доступного production load и проходит lifecycle
проверку. Pending counter, тестовый callback и parser byte snapshot не являются
таким evidence. C044/C054 обязаны позже проверить свой actual explicit-load UI
вместе с этим recipient; C052 — сообщения реальных later/form reloads. Эти
будущие caller regressions не являются gate C016, и новый обратный prerequisite
на macro orchestration/runtime не вводится.

## Статус C004 и ограничения

C004 и задачи 001–004 приняты и завершены решением пользователя 2026-11-09;
эта поздняя интеграция и её необходимые исправления обязательны в текущем этапе,
но не блокируют и не переоткрывают C004 автоматически. [C004 evidence](../../sv-c004-evidence.md)
сохраняет границу проверенного core и отсутствовавших consumers. Три canonical
C004 IDs, conditions и девять obligations остаются в [snapshot](../c004/coverage.json);
эта задача не переносит allocation и не повышает canonical runtime statuses.
Результаты нужны приёмке своего этапа; обратная ссылка в C004 evidence допустима
для трассировки, не является gate его состоявшейся приёмки.

Только минимально необходимые Linux core checks через production путь; расширение
проверок согласовать по [AGENTS](../../../AGENTS.md). Windows/MinGW/Wine deferred.
Не создавать новый harness, general fault framework или полную visual matrix.
Изменения SV-local; соблюдать main-thread ownership, явные связи и generation
lifetime из ADR-0002/0003/0005/0006. Это план: реализация и PASS этой связки не заявлены.

## Comments

### Уточнение ingress — 2026-11-27

Baseline `#:` идёт прямо в `c_msg_print`, обходя `Receive_message`. Общий local
route сохраняет history/clone disposition, но не должен автоматически запускать
packet-only private-note continuation или `HCMSG_LIGHT_FAINT` reactions.
Transport source и local source различимы в semantic ingress, без повторного
decoding уже подготовленных payload. Новый startup/native host C014 уже существует;
использовать его lifecycle, не возвращаться к историческому LIVE_HANDOFF-only пути.

### Production recipient — 2026-11-30

`login/preparation.c` доставляет application и character `SV_PREF_MESSAGE` через
`sv_app_local_message` до live adoption. Подтверждение меняет только original
source/index bitmap сообщения; ACTION/OPTION и action queue сохраняются другим
recipients. Application bitmap переживает retry в application-owned flow.
`SV_PREF_OPTION.option_previous` позволяет восстановить исходные значения и
пройти ordered batch: clone flags до/после # выполняются в исходном порядке,
а не по одному итоговому snapshot. Общий parser или `clear_effects` для этого
не дублируются/не вызываются.

Local ingress сохраняет prepared marker253/colour/literal braces, history и clone;
packet-only notes/name/lamp reactions не выполняются. [Core check](../../../.scratch/sv-c016/ingress-core/README.md)
пропустил настоящие загруженные PRF payloads через production local ingress и
проверил normal/chat bytes, сохранность соседних OPTION/ACTION и queue. Actual
startup/application/character caller проверяет финальный native прогон основного
агента; это evidence отдельно от этого core результата. C044/C052/C054 explicit
load/reload callers по-прежнему своим этапам.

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
Предыдущий статус перед приёмкой: implemented — local recipient и ordered preparation delivery; финальное native evidence отдельно, 2026-11-30.
