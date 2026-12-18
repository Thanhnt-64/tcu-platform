# Diagnostic V1 — thiết kế increment và giới hạn

> Historical increment design. Code allocation/binding đã được thay bằng [thiết kế hiện hành](diagnostic-design.md); không dùng filename/build commands cũ để chọn implementation song song. Business rationale và evidence tại mốc cũ vẫn giữ nguyên.

Status: engineering working design, triển khai theo user giao ba coder MCU/RemoteDiag/ADA và một tester độc lập; root tích hợp. Chưa là baseline được user review hoặc template cuối cho toàn platform. [Build/run và source map](https://github.com/Thanhnt-64/tcu-platform/blob/f22c1ca/sourceCode/diagnostic-v1.md), [verification](../verification/diagnostic-v1-verification.md), [checkpoint](../project/diagnostic-v1-progress.md).

## 1. Mục tiêu và allocation

Tester gửi request logical ECU; ADA chuẩn bị network/session, RemoteDiag điều khiển transfer và ghép API data, MCU lo CAN/ISO-TP/source matching. Một request chính được gửi một lần; timeout không tự retransmit UDS. Partial bytes luôn đi cùng lỗi, không được đưa vào successful-PDU validation.

| Process / lớp chính | Business và state sở hữu | Phần giao tiếp |
|---|---|---|
| ADA / ADAV1Mgr::Impl |Resolve target/policy; FIFO admission, PN grants, session preparation, maintenance thread, UDS response validation và final result |Tester Execute; gọi MCU PN/maintenance và Remote Execute/Continue/Close/Cancel |
| RemoteDiag / RemoteDiagV1::Impl + Context |Một active context, trusted owner, absolute receive/lifetime deadlines, binary record validation, chunk assembly và cleanup |ADA synchronous RPC; MCU Begin/Read/ACK/Get/Close/Cancel |
| MCU / MCUMgr::Impl + Transfer/Net/Lease |PN state/leases/idempotency; single main slot, transport arming, PDU records/cursor/credits, expiry/guard |MCU ICD envelope; transport frame callbacks không chứa ADA policy |
| CanTransport |SIMCAN ISO-TP TX/RX, SF/FF/CF/FC, BS8/STmin5ms, sequence/inter-frame deadline, bounded socket buffers |Loopback UDP framebus; actual CAN identifiers theo selected table |
| ECU simulator |Ba ECU fixture, UDS response và fault injection qua CAN frames |Không trả kết quả trực tiếp cho ADA/RemoteDiag |
| Driver + common Runtime |Native broker/resolution/Proxy/Stub, concurrent executor và authenticated binding |HMAC envelope bên ngoài semantic request, bounded64KiB |

Main flow và timer/cleanup: [PlantUML](diagrams/diagnostic-v1-sequence.puml). Diagram chỉ vẽ business call; mọi service RPC đều qua native Driver.

Public traits nằm trực tiếp `interface/`, private headers ở `service/include/`, implementation ở `service/src/`. V1 dùng Pimpl và RAII/shared_ptr cho state có asynchronous lifetime; không Singleton. Callback disconnect giữ weak_ptr, workers giữ shared Context/Transfer; service Stop trước Runtime.Stop. MCUMgr::Impl destructor join/reset CanTransport reader trong destructor body trước khi reverse destruction hủy maps/mutex; không reset transport trong Stop khi invocation TX có thể còn sống. Legacy typed draft giữ nguyên để regression, không được nhầm với executable V1.

## 2. Binding và execution

Native Stub mặc định tại upstream pin serialize bằng strand. V1 cần query/cancel trong khi Begin/Read đang block, và nhiều tester call để admission QUEUE_FULL ngay. Downstream adaptation v2 chọn concurrent dispatch trên bounded16-worker pool (TCU_V1_WORKERS2..32), giữ default native behavior2workers/serialized cho legacy callers. Native Stub capacity64; trước ADA queue còn có giới hạn middleware, quá tải ở tầng đó có thể là transport unavailable.

ADA khóa mutex ngắn để ticket/FIFO8waiting+1active; nhả mutex khi gọi dependency. Remote một readMutex mỗi context, metadataMutex cho handle/TX và atomic close/deadlines; MCU mutex tuần tự hóa mutation, condition wait nhả mutex, transport TX ngoài mutex. Maintenance dùng thread riêng có condition_variable để Stop đánh thức. Không giữ main business mutex trong toàn bộ external call.

Runtime.Call dùng một absolute budget gồm resolve và actual RPC. TCP_NODELAY bật ở accepted+connecting socket để tránh delayed-ACK/Nagle đẩy small control frame qua deadline; source upstream không sửa. ReadChunk có maxwait1000ms, RPC allowance tối đa1040ms để tính MCU reply margin20ms cùng resolution/delivery. Mọi deadline vẫn cap bởi outer/receive/lifetime, không cộng lại receive window sau mỗi chunk.

Credentials từ trusted environment registry; envelope HMAC-SHA256 binds caller/callee endpoint, service, nonce, expiry và args; reply binds request MAC. Semantic caller_instance_id được đối chiếu trusted peer, không lấy role từ request body. Replay cache4096entries có expiry; quota hết thì reject. Đây là development trust model dùng symmetric keys, không mã hóa transport hoặc cấp quyền deployment production.

## 3. Selected V1 policy và timer

Các lựa chọn dưới là engineering profile để code/test rõ ràng, không suy user đã accept mọi giá trị và không gọi chúng là ISO universal timing.

| Concern | Lựa chọn của increment | Deferred / evidence |
|---|---|---|
| DP-001 queue |Global FIFO8waiting+1active; request ID unique trong owner instance khi queued/active; queue deadline tính vào outer |No priority/cancel tester API; DV1-20 |
| DP-002/003 session/concurrency |Fresh1003 trước long/pending fixtures, đóng prep context rồi chờ guard250ms; một main request toàn ADA |Không reuse session/cross-request cache, không parallel dispatch nhiều ECU |
| DP-004 maintenance |ADA phát functional3E80 mỗi2s sau extended prep; MCU kiểm allowlist/group/lease/deadline100ms/rate500ms |Không có general scheduler hoặc production S3 proof; DV1-10/23 |
| DP-005 functional completion |22F190 FIRST_POSITIVE;1901/02/03 COLLECT_UNTIL_TIMER, giữ source/negative/invalid/missing |Chỉ selected operations; không policy mặc định cho mọi SID; DV1-09 |
| DP-006 preparation |Functional selected operations chỉ dùng default session; phải acquire đủ configured PN trước main; failure cleanup/no main TX |Functional extended preparation chưa supported; subset execution chưa selected |
| DP-007 guard |MCU quiet200ms/max2000ms; frame tiếp tục đến thì quarantine; ADA prep/main boundary chờ250ms |Không khẳng định loại được arbitrary late wire response sau guard; DV1-16 |
| DP-008 PN |Lease120s, acquire tối đa3attempt cùng acquireID, backoff200/400ms chỉ khi conclusive retryable; lost reply release stable ID |No blind new acquisition ID/side-effect replay; DV1-07/21/22 |
| DP-009 nested timers |Tester outer<=15s; cleanup reserve650ms; TX1000ms; receive từ confirmed TX, short1000ms/long5000ms; pending78 chuyển P2* working window2000ms, cap outer |Not universal ISO P2/P2*. Relative UDS windows khác per-hop RPC deadlines; DV1-06/10/11/14 |
| DP-010 results |request_id + final error/detail + responses/raw/source/validation_error + partial_data; local errors tách ECU NRC |Không tester progress/lifecycle API; không bịa NRC cho platform fault |
| DP-011/012 transport/reference |SIMCAN-USERSPACE-V1 separate backend; mock fixture CAN table từ MCU-SIM-1 |Kernel CAN_ISOTP/TX confirmation chưa implement, standard conformance/BBB chưa verify |
| DP-013 legacy cloud jobs |Ngoài increment, không thêm MQTT/app job hoặc đổi SYS allocation âm thầm |Tiếp tục open trước baseline toàn diagnostic |
| DP-014 chunks |MCU chỉ xuất DATA khi ISO-TP PDU hoàn chỉnh; API chunks256bytes + header64BE; Remote validate/copy rồi ACK, partial prefix trả kèm timeout |Không gọi thiếu CF là partial complete UDS PDU; DV1-10/11/12/13/15 |
| DP-015 multicaller/backend |Chỉ ADA có NETWORK_MANAGER authority cho Remote API |Second caller/multi-transport arbitration tiếp tục deferred theo user |

MCU một main transfer, maximum4095byte/PDU,64KiB+32PDU retained data,512DATA descriptors,32nonterminal errors + reserved terminal. Lifetime<=30s, terminal retention5s, tombstone300s; peer loss grace5s. Remote max6PDUs/24576bytes per context,64retained contexts, closed metadata5s. Những con số có code không tự có nghĩa đã chạy soak/expiry/quota: xem status từng test.

## 4. Luồng lỗi cần giữ khi sửa code

- Validation/unknown target/unsupported operation fail trước PN/main wire TX. Failed1003 giữ lỗi preparation và không phát request chính.
- Network retry chỉ dùng khi MCU xác nhận startup failed và chưa committed. Lost reply có thể đã commit; reconcile/release bằng acquisition ID.
- Begin reply mất: query cùng operation ID, không phát UDS lần hai. Source correlation/CAN mapping do MCU; Remote kiểm metadata record chứ không tự ghép response theo SID.
- NRC78 là complete UDS PDU, ADA yêu cầu ContinueReceive cùng context. NRC31 là ECU negative result, khác local timeout/transport/validation error.
- MCU hết một bounded ReadChunk wait nhưng call còn hạn trả NO_DATA27; không trả API_DEADLINE_EXCEEDED7. Remote tiếp tục trong configured receive window.
- Remote chỉ trả `responses` khi đủ total/end; timeout trả verified prefix ở `partial_data`, source/length/cause rõ. ACK idempotent sau copy; ACK failure không được mất complete PDU đã copy.
- Cancel/Close là control bounded, không đợi cả quiet guard. Cleanup uncertainty được giữ trong kết quả, không fake resource release success.

## 5. Deviation và acceptance còn mở

**Chưa hoàn thành toàn bộ SWE.1 hoặc MCU-SIM-1.** Kernel backend hiện NOT_READY ngay cả trên host có AF_CAN; cần implement và test riêng, không gọi gap này là chỉ thiếu test. Local CURRENT_TCU được resolve nhưng Remote trả BACKEND_UNAVAILABLE; local Diagnostic/DID/DTC persistence chưa code. Catalogue ECU fixture phục vụ test external, không thay local Diagnostic catalog.

Config/profile V1 đang hardcoded, chưa lấy từ ConfigMgr. JSON contract và selected timers cần review trước chuẩn hóa typed API/common service template. Full quotas, lease120s/tombstone300s/long soak, fault-recovery cases chưa chạy phải giữ PARTIAL/NOT_RUN. Queue/default10s GUI hay changing config không nằm trong code này.

V1 là implementation increment có concrete test evidence, không formal acceptance hoặc ASPICE assessment. SWE.4/5/6 được thực hành qua validator unit, native/chain integration và scenario tests; SYS.4/5 toàn hệ thống vẫn chưa đạt chỉ vì một chuỗi diagnostic đã chạy.
