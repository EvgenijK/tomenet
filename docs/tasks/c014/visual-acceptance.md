# C014 — обязательная сверка native surfaces с макетом

Статус: mandatory acceptance contract; scoped Linux сверка выполнена 2026-11-20.
[Итоговое evidence](../../sv-c014-evidence.md) фиксирует final пары,
исправленные findings и границы полной canonical/user acceptance.
Основание: прямое поручение пользователя добавить обязательную сверку с макетом.
Размещение PbTrav, Extra и AFK уже принято 2026-11-20; это не runtime PASS.

## Владельцы и границы

Сверка обязательна для изменяемых C014 native surfaces и их lifecycle:
[006](SV-C014-006-enter-game-owner.md) — handoff/первый coherent live кадр;
[007](SV-C014-007-reconnect.md) — возврат к login и новый live;
[008](SV-C014-008-portal-relogin.md) — ожидание/target login и новый live;
[009](SV-C014-009-quit-close.md) — применимый quit/reason/parent UI;
[010](SV-C014-010-live-hud-acceptance.md) — actual HUD и C012-DA-01/06;
[011](SV-C014-011-evidence.md) — evidence и проверка closure.
001–004 проверяют видимый результат своих интеграций на этих же consumers,
без отдельных дублирующих visual suites. У 005 сохраняются прежние scoped
implementation/evidence; новый контракт не переоткрывает принятую C013 или
первую активацию автоматически. Если C014 меняет handoff/resources/geometry,
перепроверяется затронутый итоговый результат по этому контракту.

Это адресная Linux сверка, а не полная login/map/status/provider matrix.
C013 сохраняет map/rendering, C032 — полную death/final review сцену,
C016/C029 — message/export child, C044/C046/C047 — свои settings/options.
Поздний consumer не подменяется demo UI, отсутствие child остаётся pending.
Согласовать отклонение от утверждённого UX может только пользователь.

## Эталоны и воспроизводимость

1. Основной reference существующего HUD/компоновки:
   `/home/svechnik/Projects/github_site/tomenet_interface/` — актуальные `index.html`,
   CSS theme/foundation/hud, применимые JS и assets. До capture зафиксировать
   commit (если есть), SHA256 реально использованных sources/assets, settings,
   шрифт и theme. Изменение reference требует повторной затронутой сверки.
2. Для трёх согласованных placements нормативно дополнение **варианта A**:
   [HTML](../../../.scratch/sv-c014-hud-prototype/index.html),
   [wide](../../../.scratch/sv-c014-hud-prototype/wide.png),
   [small](../../../.scratch/sv-c014-hud-prototype/small.png),
   [source metadata](../../../.scratch/sv-c014-hud-prototype/source.json).
   AFK справа в заголовке STATUS EFFECTS; server extra под сеткой 3×8 внутри
   того же блока; PbTrav в existing Blows / Round value. Варианты B/C не приняты.
   При capture зафиксировать SHA256 также реально используемых prototype.css,
   prototype.js, prototype-init.js и других overlay assets, а не только
   исходных файлов из source.json.
   Прототип не принимает demo values, малый CSS scale0.925, floating controls,
   demo map, исключение stance badges или иной production implementation.
3. Browser reference действительно отрендерить, дождаться fonts/assets и
   стабильного layout. Native — настоящий production SV через live owner,
   decoder/model и тот же HUD consumer; отдельная test-only сцена не годится.
   HTML демонстрирует appearance, behavior baseline — семантику/серверные gates.
   Не подменять server-derived native значения демонстрационными данными HTML.
4. Для пары сохранить logical client viewport без window chrome, physical output,
   DPR/OS scale, user UI scale, layout/panel widths/visibility, fonts/theme,
   effective resources, map viewport и выбранное состояние. Сопоставлять при
   одинаковых применимых настройках и documented state mapping; не растягивать
   готовый screenshot. UI/map fonts независимы, canonical raster pipeline
   сохраняется; pixel-perfect/одинаковая demo scene не требуются.
5. В основном HTML нет доказанного отдельного small/UI-scale counterpart.
   Для small использовать accepted placement A + approved small policy
   (normal map, right hidden, left fitted, общий короткий feed). Сохранять
   браузерный кадр при том же viewport и явно указывать, какие роли сопоставимы,
   какие проверены по policy, где counterpart отсутствует. UI150% не имитировать
   недоказанным browser zoom. Неопределённый policy результат остаётся pending,
   не считается совпадением по предположению.

## Минимальный обязательный набор

| Срез | Что сохраняется и сравнивается |
|---|---|
| Wide, UI100%, выбранный обычный map viewport | Реальная browser/native пара whole client + читаемый HUD crop, все AFK/PbTrav/extra видны одновременно; stat colours/load/Sanity/XP по DA-01 |
| Small, normal66×22, UI100% | Такая же пара при documented viewport (например1024×768), сохранение HUD/feed/карты и нижних shortcuts без clipping/overlap; все три индикатора различимы |
| Один из этих layouts при UI150% | Адресная проверка affected HUD fitting/текста, без растяжения старого кадра. Применимое финальное C013 evidence можно использовать для неизменённых ролей, но новые AFK/extra fitting оно не доказывает |
| Lifecycle/state changes на том же consumer | Bounded before/during/after для active→cleared и закрытия/нового поколения; применимые handoff/reconnect/portal/quit surfaces, включая failure/cancel и reason presentation |

Размеры выбрать и записать до capture. Это набор затронутых срезов, а не
декартово произведение layouts/reasons/versions/renderers. Selected и created
entry сохраняют свои функциональные проверки 006; визуальную пару не нужно
дублировать при одинаковом финальном UI. Big map наследует C013 evidence, если
C014 его не меняет; при изменении перепроверить только affected result.
Новый broad набор сверх этого согласовать заранее по AGENTS.

