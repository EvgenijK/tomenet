# SV-C014-009 — единый quit/close и освобождение сессии

Статус: accepted — Linux quit/close; export/final-review consumers позднее, 2026-11-20.
Labels: enhancement
Owned ID: `capability.session.quit` (3 obligations).
Зависимости реализации: 006 и интеграции 001–004; общий close используется 007/008.

## Работа

1. Ctrl-Q и системный window close направить в один semantic quit owner.
   Сверить применимые `Input_loop`, `quit_hook`, quit/retry и double-Ctrl-Q ветки
   baseline. Не приравнивать завершение bounded test frames к пользовательскому
   quit. Причина закрытия и решение retry/application exit сохраняются явно.
2. Сначала прекратить команды текущего поколения и отозвать continuations,
   controls, waits, pending input/provider callbacks; затем освободить socket,
   session и borrowed resources по ownership. Cleanup повторно безопасен,
   старый cleanup не повреждает новую session. Application resources/Lua owner
   уничтожать лишь при application exit; reconnect сохраняет их lifetime.
3. Выполнить 001: history save независимо от optional export, once-only account
   finish; родитель optional exit-log child возвращается к своему quit/relogin
   при success/cancel/error. Без C016/C029 оставить child flow явно pending,
   не создавать fake exporter и не делать обратный prerequisite C014→C029.
4. Сохранить явную policy exit-unsaved: exit не запускает CFG/OPT autosave.
   Слово profile в canonical quit не является разрешением записывать настройки.
   Ошибка history save видима; обязательная cleanup не теряется.
5. Disconnect/malformed/overload возвращают понятную причину lifecycle owner
   согласно ADR-0006. Полные death/retire/final review screens принадлежат C032;
   здесь предусмотреть безопасный parent continuation, не реализовывать их UI.

## Готовность и минимальная проверка

Через production quit action/window-close проверить один и тот же close,
повторный close и закрытие во время PAUSE/request/pending send, no stale submit,
actual history bytes и отсутствие CFG/OPT writes. Проверить сохранение
application owners на relog и окончательный release на exit. Parent/child
pending пределы из 001 фиксируются отдельно; наличие parent не принимает export.
Trace: `obligation.session.quit.{result,lifecycle,allocation-checks}`.


## Обязательная сверка с макетом

Изменяемые этой задачей native surfaces и lifecycle переходы обязательно
сверить по [visual acceptance C014](visual-acceptance.md), совместно с 010/011
на том же production consumer. Сохранить реальные кадры/применимый reference,
проверить отсутствие stale HUD/перекрытий и закрыть свои findings на final build.
Отсутствующий в макете UI не объявлять согласованным по предположению.
Существующий core PASS не заменяет visual acceptance; без неё visual часть
задачи остаётся pending. Не дублировать всю login/map suite.

## Ограничения и evidence

Изменения преимущественно в SV, без необязательного legacy/shared refactor.
Следовать [source contract](source-contract.md), ADR-0001–0006 и
[AGENTS](../../../AGENTS.md). Только необходимый минимум core-проверок через
production-путь на Linux; расширение набора заранее согласовать. Автоматические
SDL запуски — по [tests/README.sv.md](../../../tests/README.sv.md), через штатные
entry points либо `tests/sv_test_display.py`, без рабочего дисплея и звука.
Windows/MinGW/Wine deferred. Не создавать отдельную тестовую реализацию поведения.
Записать callers, revision/build, commands, expected/actual и pending limits
в evidence C014; план задачи не означает implementation/PASS или приёмку.


## Comments

2026-11-20 — по поручению пользователя запущены агенты реализации и независимой
проверки. Работа выполняется; implementation/runtime/visual PASS пока не заявлен.

2026-11-20 — результат реализации и независимой проверки: Actual local QUIT, BP, early close, history failure, mouse reason controls и once-only cleanup проверены. Full export/death review остаются поздними.
[Итоговое evidence C014](../../sv-c014-evidence.md) содержит команды,
final source/build/captures и проверенные/непроверенные границы.


## Приёмка пользователя — 2026-11-20

Принято в составе [C014](../../sv-stage-c014-acceptance.md) по прямому решению
пользователя. Исторические evidence и пределы проверок сохраняются; поздние
consumers и canonical runtime registration не объявляются выполненными.
