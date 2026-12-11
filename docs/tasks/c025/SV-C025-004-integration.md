# SV-C025-004 — Native UI, parent ownership и scoped macros

Статус: принят пользователем в составе C025 на Linux, 2026-12-11; [решение](../../sv-stage-c025-acceptance.md).
Labels: enhancement

Зависимости — выполняется вместе с001–003, существующие C017–C024.
Возможности — supporting lifecycle/input obligations всех6 outcomes;
primary ownership в coverage.json остаётся у001–003.
[Контракт](source-contract.md#integration) · [Решения](questions.md).

1. Подключить `A`/satchel `a`, `/` и явные контекстные Activate/Use к одному
   production flow каждого сценария. В satchel `A` принадлежит вставке в чат;
   не перехватывать его. Сохранить существующий Browse book и другие принятые
   bindings. Keyboard/mouse/macro используют одни semantic results.

2. Возврат хранит actual source surface, selection и parent continuation:
   gameplay, inventory/equipment/bag, Use→C024, server request→child. Собственные
   children допускаются владельцем, чужие C017 prompts приостанавливают его.
   Network/model/FILE updates продолжаются. Identity проверяется при consume
   и send: generation, occurrence, slot revision, bag generation, Lua revision.
   Abort/kick/disconnect/reconnect очищают соответствующие owners и chemistry
   context. Не строить общую interaction framework ради трёх новых callers.

3. Сохранить caller-specific PRF/name/tag/confirmation/charged behavior и
   safe_macros. Текущий app scoped executor пропускает G/m chains, но ещё не
   полноценные A/... item chains: подключить необходимые C025 пути и паузы на
   child request. Не терять tail до перехода в C024, не потреблять его дважды
   и не отдавать чужому prompt. Arbitrary chains/WAIT/XWAIT C053 остаются своей
   задачей; ожидания, реально нужные текущему caller, фиксировать адресно.

4. Использовать уже принятые selectors/surfaces, общие компоненты UI-kit,
   styles/layout из widget-settings.json; данные/поведение/ввод — C. Не брать
   demo success/cooldown из HTML за state или запрет действия. Ability child
   сохраняет верхние instruction/keys через abilityHelp и поиск сразу ниже,
   @/click без изменения размеров, действие снизу справа и помещающиеся
   текст/каретку. Book→spell focus и немедленное описание сохраняются.

5. Для всех selectable lists: Up/Down, при layout Left/Right и Num4/8/6/2;
   одиночное нажатие, hold, остановка после release, оба края без wrap.
   Удержание навигации не повторяет Use/Activate/reply. Проверить новые menu/
   selector входы адресно на Linux в невидимом SDL режиме по README.sv;
   соответствующие результаты собирать в005 без отдельной широкой UI suite.

## Результат реализации, 2026-12-10

Production SV путь реализован. Финальная Linux сборка, существующие core
map-ingress/spells checks и локальные server journeys normal/software r9 и
roguelike/OpenGL r8 прошли. Соблюдена граница PKT_SPELL по Q1; server feature
не дорабатывался.

[Общий отчёт](../../sv-c025-evidence.md) ·
[Реестр6/24](implementation-evidence.json) · [Native UI](visual-review.md).