## Проверяемые критерии

- Whole-frame placement, рамки/фон/отступы/цвета/типографика соответствуют
  актуальному макету с approved additions; шрифт/UI scale читаемы, новые строки
  не скрывают map/feed/resources и не пересекают нижние controls. Existing
  status grid остаётся 3×8 со всеми 24 слотами. Никаких новых Character блоков.
- AFK — server AFK, оранжевым справа в header, только когда активен; не выводить
  из PKT_IDLE/потери focus. На снятии/новом поколении старая метка отсутствует.
- PbTrav использует existing BpR/Wraith/PT source semantics и compile/version
  gates. Снятие/смена режима возвращает актуальный BpR/Wraith result, без старого
  текста или новой дублирующей иконки. Альтернативная build не получает PASS
  только от проверки действующей IND_WRAITH_PROB ветки.
- Extra передаёт точный server text/source colour roles в footer, без надписи
  «opaque», guessed icons, разбора или удаления совпавших слов. Пустое/снятое
  состояние очищает старый текст. Различать ещё не полученное/неизвестное
  состояние и подтверждённое снятие; не выводить старые значения/цвета или
  придуманную активность до первого server update. Проверить допустимую длинную строку и
  production policy её полной доступности, не принять молчаливое отсечение.
  Если wrap/reveal требует не определённого макетом UX-решения — оформить
  конкретный вариант пользователю; утверждённое placement не решает его само.
- Small fitting учитывает высоту footer как часть native layout. Применимые
  expanded resource bars не закрывают extra/grid/shortcuts: достаточно одного
  адресного affected fitting case, не всей option matrix. Demo CSS scale0.925
  не production решение. Устаревшие/неизвестные значения не заменять demo.
- DA-01: реальные stat colour roles, выбранная нагрузка, Sanity server forms/gates
  и XP; применимая critical tile reaction и её снятие. Static screenshot не
  подтверждает temporal behaviour: сохранить bounded последовательность и
  occurrence/state trace с того же production owner, без отдельного simulator.
- В той же lifecycle последовательности сохранить initial/no-data кадр до
  первого complete status packet и после reset. Available/unknown и применимые
  version/default значения следуют production baseline; отсутствие поля не
  подменяется придуманным inactive/default/demo, AFK/PT не предполагаются,
  extra/цвета не берутся из прошлого поколения. Это не отдельная suite.
- После resize/repaint и смены поколения новые значения принадлежат новой
  session, старые HUD/AFK/extra и one-shot reactions не возвращаются.
  Применимый hover/focus/reveal снимается корректно, UI остаётся читаемым.
- Lifecycle surfaces 006–009 сравнивать с их существующими accepted references
  и явно записать source. Чужие/временные prototype controls не попадают в SV.
  Не существующий в макете reason/wait/confirmation UI не объявляется approved:
  зафиксировать gap, сохранить baseline действия/cancel и получить решение при
  необходимости. C014 не создаёт новые prompts без необходимости lifecycle.

## Evidence и обязательное условие завершения

010 сохраняет пары/состояния и замечания; 006–009 дают actual consumer и
lifecycle lineage, 011 проверяет комплектность в `docs/sv-c014-evidence.md`:

- exact reference + approved prototype hashes, final source/binary hashes,
  argv/commands, capture paths/provenance, viewport/settings и state mapping;
- actual input/connection → generation/model state → production HUD submission
  → capture. Bounded peer не равен полному server round trip; ограничения обоих
  фиксируются. Изолированный core PASS и ссылка на CSS не заменяют native кадр;
- whole frames + нужные detail crops. Исполнитель лично просматривает реальные
  browser/native пары; независимый агент повторно смотрит финальные пары и
  disposition. Численные размеры/DOM/source review одни недостаточны;
- findings: reference file/selector, native owner, expected/actual, исправление
  или точный deferred owner/reason. C014 regression исправляется здесь;
  existing deferred scope не маскирует дефекты C014 и не становится новым PASS.

После исправлений повторить затронутые пары на final source/build; evidence
предыдущего revision не принимает новый результат автоматически. 010 и visual
части 006–009 не закрывать без сверки и closure своих findings; 011 не объявляет
общую готовность этапа при таком пробеле. Допустим отдельно отмеченный core
milestone с `visual pending`. User acceptance и canonical runtime registration
остаются отдельными действиями. Согласование трёх placements не закрывает DA-06
без implementation/live evidence; DA-01 также остаётся отдельной проверкой.

Автоматические captures/проверки только невидимо и без звука: штатные entry
points либо `tests/sv_test_display.py` после чтения `tests/README.sv.md`.
Sandbox failure не разрешает desktop fallback. Linux обязателен,
Windows/MinGW/Wine deferred. Сейчас добавлены критерии, не новая suite или PASS.

## Review критериев — 2026-11-20

Два независимых агента проверили scope и evidence критериев после подготовки
плана. Уточнения включены: явные hashes prototype overlays/assets и initial/no-data
кадр в существующей lifecycle последовательности. Критичных пропусков в плане
не выявлено. Этот review документов не означает выполнения visual acceptance.

## Результат реализации — 2026-11-20

Обязательные затронутые scoped пары и lifecycle states просмотрены исполнителями
и независимым агентом; findings footer/expanded fitting и mouse lifecycle
controls исправлены с повторной проверкой. Команды, hashes, images и remaining
reference/late-consumer gaps — в [C014 evidence](../../sv-c014-evidence.md).
Это не отменяет критерии выше и не подменяет полную пользовательскую приёмку.
