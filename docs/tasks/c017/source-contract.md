# C017 — baseline и production seams

Source review трёх агентов, 2026-12-01. Это контракт подготовки, не runtime
evidence. Graphify дал ориентиры; текущее состояние проверено по исходникам,
поскольку граф содержит также исторические `.scratch/` snapshots.

Позднее2026-12-01 production-путь реализован; результат и точные проверенные
границы — в [evidence](../../sv-c017-evidence.md). Таблица gaps ниже фиксирует
стартовое состояние подготовки, а не незавершённые работы после реализации.

Нормативны [CONTEXT](../../../CONTEXT.md), [SV architecture](../../sv-architecture.md),
ADR [0001](../../adr/0001-separate-session-interactions-and-ui.md),
[0002](../../adr/0002-main-thread-state-ownership.md),
[0003](../../adr/0003-explicit-module-connections.md),
[0004](../../adr/0004-revision-based-ui-views.md),
[0005](../../adr/0005-session-scoped-work.md),
[0006](../../adr/0006-errors-and-overload.md). Применять SV isolation и текущие
правила проверок из [AGENTS](../../../AGENTS.md).

## Behavior baseline

| Источник | Обязательное поведение |
|---|---|
| `src/client/nclient.c:7190–7261`, `9047–9066` | Receive AMT/NUM/STR/CFR; typed reply с исходным ID; ABORT без ID |
| `src/client/c-util.c:5058–5156` | AMT вызывает `c_get_quantity(prompt,0,max)`: width10, letters-all, k/M/G, max clamp, минимум0; Escape возвращает0, reply всё равно отправляется |
| `src/client/c-util.c:5159–5274` | NUM: initial predef, signed/factor/all grammar, min/max; out-of-range повторяет ввод с initial predef, не clamps. Escape возвращает0 до bounds |
| `src/client/nclient.c:7214`, `c-util.c:3464` | STR initial редактируется; accepted empty посылает пустую строку; отмена посылает `27,0`. Editor `MAX_CHARS_WIDE-1=159` не совпадает с безопасным wire79 |
| `src/client/c-util.c:3816–3867` | CFR default0 принимает только Y/y/N/n; default1 любой key кроме N/n даёт YES; default2 любой key кроме Y/y даёт NO. Enter/Escape не имеют общего правила отмены |
| `src/client/nclient.c:7227`, `src/server/nserver.c:11326` | CFR default byte только для server >4.5.6.0.0.1; на точной границе и в более старых версиях отсутствует, default0 |
| `src/client/nclient.c:7247`, `c-util.c:1125–1127` | ABORT воздействует только на pending generic request через однократный ESC input; primitive определяет последующий результат |
| `src/server/xtra1.c:10732,11649,11746,12580` | Сервер валидирует ID/type и однократно потребляет свой pending request; клиентский enqueue не означает успех gameplay |

AMT/NUM получают custom server prompt: instant SPACE-all, включаемый legacy
при `prompt==NULL`, здесь не включать. Typed letters/factors после Enter
сохраняются. AMT использует настоящий C005 `SvQuantity` с `all_shortcut=false`.
NUM не подменять quantity с добавленным min: unchanged negative predef —
отрицательное число, действительно пустая строка при negative predef выбирает
`PY_MAX_GOLD`, затем проверяются bounds. Signed factors, ширина10 и восстановление
predef после range error относятся к NUM owner. Undefined C overflow не является
требованием воспроизводить небезопасную арифметику.

ABORT для AMT/NUM приводит к reply0, STR — ESC-string; CFR default1 — YES,
default2 — NO. В strict0 одиночный ESC игнорируется: abort flag потребляется,
запрос остаётся pending до явного Y/N. Это не универсальный no-reply/close.
ABORT без pending ничего не делает; item/spell/direction/pickup не являются
generic request только из-за общего enum/storage. KEY сохраняет контракт A.

Server send availability: `src/server/nserver.c:11260–11360` проверяет версию
подключённого клиента — generic requests после4.4.6.1.0.0, NUM
после4.9.2.1.0.0; это version gates отправителя, а не
основание сдвигать поля decoder. Исходящие AMT/NUM/CFR — type + signed32 ID +
signed32 result (9 bytes); STR — type + signed32 ID + NUL-terminated bytes.
Каждый complete input применяется в порядке, partial input ничего не публикует.

