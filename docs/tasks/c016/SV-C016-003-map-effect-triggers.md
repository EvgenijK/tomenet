# SV-C016-003 — message и sound triggers визуальных эффектов карты

Статус: planned, 2026-11-13.
Labels: enhancement, ready-for-agent

Integration follow-up C007/C013, новых owned IDs нет. Зависимости: настоящий
ordered message/SOUND consumer и session map/effects owner C013.
Не prerequisite core C013 и не полный план C016/C055.

## Работа и готовность

1. При переносе реального message consumer сохранить
   `Receive_message`/`HCMSG_LIGHT_FAINT` → lamp-fainting с baseline
   `no_lite_fainting` policy. Вызывать existing `sv_map_effects_lamp` на
   semantic transition; read/draw не запускают trigger повторно.
2. Согласовать narrow visual projection `Receive_sound` → lightning с
   соответствующим SOUND decoder owner: category, volume, weather/ambient vs
   misc, no_weather/disable_lightning и подавление visual в применимом context.
   Полный audio playback остаётся C055; если SOUND ещё недоступен в C016,
   branch явно pending с backlink, а не успешный no-op.
3. Сохранить порядок complete input→trigger→next, generation/cancel и
   actual terrain под effect. Partial packet не запускает trigger.
   Weather sound intents идут в named recipient/drain C013-004, с отдельным
   audio disposition; primitive/tick evidence не принимает реальную доставку.
4. При реализации добавить только необходимый case в existing production-core
   checks message/sound consumer; связать evidence C007/C013. Не создавать
   отдельный simulator или broad suite. Windows/MinGW/Wine deferred,
   обязательная платформа Linux; расширение checks согласуется.

Основа: `src/client/nclient.c` (`Receive_message`, `Receive_sound`),
`src/client/sv/session/map-effects.[ch]`,
[C007 evidence](../../sv-c007-evidence.md),
[C013 source contract](../c013/source-contract.md).
