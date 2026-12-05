# RPG-курсоры: исследование для нового раунда SV

2026-11-25. Предыдущие A–D пользователь отклонил целиком: «все не подходят».
Причина отказа не установлена и здесь не домысливается.

Собраны доступные источники по всем12 названным играм. **Оригинальный artwork
лично подтверждён для Sacred Gold по таблице в руководстве; для остальных11
игр полный визуальный разбор не получен.** Web index
показывает текст руководств/объявлений; PDF screenshots отвечают cache miss
или превышением размера, а CUA в этом проходе вернул пустой список браузеров.
Подпись поисковой картинки не считается личным просмотром. Первоначальный
bulk download PDF был отклонён automatic approval review, но координатор
уточнил происхождение ограничения: пользователь не запрещал чтение PDF,
ограничение относилось к remote media ради обхода показа. После проверки
отдельный official DS1 PDF-read одобрен и выполнен; координатор лично просмотрел
PDF page9 (printed14–15), там текст hammer/hand без artwork курсоров.
Отдельные Sacred1/Sacred2 PDF-read также одобрены, но завершились сетевым
timeout30s. Прямые Blizzard PDF у координатора недоступны из-за несоответствия
TLS hostname; проверка сертификатов не отключалась. Это технические пределы,
не продолжающийся запрет на чтение документов. Матрица не подменяет
недостающие кадры догадками по памяти. Последняя bounded попытка с уже найденным
English Sacred Gold manual mirror успешна: PDF13,933,491 bytes, page16 /
printed15 лично просмотрена. Это существенное уточнение относительно начала
исследования, когда все shape verdicts ещё были state-only.

## Матрица по играм

Все hotspot coordinates и исходные pixel dimensions неизвестны, если ниже
не указано иное. По нарисованному кончику нельзя доказать настоящий hotspot.
Пиксельный масштаб нельзя переносить между версиями, DPI и capture scale.

