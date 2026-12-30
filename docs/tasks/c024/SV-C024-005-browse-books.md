# SV-C024-005 — Просмотр книг и описаний с возвратом к caller

Статус: принят пользователем в составе C024 на Linux,2026-12-10; [решение](../../sv-stage-c024-acceptance.md).
Labels: enhancement

Зависимости — 001/003; C021 inventory/browse; C016 send path;012.
Возможности — `browse-book`.
[Контракт](source-contract.md#browse) · [Решения](questions.md) · [Снимок](coverage.json).

1. Подключить Browse b и context book entry. Сохранить TV_BOOK против bag branch, carried/equipped slot и readonly store book identity −(stock_index+1). Plain/single-spell/custom tome состав определяется shipped Lua (sval255/pval,100–102/xtra1…9).

2. School lowercase показывает локальное описание. Uppercase school entry отправляет реальные entry+description print_spell_chat/print_spell_desc_chat bytes через SV sender, включая ограничения/цвета/экранирование двоеточия. Эта ветка не вызывает локальный print_spell_desc. Space/*/? здесь invalid/retry, не toggle списка. Это отдельная семантика от school cast и legacy alternate cast.

3. Пустая/неподходящая книга сохраняет свой feedback и no-spells state. Empty custom tome в store сохраняет caller disposition STORE_EXAMINE. API для C027 подготовить здесь; магазинную транзакцию/полную приёмку C027 не заявлять. Realm browse остаётся canonical clause, но текущий is_realm_book всегда FALSE; отключённую ветку не включать искусственно и не объявлять проверенной.

4. Закрытие восстанавливает точный caller, selection/scroll/focus и macro policy. Смена слота/live update не переиспользует stale item. Проверить production carried/equipped/custom/negative-store identity, lower/upper/cancel и chat bytes; поздний реальный C027 caller принимает свою интеграцию отдельно.

## Результат реализации,2026-12-09

Browse открывается из C021 книг и возвращает прежний список/выбор; source pane меняет реальную книгу. Description/share используют shipped formatter; длинный текст, цветовые пары, colon escaping и backpressure проверены production core. Supplied stock-book copy сохраняет будущий C027 caller.

[Общий отчёт](../../sv-c024-evidence.md) · [Реестр34/137](implementation-evidence.json) · [Native UI](visual-review.md).
