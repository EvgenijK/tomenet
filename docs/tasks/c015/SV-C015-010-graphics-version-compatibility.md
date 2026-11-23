# SV-C015-010 — совместимость графики с версией peer при startup/live

Статус: **accepted — Linux core/native в проверенных границах**, 2026-11-23.
Labels: bug

Задача текущего C015, найденная при [сравнении мировой карты](parity-audit.md).
Решение пользователя2026-11-21: новые доработки принятого этапа записываются в
текущий этап. C011/001–006 остаются принятыми; новых задач и работ в C011 нет.
Исправление затрагивает actual preparation и текущий live resource consumer SV,
не меняет canonical ownership, не добавляет IDs/obligations и не переписывает
историческое evidence принятого core.
Реализация подготовлена после root review технического решения. Focused core
и адресные existing preparation/map consumer проверки прошли, включая
обязательный независимый просмотр actual software/OpenGL кадров.

Техническое решение перед реализацией:
[compatibility owner, resource stack и проверки](technical-solution-010.md).

## Источник и разрыв

SDL3 `src/client/c-init.c:4256–4268` после получения server version применяет
startup compatibility: peer<4.8.1 → graphics0; при peer<4.9.2.1 requested
dual-mask2 → standard1. Остальные supported режимы сохраняются.
Live counterpart `src/client/c-util.c:14201–14212` отклоняет unsupported mode
перед отправкой/публикацией. Правило уже закреплено в
[settings policy](../../capabilities/settings-policy.md#main-cfg-schema-and-scalar-defaults)
(`settings-policy.md:85`, graphics/graphic_tiles server gate).

SV `src/client/sv/login/flow.c:409–413` передаёт configured graphics mode
напрямую в `sv_login_set_rendering`; `sv/protocol/login.c:355–364` допускает0..2
без peer version gate. `:621–627` возвращает тот же mode в startup config,
`sv/login/preparation.c:80–96` переносит его в payload, decoder/effects и native
resources. `sv/settings/graphics.c:226–242` готовит requested mode без версии
peer. `sv_login_create:186–191` не исключает старые версии общим modern-only
cutoff. В результате single-mask wire gate decoder не означает совместимый
effective resource/mode stack.

Не копировать undefined background старой комбинации в C015001: SDL3 штатно
не принимает effective dual-mask с pre4.9.2.1 peer. Это preparation omission,
а не дополнительное требование к row decoder.

## Работа и критерии готовности

1. Разрешить actual effective graphics mode после получения peer version и
   до PLAY/setup/report/mappings, сохранив baseline:

   | Peer version | Requested graphics | Effective startup mode |
   |---|---|---|
   | <4.8.1 | 0/1/2 | 0 |
   | >=4.8.1 и <4.9.2.1 | 2 | 1 |
   | >=4.8.1 и <4.9.2.1 | 0/1 | requested |
   | >=4.9.2.1 | 0/1/2 | requested |

2. Definitions, graphics overrides/PRF order, resource report, transfer width,
   startup prefix/map decoder, effective effects options и native resources
   должны описывать один effective mode. Одна правка отправленного числа не
   завершает задачу. Подготовить совместимый stack existing resource APIs до
   публикации preparation payload; частичная ошибка не оставляет mixed mode.
   Обычные startup resource fallback/error результаты остаются наблюдаемыми.
3. Сохранить **requested** profile graphics/tiles/font refs; downgrade относится
   к данной session/effective state. Не менять CFG и не выполнять autosave.
   Диагностика объясняет effective fallback; новая session с supported peer
   снова рассматривает requested mode. Retry/relog не используют downgrade
   прошлой generation как новый requested choice.
4. Production login → preparation → actual native handoff использует этот же
   результат, включая существующий start-play/birth путь; renderer не вычисляет
   compatibility заново. Не вводить ограничение подключения к старым peers
   вместо baseline fallback, не менять packet version layouts или общий SDL3.
5. Исправить также **текущий live resource path** SV (`login/native-run.c` →
   `sv_login_update_rendering`): перед отправкой/публикацией отклонить graphics
   при peer<4.8.1 и dual-mask2 при peer<4.9.2.1. Сохранить прежние effective
   mode/definitions/report/decoder/resources и явный результат отказа. Не
   подменять startup downgrade принудительной live сменой и не ждать будущего
   Settings UI ради исправления уже существующего пути.
6. [C044-002](../c044/SV-C044-002-product-font-settings.md#graphics-version-compatibility--follow-up-2026-11-21)
   позднее подключает тот же исправленный compatibility owner к продуктовому
   preview/Save/Cancel. Там остаётся consumer regression, а не отложенное
   исправление текущего startup/live gate.

## Минимальная проверка production пути

Адресно дополнить existing focused preparation/resource core cases переходами
на двух version boundaries: graphics off для старого peer, dual→standard для
pre4.9.2.1 и сохранение supported dual. Доказать согласованность actual
report/definitions/payload/decoder/resource mode и unchanged requested config,
не только прямой helper result. На текущем live candidate проверить unsupported
отказ до publication/wire и сохранение прежнего stack; supported update продолжает
работать. Existing handoff/resource check переиспользовать для
affected consumer; без отдельного server simulator, broad suite или полной
renderer/font matrix. При необходимости новой проверки сверх этого минимума
получить согласование по AGENTS.

Runtime old-peer round trip данным source audit не доказан; прежний PASS на
современном peer не закрывает version gate. Evidence новой реализации явно
разделяет source/core/actual peer результат, binary/source hashes и границы.
Для видимых последствий обязательна [сверка с макетом](visual-acceptance.md):
адресно проверить effective graphics/font result и feedback fallback/reject
на actual native consumer, с сохранением текущей карты/selection/focus.
Отсутствие в HTML конкретного compatibility состояния записать как baseline
дополнение, не выдавать за совпавшую browser пару. Переиспользовать existing
wide/small consumer и независимый просмотр затронутых кадров без новой matrix.
Linux обязателен, Windows/MinGW/Wine deferred. SDL запуски только невидимо по
[tests/README.sv.md](../../../tests/README.sv.md), без desktop fallback/звука и
пользовательского профиля.

Источник: [render audit R03](../../../.scratch/sv-c015-parity-2026-11-21/render-audit.md#r03--peer-compatibility-of-graphics-mode-resource-negotiation-owner).

## Финальная проверка оркестратора — 2026-11-21

Адресные Linux build/core/native проверки и обязательная сверка с макетом
прошли; независимые findings закрыты. [Результаты, кадры, команды и границы](../../sv-c015-followup-evidence.md).
Это готовность реализации данной задачи к пользовательскому просмотру,
не canonical registration или принятие всего этапа7/21.

2026-11-23 — [принято пользователем в составе C015](../../sv-stage-c015-acceptance.md).
Исторические pending формулировки выше относятся к моменту соответствующих проверок;
точные поздние consumers и ограничения сохраняются согласно решению о приёмке.
