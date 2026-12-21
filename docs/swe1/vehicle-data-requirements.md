# Đặc tả yêu cầu phần mềm — VehicleData

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

## Vai trò của tài liệu

VehicleData cung cấp giá trị và quality mới nhất của speed/fuel, đồng thời chuyển tiếp góc nhìn ignition chuẩn từ Power. Consumer đọc snapshot hoặc theo dõi meaningful changes.

CAN adapter của VehicleData nhận speed/fuel mô phỏng. Power là nơi duy nhất quyết định quality ignition. VehicleData không tự trộn CAN với SOME/IP hoặc tạo quyền nguồn mới.

**Thuật ngữ cần biết.**

- **Last-valid/last-input:** mẫu hợp lệ cuối / kết quả kiểm tra input lần cuối; input lỗi không xóa mẫu tốt.
- **Receive age:** tuổi từ lúc TCU nhận mẫu hợp lệ, không phải tuổi phép đo vật lý.
- **Projection/confidence:** bản đọc lại dữ liệu owner khác / mức còn xác nhận được owner đó.
- **Snapshot/gap:** bản trạng thái tại một điểm đọc / dấu gián đoạn yêu cầu đồng bộ lại.

*Biên tập cách trình bày ngày 2026-12-06. Đọc [quy ước trình bày spec](reading-guide.md); các ID, giới hạn và trạng thái Proposed/deferred vẫn giữ phạm vi đã ghi.*

**Document:** SRS-VD-001. **Version:** 0.1 engineering draft. **Ngày:** 2026-12-05, Asia/Saigon.
**Status/profile:** Proposed / `VD-SIM-1`. **Owner/process:** VehicleData / `vehicle-data-service`.
**Môi trường:** Ubuntu trên BBB; laptop chạy nguồn/harness giả lập; mỗi business service một process.
**Evidence:** có [engineering service/build/demo](../../sourceCode/core-services.md), [SWE.2](../swe2/core-services-architecture.md), [SWE.3](../swe3/core-services-detailed-design.md) và [executed verification/trace](../verification/core-services-verification.md). Planned cases bên dưới và [historical draft review](../verification/core-data-services-review.md) không tự thành product PASS. CAN input hiện qua IPC fixture; live configuration/Health/Ubuntu/BBB acceptance còn mở, chưa user baseline.

## 1. Mục đích, nguồn và thẩm quyền

VehicleData cung cấp latest state của ba tín hiệu, hỗ trợ đọc và quan sát có giới hạn; không cung cấp event history đầy đủ.
Nguồn chuẩn: [Vehicle Data SYS.2](../sys2/vehicle-data.md), [service catalog](../sys3/service-catalog.md), [SYS.3 synchronization](../sys3/diagrams/vehicle-synchronization.puml).
Hợp đồng liên quan: [PowerMgr](power-manager-requirements.md), [Lifecycle–Power](lifecycle-power-contract.md), [Config owner](configuration-owner-contract.md).
IPC tái sử dụng [SocketDesignService theo ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md); tên API dưới đây chưa là bound IDL.
Chi tiết dữ liệu/vectors: [signal profile](vehicle-data-signal-profile.md). Sơ đồ: [flow](diagrams/vehicle-data-flow.puml), [resync](diagrams/vehicle-data-resync.puml).

| Thẩm quyền | Nội dung |
|---|---|
| User agreement | Ba signal/domain/cadence/stale threshold; hai trục quality, last-valid preservation; latest-state/coalescing/slow-consumer principles trong SYS.2 |
| User direction | Business service/process độc lập, mô phỏng external, CAN và SOME/IP độc lập; chưa triển khai apps hoặc code trong slice này |
| Engineering proposal | CAN fixture nguyên gốc, encoding, cache protocol, tài nguyên và timing VD-SIM-1; không tự trở thành user acceptance |
| Gate trước affected code | VD-DP-001..006 bên dưới; SYS.2 draft/budget và agreement không phải product verification hoặc compliance evidence |

Ngưỡng freshness đã thống nhất không bị thay bằng framework default. CAN IDs/scale là fixture học tập do assistant đề xuất, không phải DBC/OEM specification.
Tài liệu tham chiếu tinh thần ASPICE; không tuyên bố ISO/AUTOSAR compliance hoặc mức capability.

## 2. Phạm vi và ownership

| Thành phần | Trách nhiệm |
|---|---|
| VehicleData | Sole writer speed/fuel, validation, last-valid receive context, quality, counters, snapshot generation/revision và bounded observation |
| CAN adapter trong VehicleData | Nhận hai classic CAN frame mô phỏng, decode/filter; không tự thành business daemon; không ghi ignition |
| PowerMgr | Canonical ignition writer/quality/input generation/revision/origin timestamps; cách tạo ignition input thuộc Power profile/harness |
| VehicleData ignition projection | Chỉ đọc Power context; giữ nguyên owner facts và tách projection authority khỏi canonical quality |
| ConfigMgr | Durable desired configuration và owner reconciliation; VehicleData sở hữu actual activation, không đọc/ghi trực tiếp Config DB |
| Lifecycle / supervisor | Operating mode, stop intent/enforcement; VehicleData chỉ phản ứng với stop đã quan sát |
| Consumer / harness | Read/observe theo quyền / điều khiển nguồn mô phỏng riêng; read API không là signal setter |

