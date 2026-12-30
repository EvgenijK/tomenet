# C043 — Party, guild и hostility

Статус: future implementation; party receive stub не является приёмкой C043.
Labels: enhancement, needs-triage

Canonical allocation остаётся в [native coverage](../../capabilities/native-coverage.json),
включая `capability.social.read-party` и остальные social outcomes. Эта запись
фиксирует интеграционное обязательство, не заменяет полный план задач этапа.

## Comments

2026-11-20 — для продолжения настоящего входа C014 пользователь явно поручил
временную заглушку `PKT_PARTY`. В `src/client/sv/protocol/protocol.c` она
использует bounded atomic framing существующего startup-prefix decoder и
применяет полный пакет как NOOP. Все три строки намеренно теряются; состояние
принадлежности, IronTeam, сброс party chat при выходе и social UI не реализованы.
Это не заявка на social parity/result/lifecycle/wire acceptance. GUILD и другие
пакеты таким разрешением не охвачены.

При реализации C043 заменить stub семантическим decoder/model/consumer по
`Receive_party` baseline, сохранить исходные name/member/owner, derived mode,
replace/clear/generation lifecycle и применимый chat fallback, подключить
действительные surfaces/actions. Временную проверку framing адаптировать к
production semantic path; stub не должен остаться параллельным поведением.
[Контракт C014](../c014/source-contract.md),
[отчёт заглушки](../../../.scratch/sv-c014/real-login-2026-11-20/party-stub/report.md).

2026-11-20 — последующим явным решением пользователь распространил ту же
временную заглушку на `PKT_GUILD` (153). Теперь PARTY/GUILD используют общий
atomic bounded framing трёх строк и NOOP. Guild name/member/owner намеренно
теряются; membership, guild chat fallback, configuration и UI остаются pending.
GUILD_CFG, party stats и прочие пакеты не охвачены этим исключением. При
реализации C043 заменить обе receive-only заглушки полной семантикой legacy;
текущий PASS framing не является result/lifecycle/wire acceptance C043.
[Отчёт GUILD](../../../.scratch/sv-c014/real-login-2026-11-20/guild-stub/report.md).


2026-11-20 — следующим явным решением пользователь согласовал временный приём
`PKT_GUILD_CFG` (132). Существующий startup-prefix decoder атомарно фреймирует
семь int32 и counted strings, protocol потребляет полный пакет как NOOP.
Настройки, права, guildhall и список adders намеренно не применяются.
C043 должен заменить CFG-заглушку семантической обработкой по
`Receive_guild_config`, вместе с ранее записанными PARTY/GUILD obligations.
Это не result/lifecycle/wire acceptance и не разрешение заглушек других пакетов.
[Отчёт GUILD_CFG](../../../.scratch/sv-c014/real-login-2026-11-20/guildcfg-stub/report.md).
