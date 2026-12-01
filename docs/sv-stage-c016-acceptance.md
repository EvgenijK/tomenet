# C016 — решение о приёмке

Статус: **accepted — Linux core/native, согласованный просмотр и поиск сообщений**,
2026-12-01. Основание — прямое решение пользователя: **«этап проинят, запуш в репозиторий»**.

C016 и реализованные задачи SV-C016-001–013 приняты в текущих проверенных
границах. Приёмка включает последние исправления R1/P2 и N1/P3 после отдельных
технических постановок, реализации другими агентами и независимой перепроверки.

## Принятый результат

- Одна постоянная панель и логическое окно истории с режимами All, Chat,
  No chat, Chat + important; независимые источники панели и истории.
- Ctrl+P выбирает All, Ctrl+O — Chat + important также в открытой истории.
- Bounded history, baseline routing/filtering/bundling, navigation и anchors,
  встроенные Find/Mark/regex с сохранённой семантикой старого клиента.
- Backspace и contextual Escape, постоянный результат применения поиска,
  прокрутка, scrollbar, unread/latest и согласованное оформление.
- Скрытые служебные строки не увеличивают unread; видимые одинаковые
  поступления учитываются отдельно до display bundling.
- Character затемняет и блокирует Messages; h/H переключает вкладки Character.
- Строка сообщений привязана к полной области карты; окно истории имеет
  согласованный неактивный Message placeholder. Исходящий чат остаётся C028.
- Production delivery/notes/clone, ordered preference messages, Martyr и
  подтверждаемый idle recipient contract; частные реакции локализованы в SV.

[Основной evidence](sv-c016-evidence.md),
[визуальные исправления](tasks/c016/visual-review.md) и
[финальная перепроверка](tasks/c016/review-fixes-2026-12-01.md) сохраняют исходные
результаты, RED/GREEN, команды, source/object hashes и ограничения. Финальная
общая Linux сборка, existing production core с ASan/UBSan/LeakSanitizer,
адресный unread UI и23 шага с настоящим локальным сервером в Xvfb/OpenGL прошли.
Независимые reviewers подтверждённых незакрытых замечаний не нашли.
Final executable SHA256:
`df0945852ea91db4d642ecfb0a627ff37e2060c661aa2e627a099ae2823958e4`.
Новые runtime проверки при записи приёмки не запускались: код совпадает
с указанной проверенной сборкой.

В репозиторий отправляются production-код, минимальные тесты, постановки,
сводные review/evidence документы и это решение о приёмке. Сырые `.scratch`
логи, snapshots, build manifests и профили остаются локальными артефактами;
ссылки на них в исторических отчётах относятся к рабочему checkout и не
означают публикацию этих данных в GitHub.

## Сохранённые границы

Denominator —9 outcomes/28 obligations. Canonical IDs, allocation,
prerequisites/conditions и runtime registration автоматически не меняются;
planning snapshot и исторические metadata сохраняются. Приёмка не означает
PASS непроверенных ветвей или поздних consumers.

SOUND→lightning, actual idle/page audio — C055; chat editor/send — C028;
export — C029; actual final-review/death caller — C032; clipboard — C042;
macro runtime — C053; capture — C061. Поздние option forms сохраняют своих
владельцев. Согласованные pending границы003/007 не выдаются за реализованные
audio branches. Windows/MinGW/Wine остаются отложенными.

Новые дефекты принятого C016 оформляются в текущем на момент обнаружения этапе,
без добавления новой работы в C016. Приёмка не запускает следующий этап.