Không bao gồm CAN–SOME/IP arbitration/fusion, physical cross-signal rules, DTC store, MQTT/Telemetry app, operating-mode authority hoặc nguồn điện thật.
Không suy ECU disconnect từ CAN im lặng; input endpoint availability, freshness và process health là các trục độc lập.

## 3. Mô hình dữ liệu và thời gian

Speed/fuel canonical record gồm `signal_id`, typed `value|null`, unit, `value_status`, `last_input_status`, `last_valid_received_at|null` và `receive_age_ms|null`.
`value_status = UNAVAILABLE/FRESH/STALE`; `last_input_status = NONE/VALID/INVALID`. Không dùng quality enum gộp.
Startup chưa có valid input: value/time/age null, UNAVAILABLE/NONE; invalid-only đổi last-input thành INVALID, vẫn UNAVAILABLE và age null.
Input valid, kể cả cùng value, thay last-valid value/time và last-input VALID. Input invalid attributable chỉ đổi last-input INVALID; không gia hạn tuổi.
Age là `floor((snapshot_monotonic - last_valid_received_at)/1ms)`, không âm; so stale dùng độ chính xác clock nội bộ với `age >= threshold`.
Receive time là thời điểm adapter nhận đầy đủ frame tại ingress, không phải thời điểm decoder dequeue hoặc phép đo vật lý; unknown timestamp không thay bằng 0.
Live fixture phát sample hiện tại; v1 không có source measurement timestamp, sequence hoặc khả năng phát hiện mọi historical replay trên CAN.
UTC/time-quality chỉ là metadata; đổi UTC ±1 giờ không đổi freshness. Timestamp khác boot/clock không được trừ trực tiếp.

Snapshot có `contract_version=1`, `boot_id`, `clock_id`, `vd_generation`, `snapshot_revision`, `evaluated_at`, profile/config actual reference và cả ba signal views.
`vd_generation` là identity mới mỗi process instance, không là PID hoặc thứ tự số/từ điển. Revision tăng trong generation khi retained state/metadata đổi; không tăng chỉ vì age trôi.
Một snapshot capture serialized state tại một observation point; các age cùng dùng evaluated_at. Đây không là phép đo vật lý đồng thời của ba signal.
Revision có thể nhảy do quiet valid inputs/coalescing; revision skip đơn thuần không chứng minh mất continuity. Mọi event mang full latest snapshot cùng generation/revision.
Meaningful change gồm value, hai status, source/projection availability/authority hoặc config actual; không buộc event cho mỗi valid sample hoặc mỗi tick age.

### 3.1 Ignition projection và cache confidence

Mỗi ignition view có `last_known_owner_record|null`, `current|null`, `current_authority`, reason, `owner_observed_at` và `source_observation_age_ms|null`.
Owner record giữ nguyên Power/input generation, Power revision, input revision, source snapshot evaluation time, origin last-valid time, input availability, value và hai status.
`last_known_owner_record` là last observed fact với owner `as_of`; disconnect/cache expiry không xóa last-good hoặc viết lại quality đó thành UNAVAILABLE/STALE.
`current` chỉ có khi context được xác nhận; age hiện tại được tính từ origin cùng boot/clock, không từ lúc IPC nhận. Nguồn age và tuổi quan sát dependency được đặt tên riêng.
CONFIRMED xác nhận current owner assessment, không cấp quyền business/idle/operating mode; owner input availability vẫn độc lập freshness.
Trước Power sync, `current=null`, authority UNCONFIRMED/reason DEPENDENCY_UNAVAILABLE; known signal vẫn đọc được và owner history nếu có vẫn truy cập được.
Power có thể không phát event khi nhận valid ignition cùng giá trị. VehicleData revalidate bằng bounded current read; không dựa vào event silence để tự suy owner STALE.
Cache ceiling khi owner báo FRESH là `min(owner_evaluated_at+500ms, last_valid_original_at+3000ms)`; khi owner báo STALE/UNAVAILABLE là owner_evaluated_at+500 ms.
Tại/qua ceiling, phải revalidate trước khi trả `current`; chưa thành công thì current=null, authority UNCONFIRMED/reason CACHE_UNCONFIRMED; giữ last-known record/as_of.
Canonical STALE chỉ lấy từ current Power assessment. IPC receipt/duplicate old evaluation không gia hạn cache; evaluation mới có thể xác nhận cache nhưng không thay last-valid freshness boundary.
Valid equal-value input với input revision mới có thể cập nhật origin trong current read dù không có event; Power/input ordering phải được bind tại VD-DP-003.
Power disconnect làm current authority unconfirmed ngay khi được quan sát. Same-generation reconnect giữ last-known, không tự fresh; native-session resync quyết định current.
Native Power/input generation replacement retire old current state; old records chỉ historical. New generation chưa có valid input thể hiện owner UNAVAILABLE/null, không khôi phục cache fresh.
Power clock khác domain, future/negative age context hoặc revision/origin tự mâu thuẫn làm projection unavailable với reason; speed/fuel và read API vẫn hoạt động.

