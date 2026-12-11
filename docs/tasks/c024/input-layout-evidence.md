# Актуальное уточнение

Решения о FIND, Describe и числе колонок Mimic уточнены пользователем
2026-12-10 и реализованы в [SV-C024-017](mimic-search-books-evidence.md).
Отчёт ниже сохраняет предыдущую проверенную сборку.

# C024 — поиск, CAST, навигация и общий стандарт окон

Дата завершения:2026-12-10. Все пункты SV-C024-016 реализованы в SV.
Linux-сборка `src/tomenet-sv` обновлена; пользовательская приёмка не объявлена.

## Поиск и расположение элементов

Подсказка располагается сверху, под ней отведено постоянное место для ввода.
При `@` размеры окна, списков и кнопок остаются прежними; текст и каретка
помещаются в поле. Главное действие USE/CAST/SELECT закреплено внизу справа,
FIND рядом. Это применяется и к родительскому Abilities. Правило сохранено
в [AGENTS.md](../../../AGENTS.md#окна-способностей).

Mimic не содержит карточки дублирующих описаний. Form actions размещены2×2,
22 настоящие player powers Great wyrm of power — в2 колонках при компактной
геометрии и3 при широкой. Техники имеют высоту по числу строк.
Данные, ввод и переходы остаются в C; размеры и стили — в JSON UI-kit.

[30 итоговых кадров и команды визуальной проверки](../../../.scratch/sv-c024/ui-feedback-v2/README.md).
Восемь проверок LIST/TEXT подтверждают неизменность прямоугольников Abilities,
School, Mimic и Techniques при1280×900/800×600. Проверены текст, каретка,
отсутствие наложений и положение кнопок.800×600 — диагностический viewport,
не изменение минимального размера обычного клиента.

## Книги, Describe и CAST

- Источники показывают стандартный ASCII символ предмета и полученный attr:
  обычная книга `?`, tome subtype19–21 `*`. Использован тот же mapping, что C021;
  новая графическая иконка убрана. На кадрах проверены белый и синий wire attrs.
- Буквы соответствуют реальным inventory slots: например `a`→slot0,
  `f`→slot5, а не порядку отфильтрованных книг. При возврате в BOOKS работает
  `/a` для экипировки. Выбор источника не отправляет CAST.
- Right из списка заклинаний сохраняет его фокус. Left/KP4 возвращает книги,
  Right/KP6 — список заклинаний. Описание доступно явным Tab/click.
- Describe/uppercase теперь раскрывает настоящее описание. Раньше оно уже
  отображалось, поэтому действие выглядело пустым. Смена строки скрывает
  раскрытие; live sync того же spell и поиск сохраняют его. Browse сохраняет
  lowercase description и uppercase chat; Describe не применяет заклинание.

Сбой CAST воспроизведён полным маршрутом native-map→native-input: после
обновления STUN кнопка оставалась видимой/enabled, но весь pointer event
отбрасывался из-за изменения общего view revision. Исправление разрешает
обновление показателей при прежних generation, interaction sequence,
flow/stage/step, книге и упорядоченных row IDs. Проверку eligibility выполняет
engine. Старые кнопки после close/reopen и изменившиеся identities остаются
защищены. Resize/focus/layout guards сохранены.

Регрессия подтверждает mouse CAST после live refresh, затем направление6 и
ровно11 outgoing bytes; повторные draw/tick/button-up не повторяют команду.
[RED, гипотезы, точные bytes и GREEN](../../../.scratch/sv-c024-analysis/input-feedback-2.md).

## Нумпад и меню

Общий SV helper сопоставляет KP4/8/6/2 стрелкам только для меню/выбираемых
списков. KEY_DOWN repeat принимается для навигации; соответствующий NumLock
TEXT_INPUT поглощается, чтобы не выполнить второй шаг. Края остаются на месте.
Текстовые и числовые поля сохраняют цифровой ввод; игровой KP6 по-прежнему
отправляет WALK, а не открывает меню.

Применено к spell/skill/item lists, item action context menu, настройкам,
activity menu, документам и существующим scroll owners. В pregame охвачены
список серверов, персонажи и списки создания персонажа. Editor адреса/имени/
credentials и point-buy сохраняют свои правила. [Pregame-проверки](../../../.scratch/sv-c024-second-feedback/pregame-evidence.md).

## Итоговая проверка

- Existing spells production core — PASS: поиск и его state, Describe/Browse,
  смена источника, реальные glyphs, callbacks, PRF и прежние cases.
- Existing map-interaction production core — PASS: полный dispatcher, CAST,
  стрелки/numpad/NumLock/repeat/release/bounds, source letters, stale frame,
  неизменённые игровые и текстовые paths, прежние C023/C015 cases.
- Existing map-ingress production core — PASS.
- Итоговый spells core с ASan/UBSan/LeakSanitizer — PASS без диагностики.
- Четыре изменённых pregame core с UBSan/headless — PASS; исходные команды,
  границы сохранённого transcript и frozen source hashes указаны отдельно.
- Финальный UI probe пересобран из итоговых production objects:30 новых PNG,
  source/resource drift0. Это проверка renderer/app с wire/resource fixtures.

[Команды, логи и hashes итоговой сборки](../../../.scratch/sv-c024-second-feedback/verification.json).
Рабочий экран и новый игровой сервер для проверок не запускались. Browser
surface недоступен; попиксельное сравнение с browser reference не заявляется.
Предыдущие r10/r11 и первые follow-up кадры сохраняются как исторические.

Граф кодовой базы обновлён командой `.graphify-venv/bin/graphify update .`:16806
узлов/53103 связей. Это code/AST update; предупреждения о частичном разборе
legacy сохранены в [логе](../../../.scratch/sv-c024-second-feedback/graph-update.log).
`git diff --check` прошёл; legacy/shared Lua/server source не изменялись.
