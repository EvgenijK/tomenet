# Interactive/hover в RPG: что действительно подтверждено

2026-11-25. Исследование через web search/open и первичные руководства;
не каталог default-курсоров. Пользовательский default TomeNET уже выбран,
I1–I3 из прошлого прохода ещё не выбраны.

**Главный результат:** hover интерфейса и наведение на действие в мире —
разные контексты. Руководства подтверждают подсказки UI и отдельные world-action
курсоры, но не дают основания превращать указатель над всеми кнопками в меч/ладонь.

## Шесть подтверждённых контекстов

| Игра / контекст | Что подтверждено | Что нельзя из этого заключать |
|---|---|---|
| **Diablo II, UI-кнопки Interface Bar** | При задержке pointer над control/button появляется короткая подсказка. [Оригинальный Blizzard manual, printed p.17](https://download.blizzard.com/pub/misc/Diablo%20II%20Manual.pdf) | Текст подтверждает tooltip, но не доказывает неизменность или смену формы pointer. Кадр перехода default→UI-hover не получен. |
| **Dungeon Siege II, UI навыков/сил** | Hover показывает информацию; в схеме подписаны Skill details / Power details (hover). [GPG/Microsoft manual, printed pp.15–18 / PDF pp.9–11](https://cdn.akamai.steamstatic.com/steam/apps/39200/manuals/DS2_Manual_LCR.PDF?t=1424447626) | Подтверждён канал обратной связи через UI. Конкретный hover sprite из этого текста не известен. |
| **Sacred Gold, usable/pickup в мире** | Курсор становится открытой ладонью над дверью, контейнером или подбираемым предметом. Таблица artwork лично просмотрена повторно. [Оригинальный manual на Steam, printed p.15](https://shared.akamai.steamstatic.com/store_item_assets/steam/apps/12320/manuals/manual.pdf?t=1754079458), [проверенный короткий excerpt](../rpg-research/sacred-gold-cursor-excerpt.png) | Это world-use, а не доказанный курсор всех UI-кнопок. Нельзя объявлять руку default Sacred. |
| **Sacred Gold, neutral NPC** | Вместо обычного указателя появляется speech bubble; artwork в той же лично просмотренной таблице. [Тот же manual, p.15](https://shared.akamai.steamstatic.com/store_item_assets/steam/apps/12320/manuals/manual.pdf?t=1754079458) | Speech обозначает разговор, не общее «кликабельно» и не hover вкладки. |
| **Dungeon Siege I, открываемый объект / разрушаемый объект** | Pointer меняется на hand для двери/контейнера, на hammer для breakable. [GPG/Microsoft manual, printed pp.14–15 / PDF p.9](https://cdn.steamstatic.com/steam/apps/39190/manuals/DSMANUAL.PDF?t=1592491243) | Текстовое подтверждение семантики. Artwork не подтверждён; hammer нельзя переносить на все доступные действия. |
| **Dungeon Siege II, teleporter / enemy** | Над teleporter — glove, над enemy — red pointer. [Оригинальный manual, printed pp.6–7 / PDF p.5](https://cdn.akamai.steamstatic.com/steam/apps/39200/manuals/DS2_Manual_LCR.PDF?t=1424447626) | Red доказывает изменение цвета, но не сохранение формы. Glove — конкретное действие в мире, не UI-hover. |

## Полезная, но ограниченная зацепка: Path of Exile

GGG первично подтверждает отдельные художественные cursor skins и бесплатный
high-contrast вариант — это настройка оформления/видимости, **не доказательство
hover-перехода**. [GGG announcement, 12.05.2021](https://www.pathofexile.com/forum/view-thread/3117393).
В обсуждении и firsthand reports встречается Enable Hover Cursor; игроки
описывают его для NPC и inventory item. Это свидетельство существования
отдельного hover, но точная геометрия/цвет и UI-кнопки визуально не проверены.
[Первичное сообщение игрока о собственном наблюдении](https://www.reddit.com/r/pathofexile/comments/nd2ysc).
Официальный [деморолик cursor pack](https://www.youtube.com/watch?v=l9AWiXDvVnw)
найден, но просмотр кадров недоступен; по нему здесь не заявляется artwork.

## Граница доказательств

Новых достоверных пар кадров **default→UI-hover** в названных играх получить
не удалось. CUA вернул пустой browser inventory; web video — cache miss;
Blizzard PDF дал индексированный текст, но direct fetch502. Лично проверенная
форма остаётся Sacred Gold world-action, не UI-hover. По Diablo I/III/IV,
PoE II, Sacred II, Titan Quest и Grim Dawn новых надёжных данных именно о
UI-hover нет; прошлые сведения о default, размере, targeting и mods не
засчитываются как подтверждение. Неизменный UI pointer, полный световой
акцент и action badge ниже — **наши предложения**, не обнаруженные игровые факты.

## Что переносим в SV

1. UI уже может сообщать доступность через сам control/tooltip; отдельная
   форма cursor не обязательна по самой природе hover. Это проектный вывод
   из разделения каналов, не утверждение «в Diablo II курсор не меняется».
2. Смена на руку действительно встречается для usable world-объектов.
   Для универсального UI interactive её можно исследовать как метафору,
   но применять сознательно, а не копировать контекст Sacred/DS.
3. Отдельный заметный сигнал лучше проверять целиком при32/40px. Микровставка —
   лишь один способ; сравним усиление всей стали, отдельный бейдж и другой силуэт.
4. Sword/hammer/red enemy и targeting не входят в новый interactive SV.
   Все визуалы оригинальны, чужие sprites не копируются.
