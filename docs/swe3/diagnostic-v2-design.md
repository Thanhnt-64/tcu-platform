# Diagnostic V2 — bổ sung local server, kernel backend và verification

> Historical increment design. Code allocation/binding đã được thay bằng [thiết kế hiện hành](diagnostic-design.md); không dùng filename/build commands cũ để chọn implementation song song. Business rationale và evidence tại mốc cũ vẫn giữ nguyên.

Engineering working design, tiếp nối [V1](diagnostic-v1-design.md); user yêu cầu hoàn thiện các khoảng trống đã nêu. [Checkpoint hiện tại](../project/diagnostic-v2-progress.md) giữ trạng thái implementation/test, không tự coi tài liệu này là accepted baseline. [SWE.1 Diagnostic](../swe1/diagnostic-requirements.md), [data catalog](../swe1/diagnostic-data-catalog.md), [MCU transport](../swe1/mcu-transport-profile.md) là nguồn business.

## Hai luồng và quyền sở hữu

- External: CLI → ADA → RemoteDiag → MCU → ECU simulator. MCU kernel backend sở hữu ISO-TP segmentation/FC/reassembly; backend SIMCAN vẫn phục vụ test userspace. RemoteDiag ghép các API chunks, ADA quyết định nghiệp vụ UDS.
- Local: CLI → ADA → RemoteDiag → Diagnostic. Không AcquireNetwork, không extended-session preparation, không CAN. Diagnostic là process riêng cho chính CURRENT_TCU, có kho DTC và dynamic DID của nó.

[PlantUML component/sequence](diagrams/diagnostic-v2.puml) chỉ biểu diễn business RPC; các call thực tế qua native binderSocket Driver. V2 giữ API major1 và service IDs hiện có, thêm tcu.diagnostic/0x1301. Các class *V1* tiếp tục là implementation được nâng cấp; số version của increment không bắt buộc đổi namespace hoặc API major.

## Local API và validation

Diagnostic Execute nhận api_major, operation, request_id, target=CURRENT_TCU, addressing, uds_hex và absolute call_deadline_mono_ns. Remote gửi bằng trusted DIAG_BRIDGE; fixture controls dùng TEST_ADMIN riêng. Caller tự ghi role vào JSON không tạo quyền.

Kết quả có source=CURRENT_TCU, error, uds_hex hoặc null, suppressed, fixture_revision, live_revision và did_lengths. Error platform tách khỏi raw ECU NRC. Suppression hợp lệ có error OK, suppressed=true, không có UDS PDU; không tạo positive response giả. Remote gán source metadata local bus0/responder0, không dùng CAN source IDs. ADA kiểm source, SID/DID/subfunction/length và giữ raw negative response.

Static lengths được ADA biết độc lập: F190=17, F189=8,0100=2,0101=4. Dynamic F300..F303 có length1..32, metadata lấy cùng snapshot với response. Metadata không được thay static length hoặc khai DID ngoài profile. Điều này cho phép validate multi-DID/dynamic response mà không query trước rồi gặp race khi definition thay đổi.

Local RDBI tối đa4 occurrences, giữ DID trùng/thứ tự; generic unsupported DID được bỏ khi còn supported DID, nhưng allocated dynamic undefined trả NRC31. Response tối đa128 bytes và không truncate. Dynamic definitions append nguyên tử,8ranges/32 bytes mỗi slot, volatile qua restart. DTC19 01/02/03 dùng persistent dataset, captured bytes bất biến; clear dynamic không xóa DTC.

Timer local dùng LOCAL_DISPATCH tại Remote, cap receive window và outer deadline. Không gọi local timer là confirmed CAN TX. Diagnostic tự giới hạn handler budget và kiểm deadline trước action/commit; SQLite busy/progress guards bảo vệ luồng xử lý.

## Kho dữ liệu và fixture controls

SQLite giữ một validated dataset với schema/catalog version, revision, đúng3 DTC và tối đa12captures. Seed chỉ khi storage mới thật sự trống; existing corrupt/unreadable không bị ghi defaults đè. Durable transaction thành công mới thay in-memory committed view và ACK. CAS revision bảo vệ concurrent replacement; fail commit giữ bản cũ.

GetState/GetCapabilities, SetLiveFixture, ReplaceDtcDataset, ResetFixture và ConfigureFaults là test controls riêng. Capture cùng key không được sửa bytes, trừ explicit reset scenario. Live provider quality/values là volatile; DTC captures persist độc lập. Explicit recovery từ corrupt store phải được TEST_ADMIN gọi với confirm_reinitialize và precondition, giữ artifacts cũ có bound; không recovery âm thầm trên UDS path.

Default đường dẫn state do TCU_DIAG_STATE_DIR chỉ định. Launcher tạo thư mục riêng trong ignored build output. Host libsqlite3 được link; official header fallback có version/hash dưới build/deps, không cài hoặc sửa system packages tự động.

## Kernel backend và capability

ICanTransport tách MCUMgr khỏi adapter. Arm phải reserve đủ receivers trước bất kỳ TX; thất bại rollback các phần đã mở. Kernel physical dùng CAN_ISOTP, functional single-frame dùng raw transmitter theo profile. Raw observer xác nhận local echo của frame TX và theo dõi bus activity; không làm thêm một ISO-TP reassembler ở MCU.

Option/readback/buffer/PDU-allocation gates và vcan interfaces phải có thật trước READY. Nonblocking I/O, watchdogs và bounded cancellation tránh giữ RPC executor vô hạn. Không xác định transmitter đã quiescent thì giữ channel unavailable/quarantine. SIMCAN không tự thay kernel backend khi probe thất bại; capability report ghi rõ backend/detail.

Cloud hiện thiếu AF_CAN, nên kernel code có thể build và test boundary bằng injected socket I/O, nhưng actual kernel integration vẫn cần host Linux phù hợp. Unit fake sockets không chứng minh kernel ABI/timing/echo behavior. Host runner phải thực hiện actual physical/functional/long PDU hoặc báo BLOCKED, không chỉ coi GetCapabilities là acceptance.

## Dừng và request đang chạy

ADA giữ active Remote request ID trước synchronous Execute. Khi Stop, nó gửi existing Cancel operation bằng request ID ngay cả khi chưa nhận context handle, rồi đợi worker drain trong tổng5 s. Remote chỉ cho trusted owner hủy active request cùng ID; ContinueReceive vẫn cần context handle.

Cancel có thể race MCU admission. Nếu cleanup ban đầu chưa thấy operation mà Begin sau đó trả handle, Execute phải reconcile/cancel/close handle đó trước khi trả; không bỏ một MCU transfer vừa được admit. Không cam kết undo ECU side effects. Cleanup uncertainty vẫn được ghi nhận, không tự resend request chính.

MCU shutdown join transport reader trước khi destroy state/mutex. Local SQLite progress callback quan sát Stop/deadline, giữ committed dataset khi transaction chưa hoàn tất. Graceful exit và active-TX/RX disconnect được test riêng, không lấy idle shutdown làm bằng chứng cho mọi interleaving.

## Verification và giới hạn chứng minh

[Independent V2 verification](../verification/diagnostic-v2-verification.md) định nghĩa actual wall-clock expiry120 s/tombstone300 s, authentication replay trên cùng endpoint, reachable quota/count/bytes, retention/guard và active shutdown. Descriptor cap512 không thể exhaust trước lower quotas; phải dùng implication proof cùng actual reachable bounds, không tạo fixture vượt business chỉ để fill512. Mọi PASS áp theo scenario/evidence; không tự tuyên bố full ISO/ASPICE compliance hoặc giải được arbitrary late wire correlation sau controlled guard.
