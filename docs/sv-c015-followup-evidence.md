# C015 — исправления007–010 и Linux evidence

**Приёмка, 2026-11-23:** [C015 принят пользователем](sv-stage-c015-acceptance.md),
включая последующие keyboard/hover fixes. Ниже сохранено историческое evidence
на указанные в разделах даты; прежние user-acceptance pending записи этим
решением закрыты. Late consumers, непроверенные ветви и canonical registration
не получают автоматического runtime PASS.


Дата: 2026-11-21. Реализация007–010 выполнена после подготовки технических
решений тремя агентами и [review оркестратора](tasks/c015/technical-review-2026-11-21.md).
Сборка, адресные production проверки и финальные личный/независимый image reviews
прошли. Пользовательская приёмка и canonical registration не выполнялись.
Принятый C011 не получает новых задач. Allocation7/21 и canonical JSON сохранены.

## Реализовано

| Задача | Изменение |
| --- | --- |
| [007](tasks/c015/SV-C015-007-world-map-information.md) | Actual Your Sector независимо от selector; полный16-entry цветной key при negotiated big world, включая small consumer; отдельное место после полной сетки |
| [008](tasks/c015/SV-C015-008-marker-effective-colours.md) | Marker blink/restoration, current sector/key, selector label/число distance и locate runs используют действующий effects owner и применимый scope |
| [009](tasks/c015/SV-C015-009-native-map-input.md) | Command prefixes достигают map owner; direction repeat после binding resolution; один keypad/text occurrence; invalid locate очищает keyboard tail независимо от звука |
| [010](tasks/c015/SV-C015-010-graphics-version-compatibility.md) | Version-aware startup resource stack, неизменный requested профиль, live reject до output/publication, native ownership и читабельное уведомление |

Изменения расположены в SV и минимальных существующих checks. Legacy/shared
исходники не менялись. Existing dirty tree сохранён; baseline snapshots и hashes
находятся в `.scratch/sv-c015-followup-2026-11-21/`. Diff относительно HEAD
включает более ранние работы и не является diff только этих четырёх задач.

## Проверки

`make -C src -f makefile.sv -j4 tomenet-sv sv-first-session-check
sv-overview-check sv-map-interaction-check sv-map-ingress-check` прошёл с
`-Wall -Wextra -Werror`. [Сборка](../.scratch/sv-c015-followup-2026-11-21/final-build.log).

| Production check | Результат |
| --- | --- |
| [overview](../.scratch/sv-c015-followup-2026-11-21/core-overview.log) | PASS: actual receive/model + используемая draw функция world information; known `(0,0)`, normal/big, marker/depth/generation/reset/readiness без trailer |
| [map-interaction](../.scratch/sv-c015-followup-2026-11-21/core-map-interaction.log) | PASS: existing interactions и native adapter; prefixes/cancel/focus, repeats, disabled command binding, printable/keypad deduplication, Ctrl-R, invalid locate flush и BP |
| [map-ingress](../.scratch/sv-c015-followup-2026-11-21/core-map-ingress.log) | PASS: существующая адресная регрессия C013 receive/order/atomicity/isolation |
| [graphics](../.scratch/sv-c015-followup-2026-11-21/core-graphics.log) | PASS: actual bootstrap/font snapshot/visual tail/character overlay, эффекты без дублирования, gates4.8.1/4.9.2.1 по шести компонентам, report/prefix/live reject, следующий supported candidate |
| [existing map-effects](../.scratch/sv-c015-followup-2026-11-21/core-map-effects-final.log) | PASS: применимый colour/option gate, custom palette и effects, ASan/UBSan; без изменения проверки |

Graphics check связан с121 текущим production object, команды сохранены в
[graphics-command.json](../.scratch/sv-c015-followup-2026-11-21/graphics-command.json).
Все автоматические SDL запуски — dummy/Xvfb с dummy audio и временным профилем.
Xvfb socket и LeakSanitizer ptrace ограничения потребовали разрешённого запуска
вне ограниченной среды; рабочий экран/звук не использовались. Исходные отказы
сохранены, desktop fallback не выполнялся.

## Actual native host

Переиспользован existing `first-session.c`/`c015-native.inc`: настоящий
endpoint→login→preparation→app→native renderer, SDL gestures и bounded socket peer.
Observer не реализует альтернативную игровую модель или renderer.

| Final run | Состояния и результат |
| --- | --- |
| [software wide](../.scratch/sv-c015-followup-2026-11-21/visual/native-wide/command.json) | PASS,1932×1208, world46, custom/runtime marker phases и stationary selector palette |
| [software small](../.scratch/sv-c015-followup-2026-11-21/visual/native-small/command.json) | PASS,1024×768, world24: current/selected доступны, полный big key не включается |
| [small + big stress](../.scratch/sv-c015-followup-2026-11-21/visual/native-small-big/command.json) | PASS,1024×768, world46: actual app сохраняет negotiated44; wrapper передаёт native consumer копию config.layout=small; это controlled stress, не новая продуктовая настройка |
| [OpenGL wide](../.scratch/sv-c015-followup-2026-11-21/visual/native-wide-opengl/command.json) | PASS, обе marker phases, key/current/selector/status и input flow |
| [compatibility software wide](../.scratch/sv-c015-followup-2026-11-21/visual/native-wide-graphics-compat/command.json) | PASS, controlled peer4.9.2.0, requested2→effective1, actual main-map tile306, world selector до/после rejected2 |
| [compatibility software small](../.scratch/sv-c015-followup-2026-11-21/visual/native-small-graphics-compat/command.json) | PASS, те же effective resources/feedback/selector preservation в small |
| [compatibility OpenGL](../.scratch/sv-c015-followup-2026-11-21/visual/native-wide-opengl-graphics-compat/command.json) | PASS, тот же current native consumer при OpenGL |
| [retained preparation](../.scratch/sv-c015-followup-2026-11-21/graphics-compat-native/command.json) | PASS, existing preparation case4.9.2.0, actual retained ownership и fallback feedback; отдельно от map raster |

