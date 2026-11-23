# SV-C015-007 — текущий сектор и полный цветной ключ мировой карты

Статус: **accepted — Linux core/native в проверенных границах**, 2026-11-23.
Labels: bug

Исправляет полноту существующего `capability.map.view-overview` и его actual
native consumer005. Новых canonical IDs/obligations не создаёт; allocation7/21
сохраняется. Реализация и адресные runtime/visual проверки выполнены2026-11-21. Предыдущий scoped
PASS не доказывает полноту информации мировой карты.

Зависимости: production001/002/005 и actual session position. Цветовые роли
информации используют existing effective colour owner;008 закрывает отдельный
marker consumer, без дублирования цветового алгоритма.

## Подтверждённый разрыв baseline

Активный `src/client/nclient.c:4097–4204` обрабатывает MINI_MAP row=-1 и при
`screen_icky && minimap_posx != -1` добавляет текущий сектор игрока
(`:4106–4108`) независимо от selector. При negotiated big-map
`screen_hgt==MAX_SCREEN_HGT` добавляет полный цветной key (`:4172–4194`).
SV `src/client/sv/ui/overview.c:179–182` показывает только `@ player`/selection,
а `:190–206` — selector coordinates, hover cell или generic status. Текущий
сектор без selector и полный terrain key отсутствуют.

Тот же SDL3 branch добавляет title/help, но SV уже имеет их semantic equivalent
(`overview.c:153–156`, `:207–212`); воспроизводить terminal columns не требуется.
`nclient.c:4111–4130` — dead `#if0`, следующая offset-aware ветка compile-disabled;
они не добавляют новых обязательств этой задаче.

## Работа и готовность

1. Показывать **Your Sector** с настоящими player worldX/worldY из текущего
   session presentation state независимо от selector и hover. Не подменять
   текущий сектор selected coordinates или index клетки. При выборе, pan и
   recenter current/selected остаются явно различимы и читаемы одновременно.
2. Сохранить applicability активного world-information branch: actual world
   presentation, доступность соответствующего marker и известные session
   coordinates. Marker absence/invalid marker/старый peer не даёт guessed
   coordinates и не блокирует полученную карту. Не вводить cutoff по server
   version из sender `p_ptr->version`: это разные стороны negotiation.
3. В negotiated **big** world map показать полный baseline key с glyph и
   соответствующей цветовой ролью: `@ You`; yellow `T Town`; white `> Dung.` и
   `< Tower`; umber `. Waste`; green `. Grass`, `* Woods`, `# Thick woods`;
   violet `% Swamp`; light-blue `~ Lake/river`; light-umber `, Coast`;
   blue `% Ocean`; light-dark `^ Mount`; red `^ Volca`; yellow `. Deser`;
   white `. Icy waste`. Слова допускают понятное полное написание в SV,
   смысл, символы и роли цветов сохраняются. Это статическая baseline legend,
   а не вывод серверной metadata о выбранном секторе.
4. Gate полного key определяется negotiated normal/big geometry, отдельно от
   native wide/small layout. Normal map сохраняет baseline отсутствие полного
   big key; compact player/selector indication не исчезает. Small layout с big
   geometry не теряет entries ради ширины окна: предусмотреть доступную
   компоновку в single-window surface без перекрытия/обрезки клеток, status/help
   и request prompt. Сохранить map font для cell identities и независимый text
   font для объяснений; произвольные glyph ресурсы не превращать в demo icons.
5. Client information строится из production state и актуализируется при
   applicable state/geometry/font/scale/session changes. Optional trailer
   остаётся необязательным: `sv/session/overview.c:54–56`, `:83–84` ready after
   expected rows. Не ждать row=-1 или новый marker ради readiness; не переносить
   подписи старой карты в новый Local/World request или session.
6. Сохранить согласованные Local/World, активную selector formula, диагонали и
   выключенный scrolling macro. Числовые оси, новые terrain classifications,
   clone/combined-stair explanations, маршруты и prototype biome labels сюда
   не входят: их нет в переносимом активном client key. Wire terrain/staircase
   glyph/attr продолжают отображаться без изменений.

## Минимальная production проверка и visual result

Адресно дополнить существующий focused production check только необходимыми
случаями applicability/current coordinates и normal/big key. Не создавать
отдельную реализацию legend/model для тестов и не расширять suite. Проверить
ready без optional trailer и usable map без marker существующими seams.

Обязательна [visual acceptance](visual-acceptance.md): actual production
normal/big data в wide/small, current sector вместе с selector result, полный
читабельный coloured key по big gate, все клетки/рамка/подписи/request prompt
не перекрываются. Адресно обновить affected browser reference/native pairs
для software и OpenGL; existing макет нормативен по appearance, а отсутствующая
в HTML baseline информация — утверждённое функциональное дополнение, её нельзя
снова опустить ради совпадения. Не нужны полный повтор прежней matrix или новые
full suites. Evidence связывает latest source/build/state/captures и независимый
image review; старые кадры не закрывают этот разрыв автоматически.

Linux обязателен, Windows/MinGW/Wine deferred. Автоматический SDL запуск только
невидимо по [tests/README.sv.md](../../../tests/README.sv.md), без desktop fallback,
звука и пользовательского профиля. Расширение checks согласуется по AGENTS.

Источник: [render audit](../../../.scratch/sv-c015-parity-2026-11-21/render-audit.md),
[общий parity audit](parity-audit.md). Код предпочтительно SV-local, без чтения
legacy Term/globals из UI и без изменения sender ради клиентского key.

## Техническое решение

[Проект решения007/008](technical-solutions-007-008.md), 2026-11-21: подготовлен
для review перед реализацией; runtime/visual evidence этим не создаётся.

## Реализация — 2026-11-21

Исправления внесены по [техническому решению](technical-solutions-007-008.md),
review root разрешил реализацию. `ui/overview.[ch]` использует production-derived
информацию `sv_overview_information`; actual draw применяет полный key,
отдельный current sector и existing effective colour owner. Native locate
caller передаёт current effects, static palette C015 UI больше не принимает.
Карта/legend имеют раздельные glyph caches. Legacy/shared sources не менялись.

Existing `tests/sv/overview.c` дополнен одним компактным production information
case; existing actual-host fixture — адресными palette/phase/normal-big cases.
Сборки и runtime/visual checks координирует root после интеграции параллельных
правок. Наличие исходников не означает PASS, пользовательская приёмка не дана.

## Финальная проверка оркестратора — 2026-11-21

Адресные Linux build/core/native проверки и обязательная сверка с макетом
прошли; независимые findings закрыты. [Результаты, кадры, команды и границы](../../sv-c015-followup-evidence.md).
Это готовность реализации данной задачи к пользовательскому просмотру,
не canonical registration или принятие всего этапа7/21.

2026-11-23 — [принято пользователем в составе C015](../../sv-stage-c015-acceptance.md).
Исторические pending формулировки выше относятся к моменту соответствующих проверок;
точные поздние consumers и ограничения сохраняются согласно решению о приёмке.