## 4. API, lỗi và observation protocol

| API | Contract |
|---|---|
| `ReadSignal(signal_id)` | Một view kèm cùng snapshot header; UNKNOWN_SIGNAL khác known UNAVAILABLE, dependency-unconfirmed hoặc invalid-last-input |
| `ReadSnapshot()` | Ba signal views coherent như mục 3; không gọi nhiều ReadSignal rồi gọi đó là atomic multi-signal snapshot |
| `ObserveState()` | Initial/reconnect full latest snapshot và successor stream được establish nguyên tử về ngữ nghĩa; tối đa 8 consumer |
| `GetStatus()` | Lifecycle/readiness/health/reason độc lập source state, applied config ref, bounded counters/quota/continuity state |

Business read/observe là read-only; simulator control dùng đường fixture riêng của adapter/Power, không thêm public injection setter ở API này.
Các lỗi ổn định: AUTH_DENIED, INVALID_REQUEST, UNKNOWN_SIGNAL, UNSUPPORTED_VERSION, RESOURCE_LIMIT, NOT_READY, STOPPING và RESYNC_REQUIRED.
Clock/dependency lỗi là reason trong known signal view; transport timeout/disconnect khác business rejection và không được giả thành value=0/OFF.
Không trả exception text/payload thô hoặc credential; error detail hữu hạn. Canonical error-to-wire/schema nằm trong VD-DP-002.

1. Associate native provider/caller session; validate schema, boot/clock và channel/session trước bind active vd_generation hoặc active Power generation.
2. Binding phải thực hiện atomic get-and-observe, hoặc subscribe trước rồi snapshot+buffer/catch-up có fence tương đương; không dùng read-rồi-subscribe trần.
3. Consumer nhận snapshot R rồi chỉ áp dụng revision >R trong generation đã bind; duplicates/lùi/retired generation bị drop, không refresh tuổi.
4. Unexpected generation event làm authority/continuity unconfirmed và yêu cầu native-session resync; không tự chọn generation mới bằng counter lớn.
5. Latest-state coalescing được phép nếu vẫn giữ successor/latest semantics; không quảng bá intermediate history lossless.
6. Overflow, interruption hoặc không chứng minh successor continuity phải phát explicit gap/RESYNC_REQUIRED hoặc đóng stream quan sát được; client resync current snapshot.

Slow consumer không block ingest hoặc consumer khác. Không phát xong gap được thì đóng channel; không chờ consumer ACK vô hạn khi stop.
Resync không phát backlog cũ như current. Provider restart tạo generation mới và current speed/fuel UNAVAILABLE; ignition chờ current Power sync.

## 5. Software requirements — proposed contract


<a id="swe-vd-001"></a>
### SWE-VD-001 — Giữ nguồn riêng cho từng signal

**Mục đích nghiệp vụ.** Tránh các service cùng ghi ignition hoặc trộn CAN và SOME/IP ngoài phạm vi.

**Yêu cầu chính xác.**

- Chỉ nhận speed/fuel qua mapping VD-SIM-1.
- Ignition chỉ đọc từ Power.

**Giới hạn và xử lý lỗi.**

- Không fusion/arbitration SOME/IP.


<a id="swe-vd-002"></a>
### SWE-VD-002 — Kiểm tra frame trước cập nhật signal

**Mục đích nghiệp vụ.** Giữ giá trị sai hoặc sentinel không trở thành dữ liệu thật.

**Yêu cầu chính xác.**

- Trước cập nhật canonical value phải validate type, domain, DLC/status/padding/sentinel theo profile.
- Giá trị zero hợp lệ phải giữ là dữ liệu.


<a id="swe-vd-003"></a>
### SWE-VD-003 — Khởi động với signal chưa có dữ liệu

**Mục đích nghiệp vụ.** Tránh lịch sử trước restart được coi là input mới.

**Yêu cầu chính xác.**

- Startup speed/fuel và provider generation mới phải null/UNAVAILABLE/NONE.

**Giới hạn và xử lý lỗi.**

- Không load historical cache như fresh.


<a id="swe-vd-004"></a>
### SWE-VD-004 — Giữ mẫu tốt cuối khi có input lỗi

**Mục đích nghiệp vụ.** Giúp consumer còn đọc được giá trị đã xác nhận mà không làm mới tuổi.

**Yêu cầu chính xác.**

- Input invalid của known signal chỉ đặt last-input INVALID.
- Giữ last-valid value/time và không đổi signal khác.


<a id="swe-vd-005"></a>
### SWE-VD-005 — Phân biệt chưa có mẫu tốt với giá trị zero

**Mục đích nghiệp vụ.** Tránh consumer hiểu một tín hiệu chưa có thành xe dừng hoặc ignition OFF.

**Yêu cầu chính xác.**

- Invalid-only startup phải UNAVAILABLE/null-age/INVALID.

**Giới hạn và xử lý lỗi.**

- Không tạo implicit zero hoặc OFF.


<a id="swe-vd-006"></a>
### SWE-VD-006 — Làm mới tuổi khi nhận mẫu hợp lệ mới

