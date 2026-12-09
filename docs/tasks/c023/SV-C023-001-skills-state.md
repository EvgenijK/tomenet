# SV-C023-001 — Пакеты и модель навыков

Статус: принят пользователем в проверенных границах Linux, 2026-12-09.
Labels: enhancement

Возможность — `capability.skills.read-tree`.
Зависимость — живой transport/startup handoff C014.
[Контракт](source-contract.md#получение-данных)

1. Заменить только четыре skills receive-only заглушки полноценным SV
   decoder и изменениями session presentation model: SKILL_INIT/MOD/PTS/SKILLS.
   TECHNIQUE/POWERS и прочие заглушки сохраняют своих владельцев.
2. Хранить skill ID, parent/order, name/desc/action_desc, static u32 flags,
   tval, текущие value/mod/dev/dynamic flags/mkey. Не терять неизвестные
   биты, не смешивать static и dynamic flags. Настоящие очки — signed i32
   из PTS; агрегаты12 shorts — отдельная область от дерева.
3. Сохранить version-aware MOD21/28 body bytes, правило dev=-1 новых
   серверов и packed blows/infra. Все данные применять атомарно после
   полного decode; bounded строки и индексы, неполный пакет ждёт продолжения.
   Для некорректной иерархии не допускать рекурсии без границ или зависания.
4. Startup prefix и live stream используют один production consumer с
   одинаковым порядком. Предоставить read-only view/revision; metadata
   может обновиться в живой сессии, UI не держит pointers между кадрами.
   При reset/close/relogin очистить state; stale generation не применяется.
5. Минимально проверить production ingress: INIT+MOD+PTS+SKILLS, неполный
   пакет и следующий sentinel, обе MOD версии/dev=-1 и reset. Проверки
   расширять только по обнаруженной необходимости и правилам AGENTS.md.

Полный Character UI и interpretation всех показателей C030 здесь не
реализуются. Study остаётся в C012, не используется как число очков.

## Результат реализации

Реализация SV подключена к production-пути. Scoped core и два финальных
прогона на локальном сервере Linux прошли; [проверенные сценарии и границы](SV-C023-006-evidence.md#результаты-проверок--2026-12-08).
Пользовательская приёмка отдельно, полный PASS всех условий canonical
обязательств не заявлен.

2026-12-09 — [Принято пользователем вместе с C023](../../sv-stage-c023-acceptance.md).
Исторические pending observations выше сохраняют дату и границы;
непроверенные автоматические сценарии не объявляются PASS.
