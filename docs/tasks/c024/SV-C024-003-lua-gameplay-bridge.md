# SV-C024-003 — SV-local Lua bridge для реальных spell rules

Статус: принят пользователем в составе C024 на Linux,2026-12-10; [решение](../../sv-stage-c024-acceptance.md).
Labels: enhancement

Зависимости — 001/002; C009 Lua owner и C010 reload; C012/C023 player state.
Возможности — Поддерживающая задача для004/005/007/009; без новых capability IDs.
[Контракт](source-contract.md#lua) · [Решения](questions.md) · [Снимок](coverage.json).

1. Расширить SV-local runtime типизированными protected gameplay calls и C-owned результатами. Startup SvLuaSpell не содержит вычисленные eligibility/level/mana/fail/info. Адаптировать необходимые lua_get_level/lua_spell_chance и player/item/school bindings локально в SV, не подключая legacy generated UI/player globals.

2. Передавать текущий session snapshot: нужные skills/stats/stun/icky_wield/race/class/mana/piety и реальные item fields (включая custom tome xtra1…9, weight×number, wield/store identity). Проверить реально прочитанные поля shipped functions; отсутствие данных не подменять нулями или demo успехом. Учесть wield bonus +1 level/−5 fail, level limit и server/build gates.

3. Предоставить book count/index, school/spell descriptions, is_ok_spell/is_ok_spell2, level/mana/fail/info, dir bool/function, runecraft grammar. Для shipped extra/item callbacks сделать C-owned staged prompt/result: Greater Identify confirmation default-no и Telekinesis Lua item tester. Не запускать вложенный blocking Term/input loop; false extra=0 и cancelled item=−1 остаются значениями результата, а не общей ошибкой.

4. Сохранить реальные Lua function bodies/overlay loading и различать supported callback forms. Неподдерживаемая форма получает явную диагностику, без successful no-op. Не держать Lua pointers через reload; отменять pending work по поколению. Точное решение staged adapter — часть реализации этой задачи.

5. Минимальные core проверки идут через production bridge с настоящими shipped scripts: действительная доступность/вычисление, wield/limit, extra false, item predicate/cancel, отсутствующий binding и reload. Не строить отдельную тестовую реализацию формул.

## Результат реализации,2026-12-09

Production bridge работает с shipped Lua и player/item snapshot: все310 spells, eligibility/metrics/description, extra/item callbacks, runes/mimic/chat. Lua reload меняет epoch; unsupported rule закрывает действие с локальным сообщением без разрыва сессии.

[Общий отчёт](../../sv-c024-evidence.md) · [Реестр34/137](implementation-evidence.json) · [Native UI](visual-review.md).