**Mục đích nghiệp vụ.** Giữ freshness đúng cả khi giá trị không đổi.

**Yêu cầu chính xác.**

- Valid input cùng hoặc khác value phải cập nhật origin receive time và last-input VALID.
- Chất lượng là FRESH khi age dưới threshold.


<a id="swe-vd-007"></a>
### SWE-VD-007 — Đánh dấu stale ngay tại ranh giới tuổi

**Mục đích nghiệp vụ.** Tránh trả FRESH vì callback timeout xử lý chậm.

**Yêu cầu chính xác.**

- Value do VehicleData sở hữu phải STALE tại age >=500 ms với speed hoặc >=3000 ms với fuel.
- Read không được trả FRESH quá boundary dù timer trễ.


<a id="swe-vd-008"></a>
### SWE-VD-008 — Tính tuổi từ lúc frame vào TCU

**Mục đích nghiệp vụ.** Tránh queue delay hoặc chỉnh UTC làm tín hiệu trông mới.

**Yêu cầu chính xác.**

- Age dùng monotonic ingress last-valid time, floor ms.
- chưa có valid thì null.
- UTC jump hoặc dequeue delay không gia hạn tuổi.


<a id="swe-vd-009"></a>
### SWE-VD-009 — Bỏ frame không xác định được signal

**Mục đích nghiệp vụ.** Tránh input lạ vô tình invalidate tín hiệu khác.

**Yêu cầu chính xác.**

- Unknown/unattributable frame chỉ drop và tăng counter.

**Giới hạn và xử lý lỗi.**

- Không invalidate tùy ý speed/fuel/ignition.


<a id="swe-vd-010"></a>
### SWE-VD-010 — Giữ kết nối và freshness là hai trạng thái riêng

**Mục đích nghiệp vụ.** Tránh im lặng trên CAN bị hiểu là ECU mất kết nối hoặc reconnect làm tươi dữ liệu.

**Yêu cầu chính xác.**

- Endpoint availability độc lập freshness.
- CAN silence không xác nhận ECU disconnect.
- same-generation reconnect không tự refresh.


<a id="swe-vd-011"></a>
### SWE-VD-011 — Giữ nguyên mốc ignition của Power

**Mục đích nghiệp vụ.** Cho mọi consumer nhìn cùng dữ liệu nguồn và tuổi gốc.

**Yêu cầu chính xác.**

- Phải giữ chính xác ignition owner identities/revisions/timestamps/value/status.
- IPC reception không phải valid ignition input mới.


<a id="swe-vd-012"></a>
### SWE-VD-012 — Xác nhận lại cache ignition trước khi dùng quá hạn

**Mục đích nghiệp vụ.** Tránh VehicleData tự đóng vai owner của quality ignition.

**Yêu cầu chính xác.**

- Phải revalidate ignition theo cache ceiling.
- không tạo canonical STALE từ cache cũ.

**Giới hạn và xử lý lỗi.**

- Khi dependency chưa xác nhận, tách current authority khỏi last-known owner quality.


<a id="swe-vd-013"></a>
### SWE-VD-013 — Chọn thế hệ Power mới qua đúng phiên

**Mục đích nghiệp vụ.** Tránh event tự khai generation mới chiếm quyền dữ liệu.

**Yêu cầu chính xác.**

- Power/input generation mới chỉ được chọn qua native-session resync.
- Retire old context.
- không phục hồi historical thành current.


<a id="swe-vd-014"></a>
### SWE-VD-014 — Phân biệt signal lạ với signal chưa có mẫu

**Mục đích nghiệp vụ.** Giúp caller nhận đúng dữ liệu và mức xác nhận.

**Yêu cầu chính xác.**

- ReadSignal phải tách unknown với known unavailable.
- Trả last-good value/unit, hai status/age và as_of/authority rõ khi projection chưa xác nhận.


<a id="swe-vd-015"></a>
### SWE-VD-015 — Đọc các signal tại một điểm quan sát

**Mục đích nghiệp vụ.** Tránh snapshot ghép trạng thái không nhất quán.

**Yêu cầu chính xác.**

- Snapshot phải capture cùng state/revision/evaluated_at.
- mỗi signal có age riêng.
- Source instances/times không được ngụ ý đo vật lý đồng thời.


<a id="swe-vd-016"></a>
### SWE-VD-016 — Nối snapshot với stream mà không có khoảng hở

**Mục đích nghiệp vụ.** Tránh bỏ update cuối ngay lúc consumer kết nối.

**Yêu cầu chính xác.**

- Observe initial/reconnect phải fence snapshot với successor stream.
- Consumer không được bỏ sót update ở ranh giới sync vô hạn.


<a id="swe-vd-017"></a>
### SWE-VD-017 — Chỉ nhận revision tiến trong generation hiện hành

**Mục đích nghiệp vụ.** Tránh event lùi hoặc thế hệ cũ ghi đè dữ liệu.

**Yêu cầu chính xác.**

- Chỉ apply revision tăng trong active generation.
- Drop duplicate/retired events.
- unexpected generation phải resync.


<a id="swe-vd-018"></a>
### SWE-VD-018 — Thông báo thay đổi có ý nghĩa bằng latest state

