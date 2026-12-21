# MCU API / data-record ICD — MCU-SIM-1, version 1.0

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

## Vai trò của tài liệu

Tài liệu chốt hợp đồng API giữa caller và MCU: field cần gửi, quyền sở hữu handle/token, cách đọc và ACK dữ liệu, lỗi và thời hạn tài nguyên.

MCU cấp resource và giữ nguồn response; ADA/RemoteDiag dùng đúng context được cấp. Header layout và field tables là định dạng kỹ thuật, dùng sau khi hiểu flow trong SRS.

**Thuật ngữ cần biết.**

- **Begin/ReadChunk/ACK:** bắt đầu transfer / đọc một record / xác nhận đã giữ dữ liệu để MCU có thể giải phóng.
- **Boot/epoch/handle:** các mã phân biệt lần chạy, phiên tài nguyên và transfer; mã từ lần chạy cũ không dùng lại.
- **PDU/chunk:** bản tin diagnostic hoàn chỉnh / phần API của bản tin đó.
- **Terminal/tombstone:** transfer đã kết thúc / record nhỏ giữ kết quả thao tác sau khi payload được giải phóng.

*Biên tập cách trình bày ngày 2026-12-06. Đọc [quy ước trình bày spec](reading-guide.md); các ID, giới hạn và trạng thái Proposed/deferred vẫn giữ phạm vi đã ghi.*

Ngày:2026-11-22. Trạng thái: engineering contract được chọn trong phạm vi user ủy quyền, để review; chưa implementation hoặc bằng chứng ISO compliance. Đọc [MCU requirements](mcu-requirements.md), [network profile](mcu-network-profile.md), [transport profile](mcu-transport-profile.md). MUST/SHALL xác định nghĩa vụ API của dự án. Các JSON examples mô tả logical fields/test vectors của dự án, không quy định runtime encoding. Native typed binderSocket binding và record layout bên dưới là thiết kế của dự án, không phải ISO wire format.

## 1. Roles, binding and clocks

- ADA có role đã xác thực NETWORK_MANAGER: GetCapabilities/GetNetworkState/AcquireNetwork/RenewNetwork/ReleaseNetwork/SendMaintenance.
- RemoteDiag có role DIAG_BRIDGE: BeginTransfer/ReadChunk/AckRecords/GetTransfer/CancelTransfer/CloseTransfer. Dùng PN token do ADA cấp; không renew/release quyền giữ mạng của ADA.
- TEST_ADMIN được cấu hình fault fixtures hoặc reset trạng thái cô lập khi inactive. Không có endpoint công khai thiếu xác thực; role string caller tự khai hoặc shell command tùy ý không được tin dùng.
- API là đồng bộ. MCU có thể xử lý I/O/control đồng thời bên trong; điều này không mở profile nghiệp vụ nhiều caller. ReadChunk đang chờ không được chặn CancelTransfer hoặc PN management vượt budget.
- MCU-SIM-1 chạy cùng BBB Linux host/clock domain với ADA và RemoteDiag. Deadline/timestamp là CLOCK_MONOTONIC nanoseconds; UTC không tham gia. MCU boot UUID đổi khi service restart, độc lập kernel boot.
- Semantic API và binary record là contract bắt buộc. Binding hiện hành dùng native typed binderSocket theo [ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md) và [current design](../swe3/diagnostic-design.md): IMCUMgr business methods, MCUProxy/MCUStub và per-method operation IDs. Không dùng generic JSON RPC hoặc alternate Unix transport. Không có CAN PCI trong UDS payload/API chunks.
- Control context gồm `api_major:1`, `rpc_id` duy nhất mỗi call, `caller_instance_id`, `expected_mcu_boot_id` cho mọi call trừ GetCapabilities đầu tiên và `call_deadline_mono_ns`. Native operation ID chọn method; arguments là DTO riêng của method. Caller identity được xác minh từ authenticated native calling context, không lấy quyền từ field do caller tự khai.
- Reply giữ cùng rpc_id, `mcu_boot_id`, numeric `code`, symbolic `error` và typed optional `result`. Runtime payload dùng bounded binary DTO codec: integer big-endian theo Types.h, UUID canonical text, bytes trực tiếp, length/count có giới hạn. Decimal strings/uppercase hex trong JSON examples chỉ giúp lưu vector và đọc bằng mắt. Không secret trong error detail. Control message tối đa64KiB encoded; binding schema/major/operation lạ, enum sai, thiếu/trailing bytes hoặc field vượt bounds đều bị reject trước mutation. Thêm field cần schema compatibility decision, không tự bỏ unknown bytes.
- Kiểm tra `call_deadline_mono_ns` trước admission và trong lúc chờ; request tới muộn đã hết hạn không tạo action mới. Method budget tính từ MCU entry nhưng không vượt absolute deadline được cấp. Caller phải dự trữ20 ms reply transport overhead ngoài method wait ở healthy reference load. Thiếu phần này phải reject hoặc rút ngắn wait, không vượt hạn ngầm. Không cam kết real-time guarantees.

