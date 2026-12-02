# C018 — вопросы перед реализацией

Статус: анализ подготовки, 2026-12-01. Три агента проверили canonical scope,
baseline/protocol, production SV и доступный UX reference. **Блокирующих
продуктовых вопросов для текущих8 outcomes не обнаружено.** Это вывод анализа,
не согласование новых функций и не evidence реализации.

## Уже определено источниками

- Hostile targeting: init0, mapped directions, `p` переключает режим и каждый
  раз посылает128, `t`/`5` подтверждает5 либо133. Escape/`q`/неизвестная
  клавиша возвращает отказ без confirm и без отдельного cancel packet.
- Friendly targeting: единственная команда с аргументом0 и немедленный возврат;
  отдельный modal loop и отмена ему не назначены.
- Look: init0, переключение `p`, directions; ручной осмотр клетки — `l` в normal
  либо `x` в roguelike. Неверный direction даёт feedback и повтор ввода,
  Escape/`q` закрывает просмотр без packet. Восстанавливается прежняя input policy.
- TARGET_INFO сохраняет координаты и точные server text bytes; форматы
  `%S`/`%s` и граница версии заданы протоколом. Это не новый текстовый editor.
- TARGET_INFO не содержит request ID и не является обязательным ACK каждой
  target/look команды. Сервер определяет кандидатов и игровой результат;
  клиент не выводит target success из наличия похожего glyph на карте.
- Принятая map targeting policy временно скрывает перекрывающий primary,
  сохраняет HUD/live feed и возвращает исходный parent. Новый универсальный
  target dialog или новое системное окно не требуются.
- Linux обязателен, Windows проверки deferred; только необходимый минимум
  production core cases, без новой broad suite по умолчанию.

Подробности и точные исходники — в [source contract](source-contract.md)
и [production seams](implementation-seams.md).

## UX reference и возможное расширение scope

Внешний UX prototype содержит Look mode:
`/home/svechnik/Projects/github_site/tomenet_interface/index.html:219`,
`css/look.css`, `js/features/look.js`. Его рамка карты, automatic/manual cursor,
описание и help задают доступное направление оформления.

Demo также содержит собственный список interesting points, local preview,
таймер/cache и прямой осмотр произвольной клетки мышью. Эти алгоритмы не
заменяют серверную игровую семантику. В текущий план они не добавлены как
новые обязательные outcomes; pointer bindings должны вызывать те же
baseline-compatible actions, что клавиатура. Если потребуется прямой
координатный target/look, новая cache policy либо изменение серверного
протокола, сначала нужен конкретный отдельный запрос и проверка совместимости.
Само наличие demo не делает это блокирующим вопросом C018.

## Поздние callers

`:` и Ctrl+T доступны в baseline look, но полный chat/capture пока принадлежит
C028/C061; hybrid macro runtime — C053. В005 сохраняются реальные continuation
и input-policy seams; каждый поздний owner проверяет свой actual combined flow.
Не добавлять эти функции целиком в C018 и не заменять pending caller фиктивным
успехом. Direction/боевые/магические callers аналогично принимаются в своих
этапах. Это границы реализации, не новые продуктовые вопросы.

Отдельное наблюдение server target browsing записано в
[SV-IMP-019](../../sv-improvements.md#sv-imp-019--исследовать-server-target-info-при-явном-выборе-цели).
Исправление сервера в C018 не включено; нового ACK ожидать нельзя.

## Итоговое решение по мыши — 2026-12-01

После ручной проверки пользователь уточнил: сервер не менять; automatic hover
по доступным целям не разрабатывать. В auto motion игнорируется, ЛКМ по клетке
включает manual с ранее согласованным click-to-inspect/confirm. В manual motion
даёт мгновенный local preview; clicked cell фиксируется до реального server
position и133, без подмены server coordinates. `p`/button сохраняют режимное
переключение. Вопрос о server scope закрыт, extension не требуется.
