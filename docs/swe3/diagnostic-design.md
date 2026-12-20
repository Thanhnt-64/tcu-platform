# Diagnostic — thiết kế implementation hiện hành

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

Đây là engineering design sau review của user đối với mốc7174bc1. Business requirements vẫn nằm trong [ADA](../swe1/ada-requirements.md), [RemoteDiag](../swe1/remote-diagnostic-requirements.md), [MCU ICD](../swe1/mcu-interface-contract.md), [Diagnostic](../swe1/diagnostic-requirements.md) và [DID/DTC catalog](../swe1/diagnostic-data-catalog.md). Tài liệu này thay allocation code/binding của các increment trước; không tự baseline mọi DP hoặc tuyên bố ISO compliance.

## 1. Một service, một process, một implementation

| Service | Root manager | Trách nhiệm |
|---|---|---|
| ADA | ADAMgr | Tester admission/validation, FIFO, target/policy, PN/session/TesterPresent orchestration, response validation và final result |
| RemoteDiag | RemoteDiagMgr | Thực hiện route/config do ADA cấp; gọi local Diagnostic hoặc MCU; quản lý receive context/timers, ghép API chunks, ACK và cleanup |
| MCU | MCUMgr | PN leases, route/ownership/quota/transfer admission, CAN/ISO-TP, source matching, record/cursor và quiet/quarantine |
| Diagnostic | DiagnosticMgr + DiagnosticState | UDS server của chính TCU: selected22/19/2C, DID/DTC/dynamic DID, persistence và fixture admin |

ADA dùng `src/main.cpp`. Các process diagnostic còn lại dùng `service/src/main.cpp`. Tất cả gọi native `runService`. App CLI chỉ link ADA public binding. Remote link MCU/Diagnostic public bindings, ADA link Remote/MCU public bindings; không link business manager của service khác.

Chỉ có ADAMgr/RemoteDiagMgr hiện hành. Không có alternative V1 executable hoặc generic service binding. Lịch sử và policy rationale của increment trước còn ở [V1 design](diagnostic-v1-design.md), [V2 design](diagnostic-v2-design.md) và Git; các filename cũ trong đó là historical allocation.

## 2. Interface theo mẫu ADA

[ADA](../../sourceCode/services/ada/README.md) theo mẫu service_a. Trong interface/, IADAMgr.h chỉ khai báo contract, Types.h giữ DTO và ADAApi.h/.cpp chứa binding. Các client C++ dùng ADAApi.h khi cần Proxy. Giữ nguyên mã operation và payload. Các service khác tiếp tục dùng cặp I...Mgr.h/.cpp.

[Sơ đồ component ADA](diagrams/ada-components.puml) phân bổ SWE-ADA-001 đến 005 cho RequestPlan và ADAMgr. DiagnosticTransaction thực hiện SWE-ADA-004, 006, 007, 010, 011 và 013. ResponseWindow cùng UdsValidation thực hiện SWE-ADA-008 đến 012 khi nhận phản hồi. PeerListener và DisconnectHandler xử lý mất endpoint trên Looper. Các RPC đồng bộ thực thi trên Binder worker. ADAMgr giữ tham chiếu tới giao dịch đang chạy để có thể hủy sau khi nhả khóa FIFO.

Interface có virtual business methods. Proxy kế thừa native `ipc::rpc::ServiceProxy<Interface>`; Stub kế thừa native `ServiceStub<Interface>`; Api trait khai báo `Interface/Proxy/Stub/id/name` để Binder tạo binding đúng kiểu.

| Service name / id | Native operation IDs |
|---|---|
| tcu.ada /0x1101 | 1 Execute; 2 GetStats |
| tcu.remotediag /0x1001 | 1 Execute; 2 ContinueReceive; 3 Cancel; 4 Close |
| tcu.mcu /0x1201 | 1 GetCapabilities; 2 GetNetworkState; 3 AcquireNetwork; 4 RenewNetwork; 5 ReleaseNetwork; 6 BeginTransfer; 7 ReadChunk; 8 AckRecords; 9 GetTransfer; 10 CloseTransfer; 11 CancelTransfer; 12 SendMaintenance; 13 GetStats; 14 ConfigureFaults |
| tcu.diagnostic /0x1301 | 1 Execute; 2 GetCapabilities; 3 GetState; 4 SetLiveFixture; 5 ReplaceDtcDataset; 6 ResetFixture; 7 ConfigureFaults |

Operation IDs là phần native dispatch, không gửi operation string tới generic Invoke. Payload bắt đầu ngay bằng schema của service. ADA/Remote dùng U16=2, MCU/local Diagnostic giữ DTO major/layout riêng; mỗi method có codec riêng, đọc đúng field/order, kiểm enum/length/count và reject trailing bytes. String/blob dùng U32 length; collections có limit theo contract. MCU ReadChunk mang nguyên binary record64+data_len (≤320bytes), không hex/JSON trên IPC. Types.h và binding `.cpp` là source authority cho wire schema.

Call path thực: client `Binder::getService<Api>(name, remainingDeadline)` → typed `Proxy::Method` → encode bounded DTO → native `transact(Operation, bytes, remainingDeadline)` → native Driver/Stub → service `Stub::onTransact` decode → manager method → typed result → native reply. [PlantUML source](diagrams/diagnostic-native-binding.puml) thể hiện cả local/external route.

