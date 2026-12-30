# SV-C016-003 — message и sound triggers визуальных эффектов карты

Статус: accepted — packet lamp; SOUND→lightning остаётся pending C055, 2026-12-01.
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

## Comments

## Production status — 2026-11-30

`app.c` связывает complete packet `HCMSG_LIGHT_FAINT` с существующим
`sv_map_effects_lamp(...,30)` и effective `no_light_fainting`. Сопоставление идёт
по original wire payload; local #/status prints и read/draw этот trigger не
исполняют. `HCMSG_VEGETABLE` сохраняет semantic insanity-death marker для C032.

SOUND остаётся framed temporary-passive input без actual audio/visual recipient;
SOUND→lightning и C055 playback не объявлены проверенными или успешным no-op.
Existing effects primitive evidence не закрывает эту ветку.

Адресный `packet_lamp_trigger` в existing `tests/sv/messages.c` теперь проходит
настоящий app decoder→effects путь: local print и `no_light_fainting=true`
не меняют lamp colour; partial packet ничего не запускает, complete packet
меняет применимый map colour53, read/view после снятия эффекта не запускает
его снова. Этот case прошёл в общем ASan/UBSan core прогоне; полного SOUND/audio
или нового timeline suite он не заявляет.

## Приёмка пользователя — 2026-12-01

Задача принята в составе C016: [решение](../../sv-stage-c016-acceptance.md).
Поздние consumers и canonical registration сохраняют отдельные границы.
Предыдущий статус перед приёмкой: partially implemented — packet lamp trigger; SOUND→lightning pending C055, 2026-11-30.
