# SV-C015-001 — semantic overview receive и модель

Статус: **accepted — Linux core/native в проверенных границах**, 2026-11-23.
Labels: enhancement

Обеспечивает C015, отдельного owned capability ID нет.
Зависимости: C013 decode configuration/map grammar; C014 production host.

## Работа и готовность

1. Заменить temporary обработку MINI_MAP(55)/MINI_MAP_POS(134) production C015
   decoder → semantic update → session presentation model. Убрать notice
   unavailable только при наличии реального consumer. Разделить overview и
   main-map destinations; входящая overview строка не меняет main-map cells.
2. Сохранить 80-column wire grammar: glyph widths, legacy/Unicode versions,
   negotiated char_transfer_bytes, GRAPHICS_BG_MASK, RLE, signed row и exact
   consumed bytes. MINI_MAP_POS: >=4.8.1.2 содержит y_offset/u32 glyph,
   >=4.8.1 — u32 без offset, старые — byte glyph. История50b08e05b вводит
   MINI_MAP_POS в server4.5.5.1; более старый peer может не прислать marker.
   Текущий sender также gate-ит отправку по client version >4.5.5;
   layout decoder выбирается по server_version. Marker optional для completion:
   не ждать его безусловно и не вводить новый unsupported-version cutoff.
   Перед mutation проверять
   целиком строку/marker; split не меняет cells, position, revision или completion.
3. Хранить ограниченную overview модель с row validity, marker provenance,
   requested mode, readiness и generation. Не читать Term и legacy globals.
   Wire geometry не выводить из размера окна; 963-byte maximum существующей
   row grammar не служит основанием увеличивать buffers заранее.
4. Применить решённый [Q2a](source-contract.md): floor — строки0..23 в normal
   и big; world —0..23/0..45 по negotiated geometry. Ready только после полного
   набора строк текущего burst в sender order. Marker перед строками optional;
   без него карта готова, но marker-dependent selector не получает фиктивных
   данных. MINI_MAP(-1) потребляет ровно3 bytes, без row payload: это optional
   trailer, не completion gate и не завершение следующего burst. При refresh
   исключить показ смеси разных bursts; не вводить выдуманный wire request ID.
   Один отправленный MAP + один pending action; дальнейший input явно busy.
   Каждый принятый action отправляется once-only после drain прежнего ответа.
   Следующий MAP можно отправлять после последней строки без ожидания trailer;
   ordered transport доставит старый trailer до marker/row0 нового ответа.
   Геометрия и authoritative kind принадлежат конкретному burst, wire resize
   откладывается до boundary. Полная policy и source proof — в Q2a.
   Это относится также к Local ↔ World и быстрым переключениям: новый requested
   mode/readiness не присваивает старые строки новому ответу; очередь bounded,
   неподдерживаемый переход имеет явный результат без частично сменённого mode.
5. Late rows после close потребляются без reopening/drawing. Close очищает
   surface/selection и отменяет неотправленный pending action, но сохраняет receive/drain
   состояние текущего ответа до подтверждённой boundary. Same-session reopen
   не смешивает старые rows с новым ответом; session generation этого не решает.
   Relog/reset очищает session-owned state; stale generation не меняет новую
   session. Partial/error/backpressure различаются, overflow имеет явный bounded failure.

Минимальная проверка: один focused набор через настоящий decoder→app/session:
legal version/width/RLE variants, split+adjacent sentinel, malformed/overflow,
normal/big completion с/без end marker, separate destination, close/stale;
mode-switch и close/reopen входят в тот же focused порядок/retry сценарий.
Не писать отдельную реализацию wire поведения для тестов.

[Source contract](source-contract.md), [общие границы](README.md).

## Обязательная сверка с макетом

[Visual acceptance C015](visual-acceptance.md) обязательна для видимого результата
001 на actual native consumer005: floor/world readiness, marker, refresh без
смешения bursts, loading/no-data/error и removal после close/новой session.
Отдельная visual suite для decoder не создаётся: те же browser/native пары и
lifecycle sequence входят в005/006. Core milestone можно отметить отдельно;
готовность native интеграции не следует из успешного framing/model test.

## Результат реализации — 2026-11-20

Production путь реализован. Core и actual native host проверки, обязательные
browser/native wide/small pairs, hashes и независимые reviews собраны в
[evidence C015](../../sv-c015-evidence.md). Software и OpenGL проверены невидимо
на Linux/Xvfb; canonical registration и пользовательская приёмка не выполнены.
Поздние C028/C061/C052–C054 consumers имеют явный pending scope в evidence;
их отсутствие не выдаётся за полный PASS всех21 obligations.

## Уточнение совместимости после parity audit — 2026-11-21

Первоначальная гипотеза о graphics2/single-mask wire у старого SDL3 peer
закрыта source-анализом: штатный SDL3 startup понижает graphics до NONE перед
4.8.1 и dual до NORMAL перед4.9.2.1 (`c-init.c:4256–4268`), а live switch
отклоняет неподдерживаемый режим (`c-util.c:14201–14212`). Неопределённый
background attr старой receive-ветки не является normative fallback для001.

Подтверждён другой пропуск SV — отсутствие этих effective graphics gates
при startup/live adoption. Оба текущих startup/live исправления принадлежат
[C015-010](SV-C015-010-graphics-version-compatibility.md), поскольку C011 уже
принят и не получает новую работу. [C044-002](../c044/SV-C044-002-product-font-settings.md)
позднее проверяет продуктовый consumer того же compatibility owner.
001 должен получать согласованный effective mode после negotiation, а не
создавать новую fallback semantics для недостижимой штатно SDL3 конфигурации.
См. [parity audit](parity-audit.md) и source matrices. Здесь новый decoder bug
и отдельная old-server suite не назначаются; прежний core PASS сохраняет scope.

2026-11-23 — [принято пользователем в составе C015](../../sv-stage-c015-acceptance.md).
Исторические pending формулировки выше относятся к моменту соответствующих проверок;
точные поздние consumers и ограничения сохраняются согласно решению о приёмке.
