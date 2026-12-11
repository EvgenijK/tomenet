# SV-C024-002 — Передача выбора Abilities и активация generic skills

Статус: принят пользователем в составе C024 на Linux,2026-12-10; [решение](../../sv-stage-c024-acceptance.md).
Labels: enhancement

Зависимости — 001; C023 selector; C021 items; C018/C019 direction/target; совместно012.
Возможности — `activate-generic`, `cancel-activate-generic`; общий sender для004–011.
[Контракт](source-contract.md#dispatch) · [Решения](questions.md) · [Снимок](coverage.json).

1. Подключить consumer SvSkillChoice до очистки macro tail в skills_complete. Проверять generation, sequence, ID/mkey и learned state по актуальной модели; один результат потребляется один раз. Не подменять устаревший ID другим навыком. Заменить временный unavailable response C023 реальным execution flow.

2. Сохранить порядок dispatch: HARDCODE special branches → MKEY_SCHOOL → MKEY_SPELL → generic ITEM/DIRECTION. Неизвестный hardcoded mkey даёт feedback без пакета. Для generic сохранить skill tval и inventory/equipment policy, optional item и optional direction; cancel обязательного шага — no-send.

3. Добавить SV serializer ACTIVATE_SKILL: opcode,u8 mkey,i16be book,i16be spell,byte dir,i16be item,i16be aux (11 bytes); signed sentinels, raw dir FF и rune bit patterns не clamp. Generic итог — (mkey,item,0,dir,0,0). Передача при backpressure не дублирует команду.

4. Оставить явные входы с заранее выбранным item для позднего C025 Use, не реализуя весь C025. Проверить production generic с/без item/direction, cancel, unknown mkey, stale choice и exact bytes; поддержка только selector не считается execution PASS.

## Результат реализации,2026-12-09

C023 choice передаётся production spell engine до очистки scoped macro tail. Generic item/direction/query branches и exact ACTIVATE_SKILL sender подключены к приложению; sentinels, отмена и повтор после backpressure проверены core.

[Общий отчёт](../../sv-c024-evidence.md) · [Реестр34/137](implementation-evidence.json) · [Native UI](visual-review.md).
