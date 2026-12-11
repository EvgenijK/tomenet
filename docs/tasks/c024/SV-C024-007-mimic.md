# SV-C024-007 — Mimic powers, форма и иммунитет

Статус: принят пользователем в составе C024 на Linux,2026-12-10; [решение](../../sv-stage-c024-acceptance.md).
Labels: enhancement

Зависимости — 001/002;003 для MIMIC_LUA; C018/C019;012; Q1 UI.
Возможности — `mimic-power/form/immunity` и три соответствующих `cancel-*`.
[Контракт](source-contract.md#mimic) · [Решения](questions.md) · [Снимок](coverage.json).

1. Сформировать fixed powers + только доступные RF4/5/6/0 по correspondence bit+4/+36/+68/+100. Letter index отличается от wire power ID. @ E79 ищет exact case-insensitive available innate name; safe_input/abort_prompt policy и fixed polymorph confirmation сохраняются.

2. Для server>4.4.5.10.0.0 сохранить ordinary spell decrement и direction metadata из monster tables/MIMIC_LUA, включая вычисляемое значение. Required direction cancel — no-send. Не навязывать этот newer branch старому peer.

3. Form field E40 использует реальный r_info name/number:0 player,−1 previous→32767, numeric0…2767/name→20000+race. По Q1 оставить ввод имени/номера; learned forms list не выдумывать. Boolean исходного editor игнорируется: Esc с непустым буфером не превращать автоматически в no-send. Missing r_info/name — feedback без cast.

4. Immunity только server>4.4.9.1.0.0: check/none/electricity/cold/fire/acid/poison/water дают1…8, @ E49 ordered substring Ch/No/El/Co/Fi/Ac/Po/Wa. Esc внутри name прекращает flow. Отправка (MKEY_MIMICRY,0,25000,c,0,0); не путать с breath codes.

5. Минимально проверить production RF0/high bits и identity, version boundaries, имя/case, safe cancel, form sentinels/edited Esc и immunity cancel/bytes. load-form-macros consumer применяет фактическую опцию, полный macro editor/playback C053/C048 сюда не включается.

## Результат реализации,2026-12-09

Реализованы powers/form/immunity, точные masks/bit identity, имена/числа и version gates. Name lookup повторяет исключения legacy monster list. Receive_various загружает реальные body PRF и Player overlay; currentcaller проверен core и локальным сервером с опцией on/off.

[Общий отчёт](../../sv-c024-evidence.md) · [Реестр34/137](implementation-evidence.json) · [Native UI](visual-review.md).
