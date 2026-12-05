# C013 — отложенная self-highlight опция

Статус: deferred by user, 2026-11-17; реализация/PASS не заявлены.

При реализации и реальном просмотре HTML/native обнаружено, что основной
макет показывает символ игрока, но не задаёт отдельный вид включаемой
`highlight_player` подсветки. Settings policy требует semantic self indicator,
поэтому его форму нельзя считать согласованной по обычному demo `@`.

Пользователь выбрал: «Отложить эту опцию до отдельного UX-решения».
Это исключение относится только к visual effect опции
`capability.options.highlight-player` (canonical owner C047). Серверный символ
игрока, decoded self position и обычная карта остаются обязательны C013.
Опция не получает фиктивный PASS и не стирается из canonical allocation.

До последующей реализации при [C047](../c047/README.md) требуется согласовать
конкретный self-highlight вид по реальному макету/кадрам, затем подключить
on/off к существующему semantic self indicator и проверить его на production
карте без изменения glyph identity или replay при redraw. Не переносить сюда
полный C047 UI; расширение набора проверок согласовать отдельно.

Данная отсрочка не блокирует остальные C013 core/native/visual результаты;
их evidence сохраняет точные checked/pending границы. Пользовательская приёмка
всего C013 и canonical runtime registration — отдельные действия.