GetCapabilities/GetNetworkState/RenewNetwork/ReleaseNetwork/GetTransfer/AckRecords có method ceiling100 ms dưới normal reference load, hoặc caller deadline nếu sớm hơn. Chúng không chờ full transfer/network shutdown. Acquire/Begin/Read dùng bounded waits riêng ở dưới. Role dữ liệu thông thường không gọi configuration/fault-test methods.

Identifiers gồm rpc_id, caller_instance_id, acquire/renew/operation_id và network/group names dài1..64 ASCII bytes, không control characters. Boot UUID dùng canonical36-character text. Opaque lease token ≤128 ASCII bytes; error detail ≤256 UTF-8 bytes; mỗi idempotency metadata entry ≤4096 bytes, không giữ cả diagnostic payload. Fingerprint có kích thước cố định tính trên normalized typed arguments, không trên JSON text/key order tùy ý; route branches unique và canonically sorted bybus. Cache acquisition/renewal và Begin giới hạn riêng1024 mỗi loại; không có third replay cache vô hạn. Identifier quá cỡ phải fail trước side effect.

## 2. Selected limits

| Parameter | Value / meaning |
|---|---|
| Main active transfer |1 globally, possibly spanning2 configured CAN branches, max8 configured responders total |
| Main TX/RX lifetime |1..30000ms from Begin admission; not reset on chunks, read, ACK or renew |
| Begin TX budget |1..5000ms, no more than remaining transfer/call budget |
| Read wait |0..1000ms each; effective=min(requested wait, call remainder, transfer remainder) |
| UDS PDU |1..4095bytes; functional TX≤7bytes in selected Classic CAN profile |
| API chunk payload |1..256bytes, fixed256 except last |
| Buffered data |≤65536 UDS payload bytes and≤32 complete PDU objects per transfer; no unbounded kernel/userspace staging |
| Descriptor/event bound |≤512 DATA descriptors (32*ceil4095/256),≤32 nonterminal error events; one separately reserved terminal record |
| Terminal result retention |5000ms from terminal state, not extended by reads; no transfer RX/network pin during retention |
| Close/Cancel control |≤100ms MCU method budget, return before caller deadline; guard/drain continues bounded internally |
| Channel quarantine |200ms quiet since last received diagnostic frame after close; maximum2000ms total, then affected channel FAULT/reset required |
| Operation tombstones |300000ms after operation terminal and resources released; max1024 Begin IDs, reject new Begin on safe-cache capacity exhaustion |
| Disconnect |Detected RemoteDiag instance loss grace5000ms, then cancel; hard transfer deadline remains independent bound |

Các số trên là selected profile parameters, không phải ISO minimum/maximum timing rules. Kernel socket buffers có bound riêng trong transport profile; data-byte quota không chứng minh total RSS.

Resource states chỉ dành MCU management: ADMITTED/TRANSMITTING/RECEIVING, TERMINAL_RETAINED, CLOSED. Admission công bố operationID→handle trước blocking TX để GetTransfer/CancelTransfer(operation_id) đối chiếu khi Begin reply mất. Close/Cancel cũng nhận same-owner operation_id khi chưa biết handle. Unknown query không chứng minh wire request chưa gửi. Resource state không thêm tester progress model.

## 3. Network methods

Semantics, generations, retry, refholds và fixtures chi tiết nằm trong [MNET-1](mcu-network-profile.md).

