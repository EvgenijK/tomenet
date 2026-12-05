# C017 — вопросы перед реализацией

2026-12-01: агенты сверили canonical9/27, baseline, production seams и child
layout. Единственный продуктовый вопрос о длине STR editor закрыт решением
пользователя: поле ограничивается79 байтами игровой кодировки. Открытых
продуктовых вопросов в этой подготовке нет.

## Q1 — STR: editor159 и wire79

Статус: **решён пользователем2026-12-01**: «давай ограничивать поле 79 байтами».
Поле ввода STR допускает до79 байт игровой кодировки; завершающий NUL хранится
и отправляется дополнительно. Предел применяется при вводе/вставке после
кодирования в игровой текст, без накопления draft159 и последующего обрезания
при submit. Отличие от legacy editor159 согласовано. Блокировки003/006 сняты.

Baseline `Receive_request_str` вызывает editor с пределом159 bytes, а `%s`
wire field вмещает80 с NUL, то есть79 полезных bytes. Legacy codec при длинной
строке может не передать NUL; воспроизводить повреждённый packet не следует.
Current temporary SV ограничивает editor79. Источники:
[source contract](source-contract.md),
[byte inventory](../../capabilities/inventories/source-text-and-server-field-byte-contracts.md).

До решения пользователю были предложены:

1. **Рекомендуется:** сохранить draft до159 wire-encoding bytes, блокировать
   submit при длине>79 с понятной подсказкой и возможностью сократить текст.
2. Ограничить поле сразу79 wire-encoding bytes, явно согласовав отличие от
   baseline editor159.

Оба варианта сохраняют safe wire≤79+NUL, accepted empty и отмену ESC-string.
Silent truncation при submit, wire extension и новый server protocol не согласованы.

Уточнение после вопроса пользователя2026-12-01: предел относится к ответам
generic REQUEST_STR, не к AMT/NUM/CFR/KEY и не к чату. Текущая пара legacy
sender/server receiver фактически оставляет первые79 bytes длинного ответа:
sender пишет80 без NUL, receiver потребляет80 и заменяет последний байт на NUL.
Следующий packet при этой паре не обязан повреждаться; прежняя формулировка
риска была неполной без receiver. Практическое следствие — молчаливая потеря
хвоста, затем обычные проверки конкретного server caller (у некоторых предел
ещё меньше). См. [подробность](source-contract.md). Пользователь запросил
объяснение; на момент этого уточнения вариант политики ещё не был выбран.
После объяснения пользователь выбрал предел поля79 bytes, как зафиксировано выше.

## Уже определено источниками

- AMT/NUM Escape отправляет0; NUM cancellation0 допустим вне min/max.
- CFR strict/defaultYes/defaultNo, включая Escape, следует `get_check3`.
- ABORT — без ID, только pending generic request и primitive-specific ESC;
  strict CFR0 может остаться pending до явного Y/N.
- Single-window child layout уже принят; новую отдельную HTML scene не нужно
  выдумывать как нормативный reference.
- Linux обязателен, Windows проверки deferred; отдельная broad suite не нужна.

Технические решения о bounded deferral, output retry, session generation и
parent continuation выполняются по ADR и baseline, не требуют повторного
продуктового согласования. Непредставленные поздние callers сохраняют pending
у своих этапов, а не становятся новыми вопросами scope C017.