**Mục đích nghiệp vụ.** Giữ tốc độ event hữu hạn mà vẫn phản ánh dữ liệu mới nhất.

**Yêu cầu chính xác.**

- Meaningful change phải quan sát được theo latest-state semantics.
- Age tick/equal sample không bắt buộc event, nhưng valid sample vẫn refresh origin.


<a id="swe-vd-019"></a>
### SWE-VD-019 — Cô lập consumer đọc chậm

**Mục đích nghiệp vụ.** Giữ ingest và consumer khác tiếp tục làm việc.

**Yêu cầu chính xác.**

- Consumer chậm không block ingest/peers.
- không âm thầm hứa đầy đủ history.

**Giới hạn và xử lý lỗi.**

- Hết allowance hoặc progress budget phải gap/close và yêu cầu resync.


<a id="swe-vd-020"></a>
### SWE-VD-020 — Giữ latency đọc và cập nhật ở tải chuẩn

**Mục đích nghiệp vụ.** Cho consumer sử dụng tín hiệu trong budget đã chọn.

**Yêu cầu chính xác.**

- Tải chuẩn phải đạt ingress→state <=100 ms, read <=100 ms và meaningful change→normal consumer <=200 ms.


<a id="swe-vd-021"></a>
### SWE-VD-021 — Công bố stale trong budget đã định

**Mục đích nghiệp vụ.** Giúp consumer biết tín hiệu đã quá tuổi mà vẫn tôn trọng owner ignition.

**Yêu cầu chính xác.**

- Stale notification phải <=100 ms sau boundary.
- Ignition cần current owner assessment và dependency timing evidence.
- không tự đánh stale từ cache.


<a id="swe-vd-022"></a>
### SWE-VD-022 — Cho API ready khi đã đủ tài nguyên cục bộ

**Mục đích nghiệp vụ.** Giữ service đọc được ngay cả khi nguồn input chưa tới.

**Yêu cầu chính xác.**

- Khi config hợp lệ/resources sẵn sàng, API ready <=10 s không đợi source.
- Resync <=1 s khi channel/dependency ổn định.


<a id="swe-vd-023"></a>
### SWE-VD-023 — Giới hạn observer và backlog

**Mục đích nghiệp vụ.** Ngăn consumer chậm giữ bộ nhớ vô hạn.

**Yêu cầu chính xác.**

- Tối đa8 observer và64 KiB/observer.
- observer thứ9 trả RESOURCE_LIMIT.
- Sau1 s no-send-progress không tăng backlog.


<a id="swe-vd-024"></a>
### SWE-VD-024 — Giới hạn input và metadata phụ trợ

**Mục đích nghiệp vụ.** Giữ flood input không tạo bảng hoặc allocation vô hạn.

**Yêu cầu chính xác.**

- Raw/request/log/payload quotas phải hữu hạn theo mục6.
- Flood drop trước allocation vô hạn.
- counters không tạo map theo arbitrary CAN ID/caller.


<a id="swe-vd-025"></a>
### SWE-VD-025 — Báo riêng lỗi dữ liệu, dependency và process

**Mục đích nghiệp vụ.** Giúp operator biết nguyên nhân degraded mà không lộ thông tin.

**Yêu cầu chính xác.**

- Status/counters hữu hạn phải tách source quality, projection confidence, queue drops và process readiness/health.
- Logs phải rate-limit và không lộ secret.


<a id="swe-vd-026"></a>
### SWE-VD-026 — Giữ mapping và ngưỡng theo profile cố định

**Mục đích nghiệp vụ.** Tránh đổi nóng làm thay nghĩa các mẫu đang giữ.

**Yêu cầu chính xác.**

- Phải validate/pin full owner config.
- FIXED-V1 không HOT đổi threshold/mapping.
- Actual keys chỉ adopt qua CP-006 và owner contract.


<a id="swe-vd-027"></a>
### SWE-VD-027 — Chỉ báo config actual sau activation đúng phiên

**Mục đích nghiệp vụ.** Tránh Config outage hoặc report cũ làm sai cấu hình đang dùng.

**Yêu cầu chính xác.**

- Activation phải tuần tự, kiểm tra owner/session/target fence và report actual full snapshot sau switch.
- Config outage không đổi confirmed runtime hoặc tạo APPLIED giả.


<a id="swe-vd-028"></a>
### SWE-VD-028 — Tách API đọc và điều khiển test

**Mục đích nghiệp vụ.** Giữ continuity và nguồn signal rõ ràng trong mô phỏng.

**Yêu cầu chính xác.**

- Read/observe và fixture là typed interfaces riêng; mọi internal caller được gọi. Continuity kiểm native producer session/current generation, không có role ACL.
- Unsupported schema/clock không được diễn giải như valid signal.


<a id="swe-vd-029"></a>
### SWE-VD-029 — Ngừng nhận công việc mới sau observed stop

**Mục đích nghiệp vụ.** Giữ cleanup nằm trong deadline Lifecycle đã cấp.

**Yêu cầu chính xác.**