| Operation | Inputs | Success / failure contract |
|---|---|---|
| GetCapabilities |Expected major; no boot required for initial connect |Returns fresh boot UUID, profile/config revision, supported buses/targets/networks, numeric limits, error dictionary and transport feature support; never reports unsupported kernel feature usable |
| GetNetworkState |network_id; optional same-owner acquire_id |Current OFF/STARTING/READY/STOPPING/FAULT, epochs/reason; authorized acquisition outcome only, not another owner's token |
| AcquireNetwork |network_id, acquire_id, attempt_no, expected_profile_revision, requested lease120000ms, call deadline |Wait until READY+committed token or bounded typed failure; max2000ms. Same logical acquisition cannot create duplicate lease. Reply includes lease_token, epoch/generations and remaining lease |
| RenewNetwork |lease_token, renew_id and generations |New120s expiry only once per new renew_id, duplicate returns original result; expired/revoked token never resurrected |
| ReleaseNetwork |lease_token OR same-owner acquire_id, generations |Idempotent admission revocation/cancel pending acquisition; returns bounded remaining transfer-hold indication, not promise immediate interface powerdown |

Acquisition token chỉ cho DIAG_BRIDGE delegation theo owner→bridge policy đã cấu hình; không cấp quyền renew/release ADA lease. Release và transfer admission được phân xử nguyên tử: admission trước thì có finite hold, release trước thì từ chối transfer mới. Acquisition chưa rõ kết quả phải query/reconcile/release bằng acquire_id, không thay mù bằng ID mới. Stale MCU boot trả STALE_GENERATION và không tạo resource ở generation mới.

## 4. Diagnostic transfer methods

### BeginTransfer

Dữ liệu đầu vào tham chiếu:

```json
{
  "operation_id": "101",
  "expected_profile_revision": 1,
  "addressing": "PHYSICAL",
  "branches": [{
    "bus_id": 1,
    "network_id": "PN_CAN_1",
    "lease_token": "<ADA granted token>",
    "target_id": 1
  }],
  "uds_hex": "22F190",
  "tx_budget_ms": 5000,
  "lifetime_ms": 15000
}
```

`PHYSICAL` dùng đúng một branch/target. `FUNCTIONAL` dùng một hoặc hai branch entries có configured `group_id` thay target_id, một request SF trên mỗi bus branch. Các functional branches phải cùng request PDU. Profile registry cấp CAN mapping/responder set; caller không inject arbitrary CAN IDs trái selected revision. Capability validation là bảo vệ transport của MCU, không phải ADA service/session policy.

Trước wire effect, phải kiểm identity, expected generations/profile, request length/addressing, PN tokens/READY, capacity và main slot; reserve toàn responder receivers/pins. Arm mọi receive channel trước functional send. Reservation lỗi thì không phát CAN request. Khi dispatch đã bắt đầu, wire sends không nguyên tử giữa các bus: branch sau lỗi phải PARTIAL_DISPATCH với individual branch outcomes, không được báo đã rollback.

Trả stable `transfer_handle` gồm bootUUID và opaque64bit transfer_id, admitted profile revision, TX outcome/time từng branch và absolute lifetime còn lại. TX thành công chỉ xác nhận transport đã gửi, không xác nhận ECU đã xử lý. MCU không parse SID/NRC hoặc đợi positive ECU result trước trả Begin. TX failure vẫn có thể trả admitted handle để caller inspect/drain/close context; pre-admission failure không có handle.

Fresh Begin có absolute call deadline trong (now, now+5000 ms] tại MCU entry. Envelope đã hết hạn phải reject trước admission. RPC ID/deadline không thuộc operation content identity, nên bounded reply-reconciliation call có thể khác các field này mà không retransmit. Không tái dùng unique operation IDs sau cache eviction. Replay protection chỉ bảo đảm trong retained-idempotency window, không phải persistent across-boot exactly-once.

Idempotency key=(authenticated RemoteDiag instance, operation_id); fingerprint bao gồm plan/addressing/branches/PDU/selected budgets. Cùng key/nội dung trả SAME handle/current outcome với `replayed=true`, không phát CAN mới. Nội dung khác trả ID_CONFLICT. Operation expired/cancelled giữ tombstone và không thực thi lại khi retry. Caller không reuse ID trong instance kể cả sau tombstone retention; RPC deadline tuyệt đối chặn delayed call đã hết hạn. Mất API reply dùng GetTransfer(operation_id) hoặc identical Begin trong retained window; không tạo operationID mới để retry UDS.

### ReadChunk

