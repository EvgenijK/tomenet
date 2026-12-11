# C014 — baseline, текущее состояние и открытые вопросы

Сверка трёх агентов с текущим рабочим деревом, 2026-11-17. Только планирование:
код не изменён, проверки не запускались. Graphify query выполнен до поиска;
выводы уточнены по исходникам. Строки ниже — ориентиры текущего дерева.

Нормативны [CONTEXT](../../../CONTEXT.md), [архитектура SV](../../sv-architecture.md),
ADR [0001](../../adr/0001-separate-session-interactions-and-ui.md),
[0002](../../adr/0002-main-thread-state-ownership.md),
[0003](../../adr/0003-explicit-module-connections.md),
[0004](../../adr/0004-revision-based-ui-views.md),
[0005](../../adr/0005-session-scoped-work.md),
[0006](../../adr/0006-errors-and-overload.md),
[session policy](../../capabilities/session-policy.md) и
[session reconciliation](../../capabilities/session-reconciliation.md).
Пользовательское правило SV isolation имеет приоритет над прежними требованиями
общей реализации. Canonical allocation сохранено в [snapshot](coverage.json).

## Исходное production состояние при планировании

| Источник | Уже реализовано / что достроить |
|---|---|
| `src/client/sv/login/flow.c:1068`, `sv_login_flow_take_preparation` | Once-only transfer удерживает flow/socket/app/character preferences. Это не placeholder LIVE_HANDOFF. Нужен многосессионный application owner |
| `src/client/sv/login/preparation.c:9` | Retained app, negotiated state/resources, application preference clone и occurrence acknowledgements. Application и session lifetimes нужно разделить для reconnect |
| `src/client/sv/login/native-run.c:310`, `sv_session_preparation_run_native` | Настоящий bounded input/read/write/tick/present, deferred FIFO до raw tail и сохранение partial output; результат пока int, без нового login цикла |
| `native-run.c:269`, `SvLiveNativePending` | Уже есть generation/request/pause/epoch для retained input. Полный close/reopen и старые callbacks требуют integration evidence |
| `native-run.c:1275` и `preparation.c:137` | Lua/fonts/audio/graphics/SDL уже переживают pregame→live. Их финальный owner сейчас single-use preparation: сохранение через несколько sessions не реализовано |
| `preparation.c:280`, PKT_QUIT | Reason извлекается, затем SV_CLOSED; native caller завершает loop. Baseline reconnect policy и semantic parent result отсутствуют |
| `src/client/sv/protocol/protocol.c:186`, `:210` | PKT_RELOGIN известен baseline registry, но не поддержан live decoder. Нужен полноценный typed lifecycle control |
| `flow.c:700`, `:808`; `preparation.c:113` | Account history begin/finish и доступ уже существуют. Требуются once-only boundaries настоящего relog/quit и message-files sink binding; не писать второй файловый алгоритм |

C014-005 уже имеет scoped Linux evidence от17.11: bounded loopback connection →
retained preparation → production native map/control consumer. Это не полный
TomeNET server corpus и не приёмка четырёх outcomes. Ссылки и branch limits —
в [C013 evidence](../../sv-c013-evidence.md). Поддержка части stream не разрешает
молча пропускать known late packets или хранить бесконечный stream без consumer.

## Семантика baseline

| Источник | Обязательство |
|---|---|
| `src/client/c-init.c`, startup/Net_start/Input_loop | После selected/created PLAY принять coherent identity/map/profile до gameplay; сохранить baseline macro precedence и readiness gates |
| `src/client/nclient.c:2004`, Receive_quit | Различать literal `client quit`, RETRY_LOGIN/ALWAYS_RETRY_LOGIN, обычные server reasons и death-specific ветви; retry любого disconnect не следует из baseline |
| `src/client/nclient.c:2053`, Receive_relogin | Exact host/port/account/password/character/reason/delay. Partial packet без partial apply; delay×100ms в SV — неблокирующий deadline |
| `src/client/c-init.c:3769`, retry_contact | Portal target заменяет connection identity; старые macros/world/requests не смешиваются с новыми |
| `src/client/c-init.c:3436`, quit_hook; nclient.c Input_loop | Quit/optional save-chat/history/cleanup и применимый Ctrl-Q retry contract. Не переносить blocking UI loop |
| `docs/capabilities/session-policy.md:24`, `:34`, `:289` | Credentials связаны с точной target identity, provider results с login operation; секреты приватны; profile/macro load order уже определён |
| Existing C014-001/002, settings.exit-unsaved | History save независим от settings Save и export; CFG/OPT на exit не сохраняются автоматически |

