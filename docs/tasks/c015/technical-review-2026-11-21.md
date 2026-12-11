# C015 — review технических решений007–010

Дата: 2026-11-21. Оркестратор проверил решения до запуска реализации:
[007/008](technical-solutions-007-008.md),
[009](technical-solution-009.md), [010](technical-solution-010.md).
Все четыре задачи переданы агентам на реализацию; этот review не означает
прохождения runtime/visual acceptance.

## Принятые решения и уточнения

- 007/008: сведения строятся из actual presentation state; `(0,0)` допустимо,
  наличие координат проверяется через `SV_HUD_DEPTH`. Полная легенда зависит
  от negotiated big geometry, а не от small/wide layout. Все строки легенды
  и текущий сектор располагаются вне полной сетки; цвет вычисляет действующий
  effects owner. Locate получает явную borrowed effects dependency.
- 009: command continuation принимает ограниченный map-entry consumer,
  использующий действующий keymap. Он не открывает общий raw dispatch для
  ещё не реализованных команд. Repeat разрешается после определения action;
  blocked macro отличается от отсутствующего binding. Потеря focus очищает
  незавершённый prefix до restrictive native event gate. Invalid locate
  устанавливает явную границу keyboard tail независимо от звука.
- 010: подготовка согласованного attempt-owned stack происходит до PLAY.
  Font-only snapshot и узкое восстановление visual mappings сохраняют
  global/character precedence без повторного исполнения effects. Requested
  application stack остаётся исходной точкой следующего подключения.
  Startup downgrade и live rejection используют одного compatibility owner;
  direct protocol API отклоняет несогласованный mode до добавления output.

## Координация и проверка

Изменения existing dirty tree сохранены; baseline snapshots находятся в
`.scratch/sv-c015-followup-2026-11-21/`. Общий native-run.c разделён между
input и resource owners по непересекающимся участкам. Повтор Tab/Return в
overview.c добавляется после завершения работы автора007/008.

Новые большие suites не назначаются. Используются адресные дополнения
существующих production core/native checks, затем одна согласованная сборка
и невидимые Linux прогоны с изолированным профилем и dummy audio. Финальные
кадры лично и независимо сверяются с действующим HTML reference;114 hashes
его sources/assets совпали с прежними captures. Легенда, текущий сектор и
compatibility feedback отсутствуют в HTML и отмечаются как baseline additions.

Текущая policy связывает big_map с layout. Поэтому отдельный small+big case
допускается как адресная controlled consumer stress-проверка: negotiated44
сохраняется в actual app, native create получает копию config с layout small.
Production renderer/host не заменяются. Это не новая продуктовая настройка
и не заявление реального server roundtrip такой конфигурации.

Продуктовых вопросов перед реализацией не осталось. C011 и прочие принятые
этапы новой работы не получают. Поздние C016/C028/C044/C053/C055/C061 сохраняют
свои ранее записанные интеграции; они не реализуются вместо задач007–010.