Đầu vào: handle, `cursor` unsigned64 bắt đầu0 và `max_wait_ms`0..1000. Trong active TX/RX, wait bị chặn ở transfer expiry. Trong TERMINAL_RETAINED vẫn đọc được retained records tới retention expiry dù TX/RX lifetime đã hết; không mở RX lại. Cursor ngay sau terminal trả END_OF_STREAM ngay; released prefix vẫn CURSOR_EXPIRED. Không tăng cursor ngầm. Mỗi call trả đúng một immutable record hoặc NO_DATA khi nonterminal wait hết hạn. Server giữ producer next_sequence riêng consumer next_unread_cursor. Không bỏ qua unread record: cursor>next_unread_cursor trả CURSOR_AHEAD dù record sau đã buffered. Đọc tại next_unread_cursor chờ hữu hạn, chỉ advance consumer high-water khi trả record. Reply mất có thể đọc lại old retained cursor; older retained cursor trả cùng record. Prefix đã ACK/release trả CURSOR_EXPIRED. Sai boot/caller/generation phải reject.

Chỉ tạo DATA sau khi kernel giao complete ISO-TP PDU. MCU chia PDU thành contiguous chunks ≤256 byte, không hứa trích partial FF/CF khi kernel reassembly lỗi. Mỗi response/PDU có response_id mới dù responder/SID lặp; NRC78 và final là các PDU opaque riêng. Chunks một PDU liền nhau trước PDU khác. `response_end` kết thúc một PDU, không kết thúc functional transaction. Retry cùng live cursor trả header/data giống nhau, kể cả original receive time.

### AckRecords

Đầu vào: handle và `through_sequence` tính cả record đó. Caller chỉ ACK sau khi giữ data vào context của mình. ACK chỉ tiến qua contiguous prefix đã được ReadChunk trả ít nhất một lần; không ACK unread/future sequence dù đã buffered. ACK duplicate/lùi không gây tác động thêm. Chỉ giải phóng DATA storage/PDU credit khi mọi chunk của complete PDU đã ACK. Partial ACK không được báo đã giải phóng một phần trong khi backing buffer vẫn allocated. Không ghi đè unacked bytes; retry ACK không truyền CAN lại.

Đọc lại record đã ACK phải CURSOR_EXPIRED, không trả chunk kế tiếp thay thế. MCU không bảo đảm khôi phục buffer mà caller tự làm mất; caller có thể kết thúc và báo interruption, không âm thầm tái dựng từ cursor đã release.

### GetTransfer

GetTransfer nhận owner operationID hoặc handle, trả runtime resource state, branch send outcomes, counters/next sequence, retained-result availability, terminal reason và remaining budgets. Đây là MCU management API, không bắt tester có lifecycle/progress interface. Metadata/tombstone không chứa arbitrary caller bytes. GetTransfer không resume hoặc truyền công việc.

### CloseTransfer / CancelTransfer

Đầu vào Close/Cancel: handle hoặc same-owner operation_id, reason và call deadline. Cả hai là idempotent control response đồng bộ, có bound. Close nghĩa caller đã đọc/thu xong: dừng TX/RX, invalidate receive generation, bỏ stream chưa đọc theo yêu cầu caller và invalidate data handle. Cancel nghĩa bỏ execution còn lại: dừng TX/RX, thêm CANCELLED terminal, giữ prior records/data handle trong cùng5 s terminal-drain window trừ khi caller Close tiếp. Cả hai bắt đầu bounded drain/quarantine. First terminal cause/timestamp bất biến: Cancel trên transfer đã terminal trả existing disposition, không thêm terminal, đổi cause hoặc reset retention/guard. Close/Cancel lặp không kéo dài retention và không undo ECU effects. API ACK không hứa quarantine đã xong; main admission vẫn BUSY/CHANNEL_QUARANTINED tới khi slot closed và guard cleared. Retry sau Close dùng retained tombstone cho same-owner idempotent success. Data read trên closed handle trả HANDLE_CLOSED.

Tới transfer expiry hoặc fatal backend error, dừng nhận transport data mới và append một terminal sau retained prior records. Giữ terminal-retention5000 ms để caller drain complete PDU chunks/errors rồi Close. Retention không renew lifetime hoặc giữ PN. Hết retention thì auto-close, bỏ data còn lại và ghi counters/tombstone về mất dữ liệu. One-main-slot còn bị chiếm tới Close/autoclose; không có collection thứ hai chạy ngầm.

### SendMaintenance