| Игра / версия источника | Доказательство / state language | Силуэт, материал, кончик, масштаб: границы знания | Источник |
| --- | --- | --- | --- |
| **Diablo I**, original PC manual | Item hover выводит имя; для предмета, требующего цель, обычный cursor заменяется targeting icon. Это отдельное состояние, не ground click effect. | Часто приписываемая игре латная рука подтверждается сторонними историческими обсуждениями, но оригинальный artwork в этом проходе визуально не проверен. Материал, контур, tip и px неизвестны. | [Blizzard original manual, Using Items, p.22](https://ftp.blizzard.com/pub/misc/Diablo.PDF); [историческое обсуждение 2009 года, лишь дополнительное свидетельство](https://www.diablofans.com/forums/read-only-diablo-forums/diablo-iii-general-discussion/18150-the-cursor-multiple-merged-threads) |
| **Diablo II**, original PC manual, не Resurrected | Hover объекта + left click для взаимодействия; взятый из inventory предмет становится изображением под cursor. Вне этого переносимого item-preview нельзя считать shape обычного pointer. | Gauntlet — поддержанный историческими свидетельствами мотив, но original sprite/animation лично не проверены. Никаких вымышленных `(x,y)` hotspot, размера или pixel palette. | [Blizzard manual, Controlling your Character, pp.20–21](https://download.blizzard.com/pub/misc/Diablo%20II%20Manual.pdf); [тот же исторический discussion](https://www.diablofans.com/forums/read-only-diablo-forums/diablo-iii-general-discussion/18150-the-cursor-multiple-merged-threads) |
| **Diablo III**, PC patch 2.4.3 | Blizzard прямо объявляет large cursor option. Раннее обсуждение стрелки в ролике 2009 года не устанавливает финальный дизайн релизной игры. | Release silhouette/material/tip не верифицированы. Есть доказанная вариативность размера, без исходных px. Не называем D3 «такой же gauntlet, как D2». | [Blizzard patch 2.4.3](https://news.blizzard.com/en-gb/article/20426802/patch-2-4-3-now-live) |
| **Diablo IV**, launch accessibility announcement | В официальном материале есть Font and Cursor Resizing. Отдельно описаны player/item outlines; это не mouse cursor. | Форма релизного pointer и материалы не проверены. Число three sizes в тексте относится явно к text; сами cursor px/число ступеней по этому абзацу не утверждаются. | [Blizzard accessibility](https://news.blizzard.com/en-us/article/23954932/combatting-demons-with-accessibility-in-diablo-iv); [настройки с игровым screenshot — дополнительный кандидат для личного просмотра](https://www.techkuda.com/article/diablo-4-how-to-change-mouse-cursor-size) |
| **Path of Exile I**, announcement 12.05.2021 | GGG выпускает cursor skins по цивилизациям Wraeclast и отдельную бесплатную high-contrast альтернативу default. Следовательно, случайный screenshot может показывать cosmetic, а не baseline. | Доказано разделение художественного материала и читаемости. Конкретные формы, материалы, hotspot и размеры не приписываются: официальный демонстрационный ролик найден, но кадры не просмотрены. | [GGG announcement](https://www.pathofexile.com/forum/view-thread/3117393); [официальное embedded demo](https://www.youtube.com/watch?v=l9AWiXDvVnw) |
| **Path of Exile II**, источник UI guide 2026 / EA-era материалы | Найден guide с отдельным Cursor разделом, настройками яркости/размера и inverted mode. Это стороннее руководство с собственными UI иллюстрациями, **не первичное подтверждение текущей версии**. | Default shape/material/tip и полный state set не верифицированы. Каталог PoE2DB может включать общий ассортимент cosmetics: наличие записи не доказывает, что форма — default PoE2. | [UI guide, visual lead](https://mobalytics.gg/poe-2/guides/user-interface); [PoE2DB cosmetics, только каталог](https://poe2db.tw/us/Microtransactions) |
| **Sacred I / Gold**, English Gold manual22.07.2005, printed15 | **Лично просмотрена таблица Mouse Cursor and Symbols.** Default для движения; меч над enemy; открытая рука над usable/pickup; контурный speech bubble над neutral. Glow combat означает выбранный art/spell. | Default — широкий объёмный ромб/щиток, острие NW, зелёно-бронзовая поверхность с тёмным орнаментом. Sword — светлое прямое лезвие NW, гарда и рукоять SE. Hand — светлая раскрытая ладонь, пальцы NW, тёмный край; это usable state, НЕ default. Материал выглядит металлическим, но это визуальное прочтение печатной иллюстрации. Настоящий hotspot, bitmap pixels и animation неизвестны. | [Original English Gold manual, archive mirror](https://sacred-tribute.com/archive/SACRED/SACRED1/Documents/Manuals/English/Gold/gold_manual.pdf); [короткий visual excerpt](sacred-gold-cursor-excerpt.png) |
| **Sacred II: Fallen Angel**, original manual, не Remaster | Руководство прямо описывает context-sensitive cursor и отмечает его цифрой 1 на игровом screenshot. Это хороший первичный визуальный ориентир для будущего просмотра. | Конкретная форма/материал/наконечник/scale не прочитаны из картинки. Наличие context changes подтверждено; их полный список не выдуман. | [Ascaron original manual, Das Spiel](https://www.mogelpower.de/manuals/Sacred_2_Manual.pdf); [producer interview о PC mouse control](https://www.gamespot.com/articles/sacred-2-producer-qanda/1100-6172971/) |
| **Dungeon Siege I**, original manual 2002 | На breakable object pointer становится hammer; на открываемой двери/контейнере — hand. Правый click может прикрепить item к pointer. | **Hammer/hand подтверждены текстом.** Обычный pointer, окраска, ориентация hand и px неизвестны. Hammer не предлагается автоматически превращать в постоянный cursor SV. | [GPG/Microsoft manual на Steam CDN, printed pp.14–15 / PDF page9](https://cdn.steamstatic.com/steam/apps/39190/manuals/DSMANUAL.PDF?t=1592491243) |
| **Dungeon Siege II**, original manual 2005 | Над teleporter pointer становится glove; над enemy — red. Для требующих выбора цели powers отдельно появляется targeting reticle. | **Glove и red enemy state подтверждены текстом**, но неизвестно, сохраняется ли у red та же геометрия. Материал перчатки, кончик и исходные размеры не доказаны. | [GPG/Microsoft manual на Steam CDN, printed pp.6–7,18](https://cdn.akamai.steamstatic.com/steam/apps/39200/manuals/DS2_Manual_LCR.PDF?t=1424447626) |
| **Titan Quest**, original manual / AE community reports отделены | Original manual описывает targeting cursor у навыков. Сторонние AE reports описывают default hand/gauntlet, sword при enemy и target для spells. Эти сообщения не превращены в первичное visual evidence. | Hand→sword — обоснованный candidate motif, но цвет dark gray/brown дан в community complaint, не из лично просмотренного оригинала. Размер и hotspot неизвестны. | [THQ original manual на Steam CDN](https://cdn.akamai.steamstatic.com/steam/apps/4540/manuals/TQManual_US.pdf); [AE firsthand report, также обсуждает замену YoloMouse](https://steamcommunity.com/app/1283970/discussions/0/5358712989066836793/); [AE state report](https://steamcommunity.com/app/475150/discussions/0/343787920119610358/) |
| **Grim Dawn**, PC firsthand report 2015 и официальный guide | Игрок описывает pointing armored hand и sword при enemy. Официальный combat guide полезен для interaction context, но не доказывает форму через этот текст. | Armored hand — свидетельство игрока, **не лично подтверждённый sprite**. Конкретный металл/оттенок/геометрия/size/hotspot неизвестны. | [Firsthand Steam report](https://steamcommunity.com/app/219990/discussions/0/487876474228265858/); [Crate combat guide](https://www.grimdawn.com/guide/gameplay/combat/) |

## Что исключено из доказательств оригинального artwork

- [Mouse X Classic Diablo1/2](https://centerpointgaming.com/cursors/classic-diablo-1-and-2/)
  сам называет набор fan-made tribute и смешивает D1 states с D2.
- [Diablo IV Windows pack](https://www.rw-designer.com/cursor-set/mecca-diablo-iv)
  основан на игре, но расширяет набор до Windows text/busy и не равен оригиналу.
- [Sacred2 cursor pack](https://www.rw-designer.com/cursor-set/sacred-2) и
  [Enhanced Cursors HD mod](https://www.nexusmods.com/sacred2/mods/106?tab=description)
  не принимаются за baseline.
- YoloMouse replacements, controller selection rings, loot icons,
  ground click ripples и item-drag previews не считаются default mouse pointer.

## Вывод перед новым дизайном

1. Надёжно найден другой предметный язык: **рука/перчатка**, а для конкретного
   действия — **меч/молот**. У него есть материальность и игровая метафора,
   которых не было у отвергнутых стрелки, стилуса, листа и открытого угла.
2. Художественная тема и visibility могут быть независимыми: GGG выделяет
   high-contrast отдельно, Blizzard добавляет размер. Это аргумент проверять
   новый курсор при 32 и 40 px на плотном ASCII/tiles, а не только крупным.
3. Постоянный sword имеет риск обещать attack в login/Character. Для SV
   рекомендация начинается с **латной указывающей руки**, а не с weapon state.
4. Дополнительное оригинальное направление — **рунический ключ-артефакт**:
   собственная интерпретация принципа тематических предметов, не заявление
   «в PoE курсор выглядит как ключ». Никакие чужие sprites не копируются.

## Лично проверенный визуальный ориентир

[Четыре cursor illustrations из Sacred Gold manual](sacred-gold-cursor-excerpt.png),
сверху вниз: **default / fight / usable / speech**. Это узкий excerpt оригинальной
таблицы, не Windows pack, не remake и не мод. В частности, нельзя приписывать
Sacred default-hand: оригинал явно отделяет руку для использования объектов
от ромбовидного обычного указателя.

При сравнении с нашими R1–R3 переносится принцип предметности: рука/инструмент
имеют сочленения, гарду или оправу и читаются как вещи мира. Не переносится
распределение действий Sacred: выбор руки как default SV — новое предложение,
а не утверждение «так во всех RPG». У Sacred default более широкий и
орнаментальный; наш R1 имеет узнаваемый жест пальца, R2 сохраняет ясное
оружейное прочтение, R3 пробует полую артефактную форму.

Excerpt получен непосредственно из PDF, page16, при рендере long edge1600:
crop `(185,722,58,288)`. Он показывает форму/материал в печатном руководстве,
**не оригинальный экранный pixel size**. Изображение содержит только четыре
небольшие иллюстрации без текста руководства; полный PDF остаётся временным
исследовательским документом, в deliverables не включён.

Текущий TomeNET prototype уже изучен в первом проходе: его точные источники
и personally viewed login/HUD/Character записаны в
[предыдущем исследовании](../variants-astra/design.md). Используем общий
чёрно-зелёный UI, тонкие бронзово-золотые frames, светлые metal highlights,
но теперь с предметной формой и объёмными деталями. Политика cursor ≠ map
selector/target ≠ text caret остаётся неизменной.