- Sau observed stop phải ngừng input admission, từ chối business calls/observations mới bằng STOPPING.
- Drain/cancel phải hữu hạn, không kéo dài stop.


<a id="swe-vd-030"></a>
### SWE-VD-030 — Khôi phục đúng trạng thái sau mất đột ngột

**Mục đích nghiệp vụ.** Tránh hứa flush hoặc event cuối khi process đã bị kết thúc.

**Yêu cầu chính xác.**

- Abrupt loss không bảo đảm flush/final event.
- Restart reset current state.
- cleanup không đòi Power/Lifecycle/consumer còn sống.


<a id="swe-vd-031"></a>
### SWE-VD-031 — Kiểm chứng decoder bằng dữ liệu gốc

**Mục đích nghiệp vụ.** Giữ API đọc tách test injection và số giải mã đúng tolerance.

**Yêu cầu chính xác.**

- Read/injection phải tách quyền.
- Decoded numeric tolerance1e-6 đơn vị phải kiểm chứng bằng original vectors.
- không claim actual DBC/physical-age compliance.


<a id="swe-vd-032"></a>
### SWE-VD-032 — Đánh giá tài nguyên cùng toàn platform

**Mục đích nghiệp vụ.** Tránh mỗi service tự dùng toàn budget chung của TCU.

**Yêu cầu chính xác.**

- Phải đo resource/process/IPC cùng platform.

**Giới hạn và xử lý lỗi.**

- Không cấp toàn SYS-OPS-009 envelope cho VehicleData hoặc coi fixture budget là Pass.


<details>
<summary>Truy vết nguồn yêu cầu và hồ sơ kiểm chứng hiện có</summary>

