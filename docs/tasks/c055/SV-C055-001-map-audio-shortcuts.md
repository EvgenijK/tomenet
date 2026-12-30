# SV-C055-001 — Audio shortcuts overview и invalid-input bell locate

Статус: planned, 2026-11-21.
Labels: enhancement, ready-for-agent

Компактная интеграция C055 live audio owner с существующим C015 overview.
Новых capability IDs, allocation или полного плана audio этот follow-up не
создаёт. Использовать existing `capability.audio.master` и применимые C055
audio obligations; startup resource snapshot не подтверждает live toggle.

## Основание и production seam

В behavior baseline `src/client/c-cmd.c:759–764`, `cmd_mini_map`, под
`USE_SOUND_2010`: Ctrl-C и Ctrl-X вызывают `toggle_music(FALSE)`, Ctrl-N и
Ctrl-V — `toggle_master(FALSE)`. Комментарии `//rl` отмечают aliases, но эти
ветки не проверяют `rogue_like_commands`: все четыре байта разрешены в обоих
keysets при применимом SOUND build. Не вводить отсутствующий rogue-only gate.
В `cmd_locate` таких toggle branches нет: этот ticket не добавляет их туда.

`src/client/c-util.c:18419–18433` меняет соответствующий requested switch,
сообщает Audio/Music ON/OFF с quiet/master-off qualifiers и вызывает mixing
recipient. В SV `app.c:758–770` отправляет overview keys только map interaction;
`settings/audio.h` предоставляет startup owner, но ещё не live reconfigure.

## Работа и готовность

1. В actual overview input context после применимого binding/macro resolution
   доставить четыре команды в общий live audio recipient C055. Использовать
   существующие requested/effective config и mixing owner, не второй mixer или
   вызов legacy globals. Music и master меняются независимо, один раз на принятую
   occurrence; macro completion/redraw не повторяют действие.
2. Сохранить SOUND availability, source-defined aliases и обратную связь,
   включая quiet mode и music-on при master-off. Optional no-device/disabled
   degradation не разрывает session и не выдаёт ложное effective playback.
   Ветка без sound не объявляется успешным toggle. Не подменять эти команды
   audio-menu shortcut или универсальным reload аудиопаков.
3. Overview остаётся текущим parent: mode, полученные rows, selector/marker,
   offsets и focus сохраняются. Toggle не отправляет MAP/LOCATE, не паниует и
   не закрывает карту. При server request/pause ввод получает актуальный owner;
   stale input после close/relog не меняет состояние чужой session.
4. Изменение live switches не выполняет CFG/OPT autosave. Согласовать recipient
   с [C049](../c049/README.md) и остальными C055 live effects, сохранив explicit
   Settings Save и независимый application lifetime audio resources.
5. Подключить audible feedback invalid locate key: `c-cmd.c:817–821` вызывает
   `bell`, `c-util.c:1938–1963` использует `ring_bell`, при применимом SOUND SDL3
   сначала `sound_bell`, затем предусмотренный output fallback при `!quiet_os`.
   Сохранить эти availability/fallback gates, master/category effective audio
   state и optional failure policy. Это feedback существующего invalid-input
   action, не новая команда и не основание закрывать locate. Keyboard queue
   flush остаётся [C015-009](../c015/SV-C015-009-native-map-input.md), полный
   macro-tail abort — C053; они выполняются независимо от audible availability.

В existing production input/audio check добавить только недостающее: настоящий
overview gesture → изменение music/master и feedback, aliases при обоих
keysets, SOUND unavailable branch и once-only/lifecycle case. Проверить фактический
mixing decision через production owner; одни config counters не принимают flow.
Один продолжающийся selector/pan после toggle подтверждает сохранение parent.
На том же production invalid-locate recipient проверить решение bell/no-bell
и fallback при ring_bell/quiet_os/доступности pack без реального звука: effective
production decision с dummy/disabled output не подменяется fake callback PASS.
Existing audio/file tests не дублировать; full audio/renderer matrix и новый
standalone harness не требуются. Только необходимый минимум Linux core checks;
расширение согласуется по [AGENTS](../../../AGENTS.md), Windows deferred.
SDL проверки только невидимо по [tests README](../../../tests/README.sv.md),
без звука на рабочем экране и без пользовательского профиля.

Backlinks: [C015](../c015/README.md),
[overview interaction](../c015/SV-C015-002-overview-interaction.md),
[native integration](../c015/SV-C015-005-native-integration.md),
[macro runtime](../c053/SV-C053-001-preference-runtime.md).
Evidence фиксировать в C055 с конкретными production callers/build и результатом;
историческое scoped evidence C015 сохраняется и не становится audio PASS.
Реализация и runtime PASS этой задачи не заявлены.