Обычные четыре сценария подтверждают ровно10 MAP /8 LOCATE без WALK/RUN:
rogue `\L`, `^W`, first/repeat arrow/keypad, paired text без удвоения, ignored
repeat Escape/Tab/Return/toggle, focus prefix cancel, invalid key + queued
direction discarded, свежая direction после flush работает. Compatibility
вариант использует ту же sequence с10 MAP /3 LOCATE.

Palette selector проверяется при прежних generation/epoch/coordinates/offset/
distance: после actual selected frame peer отправляет только PKT_PALETTE,
нового MAP или selector action нет. Locate сохраняет authored runs без нового
status packet. Marker phase берётся из actual drawn layout, не угадывается.

На current selected world `sv_login_update_rendering(...,2)` возвращает
SV_UNSUPPORTED. Existing fixture проверяет неизменность output queues, prefix,
map digest/rows/revision, selection/context/generation/epoch, window focus,
resource pointer/generation и notice. Кадры before/after сохраняют parent.
Requested CFG остаётся graphics2. Текст отказа не симулируется: продуктовый
post-PLAY editor ещё недоступен; его интеграция остаётся C044. Текущий direct
API и existing callback gate исправлены здесь, в010.

Для повторения использовать
[run-native.py](../.scratch/sv-c015-followup-2026-11-21/run-native.py) через
`tests/sv_test_display.py --mode virtual --screen 2100x1400x24 --timeout 95`.
Обычные cases: `SV_C015_PARITY=1 SV_C015_INPUT_PARITY=1`, аргумент wide/small;
small-big дополнительно `SV_C015_SMALL_BIG=1 SV_C015_VARIANT=big`;
OpenGL — `SV_C015_RENDERER=opengl`. Compatibility cases вместо PARITY/INPUT:
`SV_C015_GRAPHICS_COMPAT=1 SV_C015_VARIANT=graphics-compat`, wide/small/OpenGL.
Каждый `command.json` содержит source/binary hashes, exact command/environment,
данные renderer/layout/peer и `sourceChangedDuringRun=[]`.

## Обязательная сверка и закрытые замечания

Использован актуальный HTML reference:114 sources/assets hashes совпали с
[captured reference](../.scratch/sv-c015/visual/reference-source-hashes.json).
Общие title/controls/body/key/status/help сверены с настоящими browser frames.
Local/World, baseline16-entry key/current sector, compatibility notice и реальные
80×24/46 данные — явные approved/required additions к HTML, не demo metadata.

При review исправлены:

- потеря Ctrl-R при ограничении GAME entry;
- delayed NumLock text после pan мог удвоить действие;
- selector palette scenario изначально не доказывал stationary update;
- compatibility notice перекрывал overview title: теперь имеет собственную
  полосу между Local/World и полной сеткой, включая small и OpenGL.

Первые неуспешные native attempts были ошибками fixture: expected rogue option
и map-only runner для identity surface. Они исправлены; failed artifacts
сохранены отдельно и не считаются PASS.

[Личный просмотр](../.scratch/sv-c015-followup-2026-11-21/personal-image-review.md),
[независимый source review007/008](../.scratch/sv-c015-followup-2026-11-21/independent-render-review.md),
[source review009](../.scratch/sv-c015-followup-2026-11-21/independent-input-review.md),
[source review010](../.scratch/sv-c015-followup-2026-11-21/independent-graphics-review.md),
[image review007/008](../.scratch/sv-c015-followup-2026-11-21/independent-images-review.md),
[image review009/010](../.scratch/sv-c015-followup-2026-11-21/independent-input-graphics-images.md).

Финальный [независимый010 image closure](../.scratch/sv-c015-followup-2026-11-21/independent010-final-images.md)
проверяет actual map/tile, before/after rejection и исправленную полосу notice
на software wide/small и OpenGL. Ранее отмеченный010 raster evidence gap и
перекрытие title закрыты, а не перенесены в будущий этап.

## Границы

[Финальная машинная сверка](../.scratch/sv-c015-followup-2026-11-21/final-verification.json):
8/8 native runs exit0; sourceChangedDuringRun/currentSourceMismatches пусты;
canonical и legacy/shared hashes не менялись, C011 index unchanged, ссылки
документов существуют. [Artifact hashes](../.scratch/sv-c015-followup-2026-11-21/artifact-sha256.json)
и [изолированный diff007–010](../.scratch/sv-c015-followup-2026-11-21/followup.patch)
сохранены отдельно от прежнего dirty tree. Existing code graph обновлён:
[лог](../.scratch/sv-c015-followup-2026-11-21/graph-update.log).

Это Linux evidence четырёх исправлений; full canonical acceptance C0157/21
и пользовательская приёмка остаются отдельными. Поздние C016/C028/C044/C053/
C055/C061 consumers имеют конкретные задачи в [аудите](tasks/c015/parity-audit.md).
Нового настоящего old-server roundtrip не выполнялось:4.9.2.0 — controlled peer;
pre4.8.1 font fallback доказан production core/resource/report путём.
Windows/MinGW/Wine отложены; физический GPU/DPI/Wayland этим Xvfb не проверены.