## 3. Boundary của middleware và helpers

Native binderSocket sở hữu Process/Binder, endpoints, registry, socket framing, routing, correlation, pending replies, executor và disconnect notifications. Pin upstream085a152 giữ nguyên. [prepare_binder.py](../../tools/prepare_binder.py) áp patch đã version-control lên ignored build copy, không sửa checkout submodule hoặc tải version khác.

Additive native APIs gồm resolve/transact timeout, proxy remote address, Binder identity, optional worker count/concurrent dispatch và optional manager Stop trước Process shutdown. Legacy defaults vẫn serialized/two workers. Các service diagnostic chọn16 workers/concurrent, còn business admission tự giới hạn. TCP_NODELAY tránh stall small nested calls. Đây là downstream adaptation cần review trước khi đề xuất upstream, không được coi pin gốc đã cung cấp các API mới.

Proxy truyền trực tiếp `ipc::Bytes` cho transact. Các binding ghép field theo DTO của từng API bằng [Fields.h](../../sourceCode/services/Fields.h) và IntegerCodec của binderSocket. Stub đọc các field từ payload, kiểm tra giới hạn và trả kết quả qua native reply.

Auth helper/credential registry/HMAC/role ACL đã được gỡ theo user. Manager lấy endpoint từ `Binder::callingPeer()` trên luồng thực thi của Stub. Native Driver vẫn chịu routing/correlation. Mọi internal caller dùng supported APIs mà không cần role/credential, nhưng token/context/lease vẫn gắn session sở hữu. Sau khi bỏ prefix chung, cần rebuild tất cả client và service cùng nhau. [Profile và change impact](../architecture/internal-ipc-profile.md).

## 4. Execution, ownership và lỗi

Sync API chạy trên native business workers. ADA giữ FIFO8waiting+1active; Remote giữ một admission slot, bounded contexts và per-context read serialization; MCU khóa domain state, nhả lock khi blocking transport; Diagnostic giữ coherent dataset/atomic mutation. Không giữ business mutex qua downstream RPC. Không cần singleton toàn hệ thống: mỗi composition root sở hữu một manager instance trong process.

ADA/Remote InputMgr chỉ nhận external peer events, coalesce bounded notifications và dispatch trên MainLooper; sync request/response không bị chuyển thành event queue. Callback capture weak owner; stop deactivates/drains/joins looper. Stop đánh thức pending work và thực hiện bounded cancel/cleanup trước khi native Process dừng. Filesystem/kernel syscall có thể stall; deadline admission không là hard real-time guarantee của host.

Tester outer deadline, Remote receive window và từng MCU API budget là các giới hạn khác nhau. Downstream calls dùng remaining absolute budget, giữ reply/cleanup reserve. Lost Begin reply được query theo stable operation ID, không resend UDS. Nếu Begin còn có thể admit muộn, Remote giữ slot tới khi Begin call deadline hết và reconcile/cleanup handle. Cancel không có nghĩa rollback side effect ở ECU.

MCU decode/source/cursor/ACK bounds vẫn theo ICD. Remote ghép verified chunks, giữ partial prefix khi timeout/integrity/transport error; ADA quyết định SID/DID/NRC và functional policy. CURRENT_TCU route không acquire PN hoặc gọi MCU. ECUReset ngoại vi chỉ mô phỏng response, không thiết kế ECU reboot business.

## 5. Persistence và dependencies

Diagnostic dùng bounded binary snapshot `diagnostic.bin` thay dependency SQLite đã tự thêm trước đây. Commit: staging write → file fsync → atomic rename → directory fsync → publish memory/ACK. Failure trước rename giữ old bytes/revision. Directory sync failure sau rename trả OutcomeUncertain và NOT_READY; explicit recovery cần xác nhận, không fake rollback. Corrupt state không tự reseed; forensic files và file sizes có limit. Dynamic definitions/live fixture vẫn RAM; DTC/captures đã commit sống qua restart. Chi tiết và failure tests ở [module README](../../sourceCode/services/diagnostic/README.md).

Không có nlohmann/JSON DOM hoặc SQLite dependency trong production/build. [Dependency inventory](../../sourceCode/DEPENDENCIES.md) ghi native binderSocket, Asio và existing OpenSSL. User phải quyết định dependency mới trước khi đưa vào design; test JSON bằng Python standard library không là runtime wire protocol.

## 6. Review và verification

[SKILL.md](../../SKILL.md), root `.clang-format`, architecture guards và [Hook.md](../../Hook.md) áp dụng cho mọi code thuộc dự án. Main agent phải review call path/dependencies/lifecycle/bounds trực tiếp; tester PASS không thay architecture review. [Trace requirement/code/case](../verification/ipc-correction-trace.md) liên kết artifact hiện hành. [Verification](../verification/ipc-correction-verification.md) ghi kết quả mới của corrected source, không tái sử dụng PASS cũ. [Checkpoint](../project/ipc-correction-progress.md) lưu progress/commands để resume.

Kernel backend có implementation và injected tests; actual SocketCAN acceptance trên Cloud vẫn cần capability probe và có thể BLOCKED. ConfigMgr business và các app khác chưa được triển khai trong scope diagnostic này. SWE/ISO/BBB acceptance không được suy từ một engineering regression suite.
