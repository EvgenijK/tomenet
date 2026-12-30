# SV-C025-003 — Ответ и отмена серверного выбора заклинания

Статус: принят пользователем в составе C025 на Linux, 2026-12-11; [решение](../../sv-stage-c025-acceptance.md).
Labels: enhancement

Возможности — `capability.items.server-spell-answer`, `capability.items.server-spell-cancel`.
Зависимости — C024 school selection/Lua rules, C021 book selector,004 owner/input.
[Контракт](source-contract.md#server-spell) · [Q1](questions.md#q1) · [Снимок](coverage.json).

1. Сохранить typed request `PKT_SPELL` = opcode79+i32be book/item.
   item>=0 задаёт книгу, item<0 требует выбора книги. Проверять допустимый
   индекс/тип безопасно; не копировать legacy OOB. Fragmentation не публикует
   частичный request; busy deferral сохраняет поля, порядок и occurrence.

2. Добавить явный **choose-only** C024 entry/result: настоящие book_spells_num2,
   spell_x2, is_ok_spell/name rules, uppercase description и применимый limit
   input. Заданная книга не выбирается повторно. Не вызывать school_cast,
   direction/extra/item callbacks или ACTIVATE_SKILL: этот запрос просит
   выбрать заклинание, а не применить его.

3. Отдельный SV sender ответа: opcode79+i16be item+i16be spell, без придуманного
   version gate или aux поля. Legacy возвращает spell+1000*level; зафиксировать
   определённое соответствие младшим16 wire bits без signed overflow. Не
   подменять это новым соглашением id/level с сервером; его полноценная
   семантика отдельно недоопределена (questions/source-contract).

4. Решить self-blocking: сейчас generic pending request запрещает spell/item
   access. Ввести ограниченный C025 request owner/очередь либо явное suspend
   соглашение внутри SV, сохранив исходный request до результата. Чужие
   generic prompts по-прежнему приостанавливают child. Не снимать pending
   guards глобально и не очищать request при простом открытии surface.
   Завершение связывать с generation+request sequence; успех — после atomic
   enqueue ответа, cancel — локальное consumed без wire. На backpressure
   хранить result и повторять только непринятую отправку.

5. Esc на выборе книги/заклинания не отправляет ответа: ни key0, ни
   PKT_SPELL(-1,-1), ни sentinel от PKT_ITEM. Восстановить actual gameplay/item/
   spell parent и его macro policy. Abort/disconnect/stale slot/Lua epoch
   завершают владельца безопасно; render/focus/resize не повторяют reply.

6. Проверять production decode→owner→selection→reply/cancel, partial frame+
   sentinel, busy/child resume, stale generation и exact bytes в существующих
   необходимых core entry points. Текущий server caller/continuation — TODO:
   fixture/injected request не объявлять настоящим игровым roundtrip.
   По решению пользователя PKT_SPELL самостоятельно не доделывать:
   переносить поведение старого клиента, не завершать серверный feature и
   не вводить новый протокол. Отсутствие server continuation не блокирует
   приёмку проверенной клиентской совместимости; серверный игровой результат
   остаётся явно неподтверждённым.

## Результат реализации, 2026-12-10

Production SV путь реализован. Финальная Linux сборка, существующие core
map-ingress/spells checks и локальные server journeys normal/software r9 и
roguelike/OpenGL r8 прошли. Соблюдена граница PKT_SPELL по Q1; server feature
не дорабатывался.

[Общий отчёт](../../sv-c025-evidence.md) ·
[Реестр6/24](implementation-evidence.json) · [Native UI](visual-review.md).