SendMaintenance chỉ cho trusted ADA, configured PN tokens, exact functional payload `3E80`, fixed configured group, TX deadline ≤100 ms và admission rate ≤1send/group/500 ms. Normal schedule của ADA là riêng. Không tạo main transfer, P2 wait riêng, durable queue, session hoặc autonomous periodic timer. Raw CAN TX phải serialize mà không phá ISO-TP control timing; capacity conflict trả BUSY, không block/cancel main transfer để ép maintenance.

Lane hẹp này hỗ trợ bypass theo ISO14229-1:2013 §7.5.6, không mở generic concurrent diagnostic callers. Giả định ECU profile hỗ trợ valid functional suppressed TesterPresent; không hứa arbitrary physical3E00 bypass. Unexpected PDU trong main receive context vẫn là raw record để ADA validation. Không có invented on-wire transactionID để chứng minh semantic origin. MCU allowlist bảo vệ endpoint, không quản lý UDS session.

## 5. Record stream and64 byte binary header

Đây là MCU API record layout của dự án, không phải layout CAN/ISO-TP frame. Multi-byte integers là unsigned network-byte-order. Length đúng 64+data_len. Native ReadChunkResult.record mang cùng binary bytes trực tiếp; `record_hex` chỉ là dạng biểu diễn trong fixture/test reports. C++ natural struct alignment không phải serializer hợp lệ; phải encode offset rõ.

| Offset | Bytes | Field | Rule |
|---:|---:|---|---|
|0|2|api_major|1|
|2|1|record_type|1 DATA,2 TRANSPORT_ERROR,3 TERMINAL|
|3|1|flags|bit0 END_PDU forDATA only; other bits0 inmajor1|
|4|16|mcu_boot_id|Raw UUID bytes; same as admitted handle|
|20|8|transfer_id|Opaque perboot identifier|
|28|8|sequence|Append-only stream sequence from0, including events|
|36|4|response_id|Pertransfer PDU number from1;0 for events|
|40|2|bus_id|Configured bus,0 for transfer-global event|
|42|2|responder_id|Configured ECU identity,0 when event has no identifiable source|
|44|4|offset|DATA offset0,256,...;0 for events|
|48|4|total_length|Complete UDS PDU length1..4095 forDATA;0 for events|
|52|2|data_len|DATA1..256;0 for events|
|54|2|result_code|0 forDATA; canonical error/terminal code for events|
|56|8|rx_monotonic_ns|Complete-PDU receive time, same for all its chunks; event occurrence time for events|

Với DATA: offset+data_len≤total; END_PDU chỉ khi bằng nhau, không có zero-sized final packet khác. PDU đủ4095 byte tạo16records: offsets0..3584 mỗi record256 bytes, cuối offset3840 length255 có END_PDU. Complete4096 byte PDU không được transport profile hỗ trợ; không truncate thành4095.

RemoteDiag kiểm header/schema/handle/source/offset/length rồi ghép API chunks; không tạo/kiểm CAN PCI. Nếu budget Remote hết sau khi đã copy một phần chunks, trả partial API data kèm timeout cho ADA theo error contract. Partial bytes không là complete UDS response hợp lệ. Kernel reassembly failure trước complete-PDU delivery thường tạo TRANSPORT_ERROR và không có partial PDU bytes để trích. Một subset của các complete functional responses là case partial collection riêng.

NO_DATA là method outcome không có sequence/data; không terminal hoặc bằng chứng ECU silence. TERMINAL resultOK chỉ nói resource/caller đã kết thúc, không nói ECU diagnostic positive. MCU không auto-complete theo SID/NRC; ADA chọn first-positive/collection policy và Remote đóng context tương ứng.

## 6. Stream capacity and generation

Trước publish firstchunk, phải reserve nguyên tử toàn PDU storage và DATA descriptors của nó. Nếu vượt64 KiB/32PDUs/512DATA thì dừng RX mới, không publish truncated PDU. Còn nonterminal event slot thì phát TRANSPORT_ERROR/RX_BUFFER_FULL rồi reserved TERMINAL; hết slot thì dùng RX_BUFFER_FULL trực tiếp làm terminal reason. Không allocation quá 32events+one terminal. Giữ earlier records. Tại32event records, dùng reserved terminal thay vì tạo error flood. Kernel buffers/incomplete reassemblies có hard limits riêng ở MTR-1.

Queue giữ complete PDUs, không phải response history vô hạn. ACK giải phóng PDU đã tiêu thụ đầy đủ; unacked data giữ tới explicit Close hoặc terminal expiry5 s. Nếu client không đọc/ACK, không bảo đảm giữ mọi pending response lặp lại; overflow phải báo failure rõ ràng. Không overwrite live data để nhường response mới.