Реализация уточняет активные guards и reason table по baseline, а не угадывает
новую retry policy. `/quit` остаётся server/chat route, новый local slash parser
C014 не нужен. C032 владеет полной death/final-review сценой; C014 — безопасной
lifecycle boundary/continuation к ней.

## Инженерные решения в задачах

- Устойчивый application owner и semantic live result; развить существующий
  host, без второго socket/decoder/runtime. UI/network продолжают обслуживаться
  при cancel/relogin/export wait.
- `SvApp` generation локален объекту (`app.c:109`); новый app может снова иметь
  generation=1. От callbacks старого owner защищает согласованный session/owner
  token или reuse/reopen owner, а не сравнение только локального числа. Конкретный
  интерфейс выбирается реализацией по ADR-0005, пользовательский вопрос не нужен.
- Отзывать bindings до destroy; application Lua/sticky audio/Guide flags и
  ресурсы переживают sessions, session work — нет. Existing first transfer не
  нужно реализовывать повторно.
- Единственный профиль/occurrence owner, consume/cancel по получателям.
  C016/C029/C052/C053 actual combined flows остаются поздними обязательствами,
  без fake recipients и новых обратных prerequisites. Полный canonical enter-game
  требует macro layers: scoped C014 core acceptance не объявляется полным PASS
  до подтверждения соответствующего результата.
- Canonical reconnect/portal prerequisites включают session.disconnect (C032).
  Общий close core можно подготовить сейчас, сохранив эту запись и pending
  canonical readiness; это не перенос всего C032 назад в C014.

## Согласованное размещение — 2026-11-20

Пользователь принял все три индикатора варианта A прототипа: AFK справа
в заголовке STATUS EFFECTS, серверный extra под сеткой 3×8, PbTrav в existing
Blows / Round value. UX-вопрос C012-DA-06 закрыт; production реализация и actual
live acceptance остаются задачей [010](SV-C014-010-live-hud-acceptance.md).
Новых Character/StatusDetails блоков или иконок решение не вводит. Extra
сохраняет opaque bytes/цветовые роли, не парсится по текущему серверному тексту.
Demo small scaling и произвольно длинный extra не получили runtime acceptance.
Self-highlight отдельно отложен пользователем до C047.

## Пределы проверки

[Обязательный visual contract](visual-acceptance.md) конкретизирует адресную
сверку C014 с макетом по поручению пользователя 2026-11-20. Его реальные пары,
production provenance и closure findings обязательны задачам 006–011;
001–004 используют ту же проверку интеграций без отдельных suites.

Минимальные production-path Linux checks на том же lifecycle owner; существующий
`tests/sv/lifecycle.c` проверяет app close/open, но не отсутствующий supervisor.
Не принимать bounded peer за полный actual server round trip. Existing canonical
renderer/version/lifecycle требования сохраняются; непроверенные branches
помечаются pending, новая suite/provider matrix требует предварительного
согласования. Автоматический SDL запуск только невидимо по tests/README.sv.md;
Windows/MinGW/Wine deferred. Этот анализ не является runtime evidence.


## Реализуемый production путь — 2026-11-20

`login/native-run.c` удерживает application owner через несколько production
login/preparation/live циклов. `protocol/lifecycle.[ch]` возвращает atomic private
control и semantic quit/retry/portal/failure/final-review result; normal build
сохраняет baseline guard SERVER_PORTALS, supported TEST_SERVER включает portal.
Новый login использует fresh app generation; старые controls/input/queues не
переходят в следующую session. Окно, Lua и application resources остаются у caller.

`login/close.[ch]` сохраняет parent continuation, account/generation и invocation
policy для позднего C016/C029 child. Отсутствие child обозначено как deferred,
не как успешный export. Preparation подключает production message-files sink;
его нефатальные file notices передаются отдельным local semantic notice.
History остаётся у account attempt и заканчивается до переключения identity;
CFG/OPT autosave не добавляется. Application occurrence acknowledgement ledger
живёт у application flow, character overlays и их pending work — у attempt.