## Стартовое состояние SV и принимающие задачи

Пути ниже относительно `src/client/sv/`; номера строк — ориентиры дерева при
подготовке, не immutable source revision.

| Production seam | Gap / задача |
|---|---|
| `protocol/server-request.c:27,59`, `protocol/protocol.c:184` | Decoder/version/default и typed atomic output уже есть; проверить и точечно довести001 |
| `session/session.c:409,523`, `session/server-request.h` | Sequence, pending и completion уже есть; сохранить current identity и bounded busy disposition001 |
| `input/server-request.c:17,29,57` | Width11/decimal-only и Escape keep-pending временные; заменить AMT/NUM в002 |
| `input/quantity.[ch]` | Production quantity C005; вызвать для AMT, не создавать тестовый parser002 |
| `input/server-request.c:17,61`, `input/text-field.[ch]` | STR editor79 сохраняется по решению Q1; empty/ESC reply различаются; довести003 |
| `input/server-request.c:86–91` | CFR Esc всегдаNO и default только Enter расходятся с baseline004 |
| `app.c:704–783`, `session/session.c:417` | NonKEY abort сейчас silent complete, abort затрагивает все kinds; исправить scope и primitive semantics005 |
| `input/native-input.c:107,159`, `ui/hud.c:954–974` | Text/edit routing есть, UI временный keyboard-only, prompt clipped; native child006 |
| `app.c:157–181`, `input/input.c:159`, `ui/messages.c:76,491` | Map/history parent и fences уже существуют; довести реальный request return005/006 |
| `tests/sv/temporary-interactive.inc:47–52` | Старые assertions Escape keep-pending заменить в рамках002/005; приёмка C014 сохраняется |

STR boundary противоречие уже учтено в [списке улучшений](../../sv-improvements.md#legacy-request_str-предел-редактирования-и-wire-field--2026-11-20).
`src/common/sockbuf.c:552–569` ограничивает `%s`80 байтами, но не гарантирует NUL
для длинной строки: это не корректная truncate79 semantics. Legacy/shared codec
не менять в C017. Safe wire payload≤79 плюс NUL сохраняется; editor policy —
[Q1](questions.md) закрыт пользователем2026-12-01: поле ограничено79 байтами
игровой кодировки при вводе/вставке, NUL дополнительно; draft159 не вводится.
Это согласованное отличие от legacy editor159. Не расширять wire159 без нового
протокольного контракта.

Уточнение receiver review2026-12-01: текущий сервер
`src/server/nserver.c:16214` читает STR тем же `%s`; активная ветка
`Packet_scanf` (`src/common/sockbuf.c:781–828`) при80 non-NUL bytes потребляет
ровно80 и заменяет последний на NUL. Поэтому совместно с текущим sender длинный
ответ фактически превращается в первые79 bytes без обязательного рассинхрона
следующего packet. Утверждение выше относится к отсутствию корректного NUL на
wire, а не к доказанному повреждению этой пары encoder/decoder. Потеря хвоста
без предупреждения подтверждается source; runtime опыт не выполнялся.

## Native presentation и поздние callers

[Принятый child layout](../../capabilities/item-policy.md#children-focus-и-ввод):
поверх current primary в safe area, wrapped question, видимый editor/actions,
сохранение draft/caret/selection/focus при resize. Использовать текущий native
стиль; отдельная generic request HTML scene при аудите не обнаружена, поэтому
не объявлять отсутствующий reference утверждённым. Layout не вводит универсальную
Cancel кнопку и не меняет CFR defaults. Mouse и keyboard вызывают один owner.

C017 проверяет существующие gameplay, C015 overview/locate, C016 history/query
parents и request/pause. Полные item/spell/store parents принимаются в
C021/C022/C024/C027, server-flow outcomes — C035 (wheel AMT/NUM, donation AMT,
mail/repair/quest/guild rename STR/CFR и другие). Actual expanded macro bytes,
flush/completion/wait — [C053001](../c053/SV-C053-001-preference-runtime.md).
Новые chat/settings/copy/capture routes внутри generic request не выводятся из
доступности этих действий у его parent.