MCU restart làm network tokens/transfer handles/cursors mất hiệu lực; caller phải GetCapabilities rồi resolve lại. Không reuse reply ID qua boot, kể cả numeric transfer_id trùng. Config chỉ đổi khi inactive; profile revision được giữ cố định suốt transfer lifetime. Bridge disconnect phát hiện được có grace5 s rồi cancel, đồng thời underlying30 s deadline luôn áp dụng. Framing/security của UART hoặc kết nối MCU vật lý là binding work tương lai, chưa được mô phỏng như đã implement. Không tự replay pending diagnostic action.

## 7. Error registry and interpretation

Numeric codes là mã MCU API gốc, không phải NRC. Code0=OK. Bảng canonical áp dụng cho replies và records. Detail có thể nêu kernel errno nhưng không lộ credential/address ngoài phạm vi chẩn đoán được phép.

| Code | Symbol | Meaning / caller action |
|---:|---|---|
|1|INVALID_ARGUMENT|Bad required field/length/range; fix input, no side effect|
|2|ACCESS_DENIED|Identity/role/token delegation mismatch|
|3|UNSUPPORTED_VERSION|API/profile feature not supported|
|4|NOT_READY|Service/kernel setup not ready|
|5|BUSY|Main slot/transport resource occupied; no implicit queue|
|6|RESOURCE_EXHAUSTED|Lease/cache/buffer admission bound reached|
|7|API_DEADLINE_EXCEEDED|Call budget ended; query same operation before retrying state-changing call|
|8|UNKNOWN_NETWORK|No configured PN|
|9|NETWORK_START_FAILED|Activation failed; retry only explicit retryable noncommit outcome|
|10|NETWORK_NOT_READY|No valid ready lease/path|
|11|ACQUIRE_ID_CONFLICT|Acquisition identity reused with different content|
|12|ACQUISITION_CANCELLED|Previously cancelled acquisition cannot reopen|
|13|TOKEN_EXPIRED|No new admission/renewal from expired grant|
|14|TOKEN_REVOKED|Released/faulted/owner-revoked token|
|15|STALE_GENERATION|Previous MCU/profile/network generation|
|16|PROFILE_MISMATCH|Expected configuration revision differs|
|17|PROFILE_BUSY|Configuration update while resources active|
|18|ID_CONFLICT|Transfer operation identity reused with changed content|
|19|UNKNOWN_OPERATION|Unknown retained operation/handle; do not assume UDS was never sent|
|20|CAN_UNAVAILABLE|Interface/backend transport failed|
|21|TX_TIMEOUT|Request transmission deadline ended; sent state may bepartial/unknown|
|22|ISOTP_TIMEOUT|Incomplete transport PDU/FC wait expired|
|23|ISOTP_SEQUENCE_ERROR|Consecutive-frame sequence invalid|
|24|ISOTP_FLOW_CONTROL_ERROR|Invalid/overflow/unsupported FC behavior|
|25|RX_OVERSIZE|PDU beyond selected profile capacity; no truncation|
|26|RX_BUFFER_FULL|Cannot retain new wholePDU; terminate explicitly|
|27|NO_DATA|Read wait expired with no next record; nonterminal|
|28|CURSOR_EXPIRED|Requested record prefix already ACKed/released|
|29|CURSOR_AHEAD|Cursor skips beyond next sequence|
|30|TRANSFER_EXPIRED|Absolute TX/RX lifetime ended|
|31|CANCELLED|Explicit abandon/disconnect cleanup|
|32|HANDLE_CLOSED|Explicitlyclosed/expiredretention datahandle|
|33|CHANNEL_QUARANTINED|Endpoint not safe for reuse after old transaction|
|34|INTERNAL_ERROR|Unexpected service failure, no fabricatedUDSresponse|
|35|END_OF_STREAM|Cursor is immediately after terminal record; no more records will appear|

NRC chỉ nằm trong opaque UDS bytes. MCU không được coi7F2278 là final failure hoặc bắt đầu P2* từ payload. Partial data/timeout ở transport, network fault và ADA no-response policy giữ riêng. API retryability không cho quyền reissue UDS.

## 8. Reference call sequence

