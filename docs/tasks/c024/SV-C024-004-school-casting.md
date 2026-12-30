# SV-C024-004 — Выбор и применение школьного заклинания

Статус: принят пользователем в составе C024 на Linux,2026-12-10; [решение](../../sv-stage-c024-acceptance.md).
Labels: enhancement

Зависимости — 001–003; C021 selector; C018/C019;012.
Возможности — `choose-school`, `cast-school`, `cancel-cast-school`.
[Контракт](source-contract.md#school) · [Решения](questions.md) · [Снимок](coverage.json).

1. Выбор carried/equipped TV_BOOK сохраняет исходный item и UNPREFER_SUBINVEN; прямой item проверяется заново. Книга из bag не становится доступна только потому, что общий selector умеет сумки: server baseline запрещает такой school book. Lua book_spells_num2/spell_x2 задают реальные identities.

2. Сохранить lowercase select с is_ok_spell, uppercase describe без cast, list toggles/always_show_lists и forced-name eligibility. DISCRETE_SPELL_SYSTEM: suffix I…VI exact, без suffix — доступная старшая версия/prefix, duplicate priorities и исходный порядок обхода carried/equipped books.

3. По SFLG1_LIMIT_SPELLS поддержать # level limit0…99, cancel/negative→0 без отмены всей книги, результат spell+1000*level и item_book. Name prompt E79 — байты игровой кодировки, отдельное storage terminator.

4. Выполнение: decode limit→aux, dir initially−1; required direction cancel — no-send; extra callback после direction заменяет aux своим результатом, включая0; item callback cancel оставляет item_obj−1 и всё равно отправляет. После шагов отправить ровно (MKEY_SCHOOL,item_book,spell,dir,item_obj,aux). Book/spell cancel прекращает cast; не делать универсальный Esc=no-send для всех child steps.

5. Адресно проверить production case/name/limit/wield и обе keysets; отдельно no-send book/spell/direction и send extra0/item−1. Сохранить caller-specific safe_macros, authoritative server result и parent return. Полный server PKT_SPELL response остаётся C025.

## Результат реализации,2026-12-09

Реализованы выбор книги, имя/буква/описание, LIMIT_SPELLS из word1, школьный cast и staged direction/extra/item callbacks. Actual PRF и app integration покрывают wire, live stun, extra0/item−1, Lua error/reload и no duplicate send.

[Общий отчёт](../../sv-c024-evidence.md) · [Реестр34/137](implementation-evidence.json) · [Native UI](visual-review.md).
