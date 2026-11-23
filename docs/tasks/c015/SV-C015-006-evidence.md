# SV-C015-006 — coverage и evidence C015

Уточнение 2026-11-21: [parity audit](parity-audit.md) обнаружил пропуски
глобальной карты. До closure007–010 и повторной адресной проверки их production
consumers не объявлять общий PASS C015. Evidence 2026-11-20 сохраняется в прежних
границах; новые source findings не являются runtime evidence исправлений.
В сводке должны быть ссылки на конкретные map integrations C016/C028/C053/C055/C061,
а не только названия поздних этапов.

Статус: **accepted — scoped evidence7/21; canonical registration отдельно**, 2026-11-23.
Labels: enhancement

Сводит 7 outcomes / 21 obligations из [snapshot](coverage.json), новых ID нет.
Зависимости: 001–005 и follow-up007–010; этот документ не является evidence выполнения.

## Работа и готовность

1. Для каждого из семи exact IDs перечислить result/lifecycle/allocation-checks:
   проверенный production path, version/build branch, результат и artifact либо
   точный pending/deferred owner. Общие сценарии можно ссылать из нескольких IDs;
   planned test не означает PASS.
2. Использовать только необходимый минимум core проверок, вызывающих настоящие
   SV decoder/input/serializer/model. Mode0/1, normal/big, versions/width/RLE,
   8 direction masks+center, bounded selector/two-step Esc, exact LOCATE exit,
   resize/focus/disconnect/stale и parent/macro restoration свести без дублирования.
   В тот же order/once-only сценарий входят Local↔World, surface transitions
   с LOCATE0 before MAP, close/reopen и no-panel-change без обязательной reply.
   Для решённого Q2a проверить floor24 при normal/big, world24/46, marker/no-marker,
   полный набор строк без trailer и со старым trailer перед новым marker/row0;
   использовать тот же focused набор001, не создавать отдельную suite.
3. Зафиксировать UI reachability и [адресную visual сверку](visual-acceptance.md)
   на final source/build. Сам по себе framed/discarded MINI_MAP или snapshot
   карты не доказывает working overview/locate. Child chat/capture и полные macro
   consumers остаются pending своим поздним этапам до actual integration.
4. Итоговое evidence добавить в docs/sv-c015-evidence.md только по фактическим
   результатам. Canonical runtime registration и пользовательская приёмка —
   отдельные действия; сохранённые canonical pending не менять этим планом.

Linux обязателен. Canonical Windows conditions сохранены в snapshot как источник,
но текущие Windows/MinGW/Wine checks deferred и не блокируют Linux приёмку.
Не назначать старую full matrix; расширение suite согласуется заранее.
Фактические результаты выполненных core/native/game-server проверок находятся
в [evidence C015](../../sv-c015-evidence.md); полный canonical PASS и
пользовательская приёмка не объявляются.

## Обязательная сверка с макетом

[Visual acceptance C015](visual-acceptance.md) обязательна для общего результата:
006 проверяет комплектность actual browser/native pairs, settings/state mapping,
reference/final hashes, личного и независимого image review и closure findings.
По каждому visual критерию — artifact/result либо точный pending gap; одна ссылка
на CSS или scoped core PASS не означает выполнения. После правок повторяются
затронутые пары на final build; старое evidence их автоматически не принимает.
При незавершённой сверке допустим отчёт core milestone с visual pending,
без заявления полной готовности C015. User acceptance и canonical registration
сохраняются отдельными действиями.

## Результат реализации — 2026-11-20

Production путь реализован. Core и actual native host проверки, обязательные
browser/native wide/small pairs, hashes и независимые reviews собраны в
[evidence C015](../../sv-c015-evidence.md). Software и OpenGL проверены невидимо
на Linux/Xvfb; canonical registration и пользовательская приёмка не выполнены.
Поздние C028/C061/C052–C054 consumers имеют явный pending scope в evidence;
их отсутствие не выдаётся за полный PASS всех21 obligations.

2026-11-21 —007–010 реализованы, проверены и прошли независимый image review.
[Follow-up evidence](../../sv-c015-followup-evidence.md) закрывает новые findings
в точном Linux scope; late consumers/canonical registration/user acceptance остаются отдельно.

2026-11-23 — [принято пользователем в составе C015](../../sv-stage-c015-acceptance.md).
Исторические pending формулировки выше относятся к моменту соответствующих проверок;
точные поздние consumers и ограничения сохраняются согласно решению о приёмке.