```text
ADA: GetCapabilities -> boot/profile
ADA: AcquireNetwork(PN_CAN_1,acquire_id=a1) -> READY/token
ADA -> RemoteDiag: execution config incltoken,PDU,own timerprofile
RemoteDiag: BeginTransfer(operation_id=r1,PHYSICAL A,...) -> handle/TXoutcome
RemoteDiag: ReadChunk(handle,cursor=0,wait<=remainingbudget)
  record DATA(response_id=1,offset0,total20,end=true)
RemoteDiag: copy bytes; AckRecords(through_sequence=0)
RemoteDiag: returns received PDU toADA under its own contract
RemoteDiag: CloseTransfer -> acknowledged; guardedresource release
ADA: validatePDU; retain/release PN according session/requestpolicy
```

Thứ tự trả local result và cleanup phải giữ deadline RemoteDiag. Close có bound, quarantine chạy nền. Session10/TesterPresent policy thuộc ADA; không bắt tester dùng OpenAccess/CloseAccess.

## 9. Additional deterministic boundary rules

- Default responder numeric IDs của64 byte records: CAN_1 id1=ECU_A(7E0/7E8), id2=ECU_B(7E1/7E9); CAN_2 id257=ECU_C(7E0/7E8). Bus IDs1/2; per-bus functional group_id1 map configured members. IDs0 dành source-less event. Có thể thêm responder tới8total khi inactive.
- Tại absolute transfer expiry, append TERMINAL trước trả cursor đang chờ event kế nếu reply budget cho phép. RPC deadline sớm hơn thì trả API_DEADLINE_EXCEEDED, không tạo record giả. Query/read hữu hạn sau đó có thể drain retained terminal. NO_DATA chỉ áp dụng khi cả terminal và data đều chưa có lúc read-wait expiry.
- Channel quarantineFAULT giữ tới explicit operator MCU restart/reinitialization cùng capability checks. Chỉ PN reacquire không chứng minh transport an toàn. Closed-data tombstone vẫn inspect được; không UDS resend sau restart.
- Descriptive error/status aliases ở MNET/MTR phải map registry ICD này. Unsupported method trả UNSUPPORTED_VERSION với detail unknown_operation; transfer operation identity lạ trả UNKNOWN_OPERATION. Không thêm API discovery operation vô hạn.

## 10. Canonical field aliases and transport cause mapping

Trong companion profile, `server_generation` bằng `mcu_boot_id`; `profile_generation`/route revision là `profile_revision` được giữ cố định ở MCU-SIM-1, integer tăng khi cài config inactive. `network_epoch` là generation mỗi PN, bắt đầu0 sau cold MCU start; tăng khi activation mới thành công từ OFF/FAULT và khi hard-fault revocation. STOPPING→READY cancellation không reinitialize thì giữ epoch. Client so giá trị trả về, không dự đoán số lần tăng.

| Descriptive backend label | Canonical API code | Safe detail |
|---|---|---|
| BAD_ARGUMENT / INVALID_ROUTE |1 INVALID_ARGUMENT |invalid field/route, no payload execution|
| UNSUPPORTED_PROFILE |3 UNSUPPORTED_VERSION |unsupported feature/profile|
| STALE_ROUTE |16 PROFILE_MISMATCH |current revision permitted forcaller|
| PN_NOT_READY |10 NETWORK_NOT_READY |network state/reason|
| WRONG_OWNER |2 ACCESS_DENIED |no other owner token data|
| UNKNOWN_HANDLE |19 UNKNOWN_OPERATION |unknown runtime operation, not proofunsent|
| FC_TIMEOUT / CF_TIMEOUT |22 ISOTP_TIMEOUT |phase FC/CF onlywhen kernel/capture evidence supports|
| SEQUENCE_ERROR |23 ISOTP_SEQUENCE_ERROR |source/channel and safeerrno|
| FC_OVERFLOW / FC_WAIT_UNSUPPORTED |24 ISOTP_FLOW_CONTROL_ERROR |verified FC status detail|
| LINK_DOWN |20 CAN_UNAVAILABLE |bus/interface epoch|
| KERNEL_IO_ERROR / unclassified backend fault |34 INTERNAL_ERROR |safe rawerrno, no fabricated ISO phase|

Error metadata là API reply/query detail, không append bytes không khai báo vào64 byte DATA header. Transport-error record mang canonical result_code và source/timestamp; fault context chi tiết query bằng GetTransfer khi còn retention. Khi owner disconnect hoặc epoch mất, server chỉ expose current/tombstone metadata được phép, không phục hồi PDU payload đã xóa.
