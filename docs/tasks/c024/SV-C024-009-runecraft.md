# SV-C024-009 — Четырёхшаговая композиция рун

Статус: принят пользователем в составе C024 на Linux,2026-12-10; [решение](../../sv-stage-c024-acceptance.md).
Labels: enhancement

Зависимости — 001–003; C018/C019;012.
Возможности — `runecraft`, `cancel-runecraft`.
[Контракт](source-contract.md#runes) · [Решения](questions.md) · [Снимок](coverage.json).

1. Использовать настоящие rcraft_end/com/max/bit/dir и shipped R/M/T/E/P data. C-owned u32 и четыре pre-choice snapshots задают rune1/rune2/mode/type, каждый шаг со своей list visibility и always_show_lists при входе.

2. Выбор добавляет rcraft_bit; Backspace восстанавливает u_prev[--step], на step0 выходит без пакета. Escape любого шага и required direction cancel прекращают действие. Не заменять откат сбросом всей композиции.

3. Передать (MKEY_RCRAFT,low16(u),high16(u),dir,0,0), сохранив bit patterns при signed C/Lua conversions. Без required direction dir−1; STRM/SURG и остальные direction rules определяет shipped grammar.

4. Проверить production четыре шага, два backsteps, cancel на каждом шаге/направлении, low16/high16 и live skill/reload invalidation. Computed cost/fail/info берутся из реальных rules, при отсутствии — «—» по Q1.

## Результат реализации,2026-12-09

Четыре шага рун, Backspace/backstep, shipped metrics и точная упаковка low/high16 реализованы. Core проверяет отмены и направление; native проходит все шаги и отправку на локальный сервер.

[Общий отчёт](../../sv-c024-evidence.md) · [Реестр34/137](implementation-evidence.json) · [Native UI](visual-review.md).
