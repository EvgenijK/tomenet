# SV-C025-002 — Общий Use выбранного предмета и отмена

Статус: принят пользователем в составе C025 на Linux, 2026-12-11; [решение](../../sv-stage-c025-acceptance.md).
Labels: enhancement

Возможности — `capability.items.use-selected`, `capability.items.cancel-use-selected`.
Зависимости —001, C020 spike, C021 selector/equipment/bags, C022 typed actions,
C024 skill/book/trap consumers;004 идёт вместе с реализацией.
[Контракт](source-contract.md#use) · [Решения](questions.md) · [Снимок](coverage.json).

1. Добавить semantic all-in-one caller: gameplay `/` в обоих keysets и явный
   Use для выбранного предмета. Начальный selector: inventory/equipment/eligible
   bags, extra/name/tag, CHECK_CHARGED и UNPREFER_SUBINVEN. Сохранить command
   identity `/` для macro/name/tag rules; это не Use Staff `u`. Не менять
   уже принятое открытие Browse book по существующему входу.

2. Реализовать production dispatch по **tval, исходному slot/source и gates**,
   как в `cmd_all_in_one`, с полным checklist из контракта. Equipped book при
   WIELD_BOOKS сначала ищет первый изученный matching skill; equipped devices
   при WIELD_DEVICES используют device action; прочие equipped items — activation.
   Carried ammo/gear — wield. Spike отправляет направление без item slot.
   Light — fill или wield по equipped light; oil — fill. Rune/chemical/bottle —
   activation; bag — browse; TV_SPECIAL — штатный no-op. Bag rod всегда ZAP;
   bag flask/default возвращается без произвольного fallback.

3. Прямые действия передать существующим production consumers, сохранив
   особые ветки именно этого caller. Не вызывать рекурсивно action API,
   требующее свободного game context, из всё ещё активного Use. Передавать
   владение явным переходом. Prepared command остаётся у owner до успешного
   enqueue; при отказе/повторе эффект не дублируется.

4. Trapkit передаёт уже выбранный kit в C024; book/default — первый skill
   по порядку ID с совпавшим tval, ненулевыми mkey и learned value. Добавить
   минимальные SV supplied-item entries для school/realm/generic/trap branches,
   которых сейчас нет. Не подделывать выбор C023, не просить книгу/kit снова,
   не подменять matching skill первой видимой строкой. Без skill — fallback
   ACTIVATE/ACTIVATE_DIR по uses_dir. Все правила Lua и callback — production C024.

5. Initial selector cancel не отправляет конечное действие. Дочерние steps
   сохраняют собственную отмену: school Lua item callback cancel может завершить
   подготовку ACTIVATE_SKILL с item=-1; extra false оставляет aux=0. Не вводить
   универсальный Esc=no-wire. Для bag chemical не приравнивать молча Use к
   explicit Activation: legacy marker отличается, см. контракт/вопросы.

6. Проверить именно новый caller на необходимом production core минимуме:
   приоритет equipped/carried/bag, supplied book/kit, direct/fallback/no-op,
   отмена и точные packets. На Linux пройти новые входы с обоими keysets и
   actual server result для достижимых веток. Результаты прямого C022/C024
   consumer сами по себе не доказывают правильность Use dispatch. Не расширять
   suite; регистрацию результата вести в005.

## Результат реализации, 2026-12-10

Production SV путь реализован. Финальная Linux сборка, существующие core
map-ingress/spells checks и локальные server journeys normal/software r9 и
roguelike/OpenGL r8 прошли. Соблюдена граница PKT_SPELL по Q1; server feature
не дорабатывался.

[Общий отчёт](../../sv-c025-evidence.md) ·
[Реестр6/24](implementation-evidence.json) · [Native UI](visual-review.md).
