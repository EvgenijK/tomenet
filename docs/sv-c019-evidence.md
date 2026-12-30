# C019 — реализация и проверки выбора направления

2026-12-02. Реализованы задачи [001–005](tasks/c019/README.md).
Сборка Linux `linux-bafdc534e11c1a7cb47f`, SHA-256 `a80407c9072398d0d34c33de1bda014fa90ad8a33737fd202bc9ab730131c5fa`.
Проверены production core и два прогона SV на изолированном локальном сервере.

| Проверка | Результат |
|---|---|
| Default Linux build и `sv-map-ingress-check` | PASS. [Сборка](../.scratch/sv-c019/core/default-build-final.log) · [Результат](../.scratch/sv-c019/core/default-run-final.log) |
| Тот же production core с ASan, UBSan и LeakSanitizer | PASS. [Сборка](../.scratch/sv-c019/core/sanitized-build.log) · [Результат](../.scratch/sv-c019/core/sanitized-run-approved.log) |
| Адресная проверка production SDL под Xvfb | PASS. [Software](../.scratch/sv-c019/core/native-software.log) · [OpenGL](../.scratch/sv-c019/core/native-opengl.log) |
| Локальный сервер, software / wide / normal | PASS, 29 шагов. [r4](../.scratch/sv-c019/actual-server/r4/results.json) · [Параметры запуска](../.scratch/sv-c019/actual-server/r4/command.json) |
| Локальный сервер, OpenGL / small / roguelike | PASS, 29 шагов. [r5](../.scratch/sv-c019/actual-server/r5/results.json) · [Параметры запуска](../.scratch/sv-c019/actual-server/r5/command.json) |

## Production core

Выбор возвращает вызывающему действию результат один раз. Готовое направление
обходит prompt. Проверены текущая таблица направлений, `5/10/11`, Escape,
неподходящая клавиша и отсутствие самостоятельной игровой отправки.
Второе вхождение серверного запроса ждёт своего ввода, `REQUEST_ABORT`
сохраняет область C017. В одном потоке запросы идут вместе с другими
пакетами и обслуживаются без смещения.

Проверен повтор после backpressure без нового входящего пакета.
Игровой кадр ставит в очередь C018 `[90,0,5]`, затем direction reply
`[60,5]` ровно один раз. Отмена напрямую и из C018 завершает выбор без
direction reply. Идентификатор предыдущего запроса и старое поколение сессии
отбрасываются. Проверки включены в существующий
[`sv-map-ingress-check`](../tests/sv/map-ingress.c).

## Локальный сервер и нативный ввод

В обоих прогонах клиент прошёл настоящий login, создание персонажа, MOTD
и игровой цикл. Тестовая консоль отдельного экземпляра вызывает штатный
`do_cmd_bash(..., 11)` и `Send_direction`, размещает допустимую цель и
завершает тестовое соединение. Ответы идут через SDL-ввод, production SV и
серверные обработчики. Каждый запуск использует отдельный loopback namespace,
свежие `save/data/profile`, Xvfb и dummy audio.
[Сборка сервера](../.scratch/sv-c019/actual-server/r5/server-build.json)

На каждом backend получено 11 запросов `[60]`. Сервер прочитал ровно шесть
ответов с кодами `[11,6,5,5,10,5]`. Ответ `11` без цели привёл к новому
серверному запросу, а следующий ответ продолжил Bash. При доступной цели
сервер преобразовал `10` в `5`. Выбор C018 подтвердился в auto (`5`) и
manual (`133`), в обоих случаях перед ответом direction `5`.

Escape, неподходящая клавиша, отмена вложенного C018 и кнопка Cancel не
отправили direction reply. При disconnect с видимым запросом клиент получил
реальный QUIT, очистил direction и target state и тоже не отправил ответ.
Во время C017 CFR запрос направления ждал, а последующее сообщение сервера
уже было видно в истории. Resize до 1024×768 и смена фокуса сохранили
идентификатор выбора.

Адресная SDL проверка подтвердила Shift+8, Shift+=, KP8 с NumLock, защиту
от дублирующего SDL text и устаревших событий, паузу, ожидание первичной
поверхности Character и сохранение владельца ввода до отправки при
backpressure.

Финальные кадры показывают читаемую подсказку и доступные кнопки после
resize, а вложенный C018 использует прежние controls.
[Software direction](../.scratch/sv-c019/actual-server/r4/captures/11-direction-resized.png) ·
[OpenGL direction](../.scratch/sv-c019/actual-server/r5/captures/11-direction-resized.png) ·
[Manual target](../.scratch/sv-c019/actual-server/r5/captures/21-manual-target.png)

## Границы evidence

Вызов Bash из обычного native gameplay остаётся за C020 вместе с остальными
movement callers. Тест на сервере подтверждает действительный ответ на запрос
и его обработку после подготовки через локальную консоль. Предметные,
магические и боевые callers остаются у своих этапов, expanded macros у C053.
[Снимок обязательств](tasks/c019/coverage.json) отражает исходный реестр.
[Решение пользователя о приёмке](sv-stage-c019-acceptance.md) датировано
2026-12-02. Регистрация в реестре выполняется отдельно.
