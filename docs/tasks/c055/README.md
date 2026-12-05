# C055 — Audio: live preference effects

Статус: planned, 2026-11-09. Компактное обязательное дополнение к C055,
не полный план всех audio outcomes.

| Задача | Результат |
|---|---|
| [SV-C055-001](SV-C055-001-map-audio-shortcuts.md) | Ctrl-C/N и Ctrl-X/V overview, invalid-input bell locate через live audio owner с applicable gates и сохранением map parent |
| [SV-C055-002](SV-C055-002-message-audio-callers.md) | Message attention, bell поиска в истории и actual idle mute disposition для C016 |

Caller [C015](../c015/README.md) обязателен задаче 001; startup pack load и
предыдущие scoped map checks не подтверждают audio shortcuts.

## Production seam и работа

[C049](../c049/README.md) связывает доступные audio consumers с option values
и `SV_PREF_OPTION` occurrences. `SvPreferences` сохраняет exact slots, source,
`in_game`/generation и каждое assignment, включая прежнее значение; current
startup audio owner — `src/client/sv/settings/audio.c`. При реализации C055
подключить ещё отсутствующие live audio recipients к тому же application/session
контракту через реальные audio commands/state, без второго PRF parser.

Сохранить source-defined branches `src/client/c-util.c:check_immediate_options`:
`shuffle_music`/`play_all` требуют refresh и при same-value assignment, но лишь
при исходных `music_next == -1` и in-game gates. Остальные paging/SFX/music keys
имеют собственные потребители и availability; не заменять их универсальным
reinitialize и не генерировать sound при каждом assignment. При выполнении
своего live audio lifecycle C055 завершает соответствующий combined
preference→audio flow, в том числе startup intent, удержанный C011/C014.

Actual unavailable/disabled/no-device результат сообщается по audio contract;
requested/effective state не подменяется успешным parser snapshot. Отмена/смена
сессии исключает stale refresh, redraw не повторяет effect. Общий consume/clear
согласовать с message/action recipients. Это обязательство C055, не новый
prerequisite C049→полный C055 и не gate уже проверенных initial/current consumers.

## Минимальные Linux проверки и завершение

Через настоящий live audio owner применить нужную X/Y запись и same-value
повтор, проверить actual refresh/playback decision и исходные blocked/allowed
gates. Пройти только относящийся unavailable/disabled/device и generation/cancel
case действующего consumer; не создавать новую audio matrix или mock runtime
ради PASS. Проверять фактический результат production audio path, exact slot/
event order и requested/effective distinction, без CFG/OPT autosave.

Связка завершена при подключённом live recipient и реальном combined flow
с C049/preference occurrences; parser, retained effect или metadata pack load
не заменяют audio execution evidence. Необходимые corrections выполняются C055.

C004 принят и завершён решением пользователя 2026-11-09. Эта связка и необходимые
исправления обязательны своему позднему этапу, не переоткрывают C004 автоматически.
Его три IDs, conditions и девять obligations сохраняют canonical allocation
и statuses; [C004 snapshot](../c004/coverage.json) не переписывается. Evidence
хранится здесь; backlink в C004 optional для трассировки, не gate его приёмки.
Только необходимый минимум Linux production core checks по [AGENTS](../../../AGENTS.md),
расширение согласовать; Windows/MinGW/Wine deferred. Новые suites, full plans,
harness и общие матрицы не вводятся. Реализация и PASS этой связки не заявлены.


## Отложенная приёмка C012 — 2026-11-13

Статус: deferred acceptance, не выполнена. Связки **C012-DA-10** из [реестра C012](../c012/deferred-acceptance.md).

При live audio owner проверить source-defined idle auto-mute/unmute music/weather и сохранение пользовательского mute state. PKT_IDLE не означает gameplay Resting. Retained occurrence C012 сам по себе не подтверждает выполненную аудиореакцию.

Это отложенная приёмка результата C012 при consumer этого этапа, не изменение canonical ownership/allocation/prerequisites и не полный план этапа. Evidence и необходимые исправления фиксировать здесь с обратной ссылкой в реестр. Техническая часть C012 не ждёт этой проверки; её собственные core/semantic обязательства сохраняются. Реализация/PASS этой связки не заявлены. Только scoped Linux проверки; расширение suite отдельно согласуется, Windows/MinGW/Wine deferred.


2026-11-20 — Live audio consumer должен заменить временные SFX_VOLUME/SFX_AMBIENT/MUSIC заглушки C014. Они не выполняют playback, volume ramps и связанные timing effects. Успешный вход не подтверждает audio outcome и не меняет его canonical статус. См. [контракт временного приёма](../c014/startup-receive-exceptions.md).