| Mã yêu cầu | Parent | Planned case |
|---|---|---|
| [SWE-VD-001](#swe-vd-001) | SYS-VD-001/025 | VVD-01/16/24 |
| [SWE-VD-002](#swe-vd-002) | SYS-VD-001/025 | VVD-02/03/04 |
| [SWE-VD-003](#swe-vd-003) | SYS-VD-004/016 | VVD-01/18 |
| [SWE-VD-004](#swe-vd-004) | SYS-VD-002/006 | VVD-05/06 |
| [SWE-VD-005](#swe-vd-005) | SYS-VD-003/008 | VVD-06 |
| [SWE-VD-006](#swe-vd-006) | SYS-VD-005/012 | VVD-07 |
| [SWE-VD-007](#swe-vd-007) | SYS-VD-007/022 | VVD-08/09 |
| [SWE-VD-008](#swe-vd-008) | SYS-VD-009/022, SYS-OPS-004/005 | VVD-09 |
| [SWE-VD-009](#swe-vd-009) | SYS-VD-018 | VVD-04/10 |
| [SWE-VD-010](#swe-vd-010) | SYS-VD-017 | VVD-11 |
| [SWE-VD-011](#swe-vd-011) | SYS-VD-002/009/017 | VVD-16/17 |
| [SWE-VD-012](#swe-vd-012) | SYS-VD-007/012/019 | VVD-16/17 |
| [SWE-VD-013](#swe-vd-013) | SYS-VD-010/016 | VVD-18/19 |
| [SWE-VD-014](#swe-vd-014) | SYS-VD-019 | VVD-01/06/17 |
| [SWE-VD-015](#swe-vd-015) | SYS-VD-020 | VVD-12 |
| [SWE-VD-016](#swe-vd-016) | SYS-VD-010/013 | VVD-13 |
| [SWE-VD-017](#swe-vd-017) | SYS-VD-010/016 | VVD-14/19 |
| [SWE-VD-018](#swe-vd-018) | SYS-VD-011/012 | VVD-07/14 |
| [SWE-VD-019](#swe-vd-019) | SYS-VD-014/015/024 | VVD-15/20 |
| [SWE-VD-020](#swe-vd-020) | SYS-VD-021 | VVD-21 |
| [SWE-VD-021](#swe-vd-021) | SYS-VD-022 | VVD-08/16/21 |
| [SWE-VD-022](#swe-vd-022) | SYS-VD-023, SYS-OPS-001 | VVD-01/18/21 |
| [SWE-VD-023](#swe-vd-023) | SYS-VD-023/024, SYS-OPS-010 | VVD-15/20 |
| [SWE-VD-024](#swe-vd-024) | SYS-VD-014/024, SYS-OPS-003/010/011 | VVD-10/20/22 |
| [SWE-VD-025](#swe-vd-025) | SYS-VD-017, SYS-OPS-001/003/006 | VVD-11/22/23 |
| [SWE-VD-026](#swe-vd-026) | SYS-CFG-002/004/005/007 | VVD-24/25 |
| [SWE-VD-027](#swe-vd-027) | SYS-CFG-001/004/005 | VVD-25 |
| [SWE-VD-028](#swe-vd-028) | SYS-VD-025, SYS-OPS-006/011 | VVD-19/23 |
| [SWE-VD-029](#swe-vd-029) | SYS-OPS-001/013, SYS-LC-007 | VVD-26 |
| [SWE-VD-030](#swe-vd-030) | SYS-VD-016, SYS-OPS-013, SYS-LC-008 | VVD-18/26 |
| [SWE-VD-031](#swe-vd-031) | SYS-VD-025, SYS-OPS-013 | VVD-02/03/24 |
| [SWE-VD-032](#swe-vd-032) | SYS-OPS-009/010/013 | VVD-20/21/22 |

</details>


## 6. VD-SIM-1 timing, tài nguyên và configuration

Tất cả số mới dưới đây là engineering defaults Proposed. SYS.2 targets được kế thừa chưa có số đo; không là bảo đảm real CAN lossless.

| Hạng mục | Profile / overflow |
|---|---|
| Tải chuẩn | 3 signal theo catalog; speed10Hz, fuel1Hz; Power ignition change+1Hz;8 consumer đọc1Hz và Observe; một pause consumer là fault case |
| Ingress | Classic8-byte frames; decoder admission token bucket1000frames/s, burst256; queue <=256frames và<=16KiB payload, chạm trước thì drop newest/counter |
| Kernel/transport | Proposed CAN receive-buffer request64KiB; kiểm chứng effective bound/drop accounting tại VD-DP-004; raw kernel loss chỉ báo known/unknown, không bịa exact delivery |
| Reads | <=16 in-flight requests; request<=1KiB, encoded response/event<=8KiB; reject RESOURCE_LIMIT trước giữ payload vượt quota |
| Observers | <=8, <=64KiB retained unsent bytes mỗi consumer gồm binding buffers; coalesce latest;1s no-send-progress hoặc allowance hết =>gap/close |
| Payload/log state | Application-managed transient payload tổng<=1MiB; log queue<=16KiB, entry<=512B,5entry/s burst10; counters uint64 saturating có saturation flag |
| Timing | State/read100ms, meaningful event200ms, stale event100ms, ready10s, stable-channel resync1s; normal load như trên |
| Power revalidation | Cache ceiling500ms hoặc earlier fresh boundary; một refresh in-flight, timeout50ms, retry tối đa2/s ngoài boundary refresh; failure báo UNCONFIRMED |
| Stop | Ngừng admission khi observed stop; release queues/sockets và cancel pending local work <=500ms sau observation; không thêm grace vào Lifecycle deadline |
| Resource evidence | RSS/CPU/kernel/Driver queues và total platform allocation thuộc VD-DP-004/IPC-003/006;1MiB payload không đại diện total RSS |

Ready nghĩa config/schema và local required API resources hợp lệ; thiếu sample hoặc Power chỉ làm signal unavailable/unconfirmed, không giữ toàn API im lặng.
Normal latency targets cho ignition đòi Power current-read/timer/transport budget đã review; dependency quá deadline phải trả unavailable reason trong read budget, không fake quality.
Config policy `FIXED-V1`: catalog/domain/cadence/threshold/mapping pin theo versioned trusted profile; chưa khai báo key runtime VehicleData trong CFG-SIM-1 fixture catalog.
Nếu sau này nhận ConfigMgr keys: full-owner snapshot, schema/default source/apply policy phải được adopt tại CP-006; mapping/threshold đổi RESTART_REQUIRED cho profile này.
Không triển khai HOT threshold ngầm. Đề xuất HOT tương lai phải review ngay cách re-evaluate last-valid state, boundary/event và pin semantics trước enable.
ConfigMgr unavailable không reset last confirmed actual; existing runtime tiếp tục snapshot đã pin. Startup config invalid báo NOT_READY/reason, không âm thầm dùng mapping khác.

## 7. Planned acceptance catalogue — current executed scope ở verification

Giữ exact revision/build/profile, Ubuntu/kernel, clock seed, input vectors và actual traces khi chạy; Markdown/vector arithmetic không là product test.

| Case | Setup / hành động | Expected evidence |
|---|---|---|
| VVD-01 | Startup không CAN/Power; read cả catalog và ID lạ | Speed/fuel null/UNAVAILABLE/NONE; ignition known/current unavailable có reason; UNKNOWN_SIGNAL riêng; ready không đợi nguồn |
| VVD-02 | Speed min/max/interior/endian vectors trong profile | 0/250/60km/h đúng tolerance; sentinel/out-of-range không thành valid zero |
| VVD-03 | Fuel min/max/interior/endian vectors | 0/100/50% đúng BE arithmetic; sentinel/100.01% bị loại |
| VVD-04 | Status nonzero, reserved status/padding, wrong DLC/length, RTR/EFF/ERR/FD, unknown ID | Attribution theo profile; chỉ known attributable thay last-input; các signal khác nguyên vẹn |
| VVD-05 | Valid60 rồi raw25001 và status invalid lặp | Value/origin giữ60; last-input INVALID; invalid không kéo dài FRESH |
| VVD-06 | Invalid-only startup từng known signal, sau đó valid zero | UNAVAILABLE/null age/INVALID tới valid; zero được chấp nhận và phục hồi VALID |
| VVD-07 | Repeated valid unchanged, quan sát age rồi dừng input | Origin refresh dù không cần per-sample event; sau silence chuyển STALE đúng boundary |
| VVD-08 | Controlled clock threshold-1ns/threshold/threshold+1ns; delay stale callback | Read không FRESH tại >=threshold; stale event target đo riêng |
| VVD-09 | Delay decoder queue; UTC±1h; fractional-ms age | Age theo ingress monotonic, floor ms; precision stale không theo rounded display |
| VVD-10 | Unmapped/malformed flood vượt token/queue | Bounded state/counters, explicit drops; không arbitrary invalid hoặc exact delivery claim |
| VVD-11 | Adapter observed disconnect; CAN silence; same-session reconnect | Availability tách quality; reconnect không refresh; không suy ECU disconnected từ silence |
| VVD-12 | Update speed/fuel liên tục khi ReadSnapshot/ReadSignal | Một captured revision/evaluation point; age riêng; không torn multi-signal snapshot |
| VVD-13 | Update giữa subscribe và snapshot, trong cả connect/reconnect | Initial R và successor/latest update được fence; không mất update vô hạn |
| VVD-14 | Coalesced skips, duplicate/lower revision, quiet valid inputs | Latest semantics đúng; metadata refresh không cần tick event; obsolete event không refresh |
| VVD-15 | Pause1consumer30s,7peer tiếp tục; block gap send |64KiB/1s policy kích hoạt gap/close; ingest/peers đạt budget; resync current thay backlog |
| VVD-16 | Power nhận same-value valid1Hz nhưng không event; stop input | Bounded revalidation giữ true origin/authority; owner báo STALE ở threshold, cache không tự fake STALE |
| VVD-17 | Power disconnect/refresh timeout trước/sau cache ceiling | Last-good/owner statuses/as_of còn đọc; current unavailable/UNCONFIRMED với reason, IPC receipt không reset age |
| VVD-18 | Restart VD; restart Power/input producer; abrupt kill | New generation/current reset; only current native-session sync restores; historical cache không thành fresh |
| VVD-19 | Forged/unexpected generation, retired events high revision, mismatched clock/schema | Reject/unconfirmed/resync; không override current authority bằng event tự nhận source mới |
| VVD-20 |8+1observers;16+1reads; fill byte quotas/coalescing queues | Explicit RESOURCE_LIMIT/drop/gap, no unbounded allocation; measured transport/kernel shares ghi riêng |
| VVD-21 | Tải chuẩn với source/Power/channel khỏe; timestamp biên API/state/event | Measure100/100/200/100ms, ready10s và resync1s; lưu failures, không infer Pass từ spec |
| VVD-22 | Saturate counters/log sink; raw flood và payload oversize | Saturating counters/flag, rate limit và byte caps; RSS/CPU tổng phải đo, không chỉ payload estimate |
| VVD-23 | Credential-free read/control, malformed request và token-output scan | No role gate; bounded typed errors; không raw secrets hoặc setter từ read |
| VVD-24 | Inspect isolation, CAN original vectors và attempted threshold HOT | SOME/IP/Power writer độc lập; no DBC claim; FIXED-V1 chặn runtime threshold change |
| VVD-25 | Config session/target race, restart-required whole snapshot, manager outage | Fence/full actual report theo owner contract; no fake APPLIED hoặc silent reset; adoption chưa gate-closed |
| VVD-26 | Stop trong ingest/read/Observe rồi abrupt loss trước cleanup | New admission STOPPING; local release<=500ms target; không guarantee final event/flush hoặc tăng stop deadline |

## 8. Traceability, gates và review status

Requirement table là forward allocation; toàn bộ SYS-VD-001..025 có ít nhất một SWE-VD parent link; CFG/OPS bổ sung ownership/quality constraints.
Các case VVD-01..26 là kế hoạch, chưa chạy; không dùng self-check để ghi user acceptance hoặc independent review.

| Gate | Owner / phải hoàn tất trước affected code |
|---|---|
| VD-DP-001 | User + BA/Architect: review VD-SIM-1 mapping/profile/default budgets; xác nhận các lựa chọn mới, không mở lại quality agreement đã chốt |
| VD-DP-002 | Architect/Developer: SocketDesignService binding/IDL/native sessions, byte ownership, snapshot+Observe fence, gap/deadline/session/boot encoding; IPC-001..005 còn mở |
| VD-DP-003 | Power/VehicleData owners: bind exact current-read/revision/input-generation semantics, equal-input origin refresh, cache ceiling và owner stale timing; review PP-003/004, LC-POWER-1 không là runtime proof |
| VD-DP-004 | Developer/integrator/verification: Ubuntu/BBB inventory, CAN endpoint/filter/drop limits, effective kernel/Driver quotas, latency và total RSS/CPU allocation; chạy VVD/evidence trước acceptance |
| VD-DP-005 | Config/VehicleData owners: CP-006 adoption của real schema/full snapshot/RESTART_REQUIRED/fencing; fixture catalog không tự cấp key cho VehicleData |
| VD-DP-006 | Lifecycle/VehicleData owners: participant stop binding/order/identity, local500ms timing và supervisor independence theo LP-002/003/004/006; không hứa flush khi abrupt loss |

Trạng thái bàn giao: **Proposed draft đã có scoped peer-agent document review**; chưa user baseline, affected code hoặc product verification. Review scope, original findings và disposition theo hồ sơ liên kết ở đầu tài liệu.