HUD реализует approved A: AFK header, colored opaque footer, existing PbTrav
value. Footer участвует в height fitting; actual visual findings и состояние
финальных проверок фиксируются в [C014 evidence](../../sv-c014-evidence.md).
Этот раздел описывает код; полнота runtime/visual проверок определяется evidence,
а не самим наличием interfaces. Canonical и пользовательская приёмка отдельно.


## Явное исключение пользователя: временный PARTY stub — 2026-11-20

После обнаружения обязательного PARTY в настоящем startup stream пользователь
поручил оставить заглушку приёма, а поведение party — этапу C043. Поэтому
`PKT_PARTY` временно полностью фреймируется существующим bounded production
decoder трёх строк и применяется как NOOP; данные не сохраняются. Это осознанно
не реализует membership, IronTeam, chat fallback или social UI. Прежние требования
к отсутствующим consumers сохраняются для всех остальных пакетов. Неполный
PARTY ожидает продолжения, некорректный пакет завершает обработку ошибкой.
C043 должен заменить эту заглушку полноценной семантикой, а не наращивать
её как реализацию social outcome. [Будущий владелец](../c043/README.md).


## Расширение явного исключения: GUILD — 2026-11-20

Пользователь отдельно подтвердил временную заглушку для `PKT_GUILD`,
аналогичную PARTY. Общий production case использует тот же atomic bounded
framing трёх строк и NOOP; поля гильдии намеренно не сохраняются. Это не
реализует membership, guild chat fallback, configuration или UI.
Неполные/повреждённые пакеты сохраняют WAITING/error соответственно.
`PKT_GUILD_CFG`, party stats и другие late packets этим решением не разрешены.
Полную семантику PARTY/GUILD и замену заглушек сохраняет [C043](../c043/README.md);
canonical allocation/acceptance не изменены.


## Расширение явного исключения: GUILD_CFG — 2026-11-20

Пользователь отдельно подтвердил ту же временную заглушку для `PKT_GUILD_CFG`
(132). Общий case PARTY/GUILD/GUILD_CFG использует существующий bounded atomic
startup-prefix framing; CFG содержит семь int32 и число строк, заданное одним
из полей. Только полный корректный пакет потребляется как NOOP, настройки
гильдии намеренно не сохраняются. Partial input ждёт, malformed/count overflow
не скрываются. Это не guild configuration consumer и не приёмка C043.
Иные late packets этим разрешением не охвачены. [C043](../c043/README.md) должен
заменить все три receive-only заглушки полной семантикой.

При review учтена меньшая ёмкость live protocol buffer относительно startup-prefix:
полный live buffer при WAITING явно даёт INPUT_OVERFLOW вместо остановки без
прогресса. Это проверено тем же core сценарием с корректными ограниченными
строками и незавершённым остатком. Настоящий a09 прошёл CFG и остановился на
SKILL_MOD (65); runtime snapshot предшествовал этому edge guard, поэтому
финальный guard подтверждён core и отдельным replay, а не полным a09 на final build.

## Согласованный batch startup — 2026-11-20

Пользователь принял предложенный набор оставшихся 19 типов. Точные исключения,
настоящие TITLE/STATE consumers, обязательный INVENTORY_REV ACK и ограничения
поздних outcomes заданы в [контракте временного приёма](startup-receive-exceptions.md).
Он дополняет прежние точечные PARTY/GUILD/CFG разрешения; остальные требования
к неизвестным пакетам, bounded ingress и полноценным будущим consumers сохраняются.


## Последующее расширение временных consumers на 41 тип — 2026-11-20

Пользователь поручил per-packet анализ, проверку оркестратором и реализацию
оставшихся 41 известных типов. Выбранные способы, реальные replies, ограничения
и поздние owners заданы в [новом контракте](temporary-packet-handlers.md).
Это дальнейшее расширение прежнего batch19, без blanket skip неизвестных типов
и без автоматических игровых подтверждений. Linux build/core всех 41 типов,
focused c011-controls и actual isolated local4.9.3 wholeowner create/select
Draconian проверены; scoped результаты и оставшиеся runtime/EU ограничения
зафиксированы в [контракте](temporary-packet-handlers.md) и C014 evidence.
