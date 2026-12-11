# C017 — решение о приёмке

Статус: **accepted — Linux core/native, запросы сервера**, 2026-12-01.
Основание — прямое решение пользователя: **«ок, этап принят запуш в репозиторий»**
после запуска текущего нового клиента для просмотра.

C017 и реализованные задачи SV-C017-001–007 приняты в текущих проверенных
границах. Приёмка включает исправления, найденные независимым review и
actual-server image review, с повторной проверкой финальной сборки.

## Принятый результат

- AMT использует production quantity: amount grammar, maximum, отмена0.
- NUM сохраняет signed/factor/all, initial/min/max, повтор ввода и отмену0.
- STR редактирует initial, различает пустой ответ и ESC-string; поле ограничено
  согласованными79 байтами игровой кодировки, NUL дополнительно.
- CFR сохраняет strict/default Yes/default No и version-aware default byte.
- REQUEST_ABORT действует только на generic request и использует правила
  соответствующего primitive; strict CFR0 может остаться pending до Y/N.
- Native child содержит wrapped prompt, editor/caret/selection и pointer
  actions; legacy Ctrl aliases и literal Ctrl+L paste доходят до production owner.
- Atomic typed replies, backpressure retry и buffered ABORT сохраняют порядок
  и однократность; request/pause и generation/sequence boundaries независимы.
- После завершения восстанавливается живой gameplay/map/history parent.
  Постоянная панель сообщений не перекрывает overview; отдельная история
  остаётся доступной поверх карты.

[Итоговое evidence](sv-c017-evidence.md) сохраняет команды, source/object/binary
hashes, scoped native captures, результаты независимых проверок и ограничения.
Production Linux build, existing core с ASan/UBSan/LeakSanitizer, адресные native
input/layout проверки прошли. На настоящем изолированном локальном сервере
final software r4 и OpenGL r5 выполнили по16 запросов с exact-once replies,
серверным потреблением ID/type и `sourceChangedDuringRun=[]`.
Финальных actionable findings нет.

Final executable SHA256:
`4d46dc0a1a7994cbcc98ebd2ae513c44548b99561d963fd96f54266529ae0893`.
При записи решения новых runtime проверок не запускалось: integrity audit
подтверждает совпадение исходников, объектов и binaries с проверенными artifacts.

В репозиторий отправляются SV production-код, минимальные изменения существующих
core checks, постановки, сводное evidence и это решение о приёмке. Сырые
`.scratch` логи, captures, profiles, server instrumentation и build manifests
остаются локальными. Ссылки на них в evidence относятся к рабочему checkout
и не означают публикацию этих данных в GitHub.

## Сохранённые границы

Denominator —9 outcomes/27 obligations. Canonical IDs, allocation,
prerequisites/conditions, planning snapshot и runtime registration автоматически
не меняются. Приёмка не означает PASS непроверенных ветвей или поздних callers.

Полные item/spell/store parents — C021/C022/C024/C027; business server-flow
callers — C035; expanded macro runtime — C053. Local-server checks подтверждают
настоящие serializer/receiver и потребление generic request identity/type,
а не полные игровые business outcomes этих поздних этапов.
Windows/MinGW/Wine остаются отложенными.

Предложение отдельного ручного `/testreqs`-сценария по решению пользователя
не реализовано. Приёмка не запускает следующий этап. Новые дефекты принятого
C017 оформляются в текущем на момент обнаружения этапе, без добавления новой
работы в C017.
