# SWE.1 — ADA software requirements, draft v0.1

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

Current implementation/evidence update2026-12-19: published `a6c1095` có native typed Interface/Proxy/Stub, local server và kernel backend code. [Current design](../swe3/diagnostic-design.md), [requirement/code/case trace](../verification/ipc-correction-trace.md), [fresh reports](../verification/ipc-correction-verification.md) và [SYS.3 allocation](../sys3/implementation-allocation.md) là entry hiện hành. V1/V2/draft paragraphs dưới giữ lịch sử tại mốc viết; generic RPC/SQLite/V1 source không còn current implementation. Kernel actualwire/UbuntuBBB/full-SRS acceptance còn BLOCKED/deferred, không tự Verified từ existing software PASS.

## Vai trò của tài liệu

ADA là cửa vào diagnostic cho tester. Nó kiểm tra yêu cầu, xác định ECU cần gọi, chuẩn bị network/session theo chính sách và kiểm tra kết quả cuối.

CLI gửi yêu cầu logic; ADA điều phối; RemoteDiag chuyển request/response; MCU quản lý partial network và CAN/ISO-TP; Diagnostic phục vụ ECU nội bộ.

**Thuật ngữ cần biết.**

- **Physical/functional:** gửi tới một ECU cụ thể hoặc nhóm ECU theo operation policy.
- **NRC:** mã phản hồi âm do ECU trả; lỗi cục bộ của platform được báo riêng.
- **TesterPresent:** bản tin duy trì session khi chính sách yêu cầu, không phải timer mặc định cho mọi SID.

*Biên tập cách trình bày ngày 2026-12-06. Đọc [quy ước trình bày spec](reading-guide.md); các ID, giới hạn và trạng thái Proposed/deferred vẫn giữ phạm vi đã ghi.*

Ngày:2026-11-21. Owner: ADA service. Trạng thái: yêu cầu suy ra từ user agreements để review; chưa software verification hoặc baseline. Protocol reference ISO14229-1:2013; diễn giải chỉ giới hạn trong clauses đã đọc ở [reference notes](../references/iso14229-1-2013-review.md).

## Sources and traceability boundary

- A-IN: user chốt logical target và raw UDS input ngày2026-11-21.
- A-LOCAL: user chốt CLI→ADA→RemoteDiag→local Diagnostic, không CAN/network preparation.
- A-PREP: user xác nhận gọi MCU partial-network API trực tiếp, retry mở mạng hữu hạn, gửi10 03 chuẩn bị session và hành vi khi lỗi.
- A-RESULT: user chốt một final result, raw responses có source, platform errors riêng NRC; không public lifecycle model.
- A-POLICY: queue ADA, functional/session policy theo operation đã đồng ý về hướng; chi tiết còn deferred.

Nguồn được ghi trong [proposal agreements](../proposals/diagnostic/architecture.md). SYS.1 STK-010..014 cho diagnostic intent chung. Phân bổ job/client cũ ở SYS-CMD/SYS-DIAG khác phạm vi ADA/local-server mới. Chưa được claim exact SYS.2 trace đầy đủ; phải đối chiếu impact theo DP-013 trong [open points](../proposals/diagnostic/open-points.md) trước diagnostic SWE.1 baseline. Các yêu cầu dưới không kế thừa ngầm cloud persistence/exactly-once hoặc giả định Diagnostic là UDS client.

## Request and result semantic contract

Input gồm request_id, addressing PHYSICAL/FUNCTIONAL, logical target ECU/group và uds_request bytes có SID. Tester không gửi channel/partial network/timer implementation config. Native caller-session liên kết channel; không có authentication hoặc role ACL. Result gồm request_id, overall error và responses[] với source_ecu/raw uds_response/validation_error khi áp dụng. Encoding, numeric error codes và requestID scope/reuse chưa chốt ở đây.


<a id="swe-ada-001"></a>
### SWE-ADA-001 — Nhận yêu cầu theo ECU logic

**Mục đích nghiệp vụ.** Giúp tester gọi diagnostic mà không phải biết cách ánh xạ bus.

**Yêu cầu chính xác.**

- ADA phải nhận logical request contract đã định nghĩa và gắn một final result với đúng request/caller ban đầu.
- Tester không phải cung cấp các field ánh xạ mạng ECU.


<a id="swe-ada-002"></a>
### SWE-ADA-002 — Kiểm tra trước khi gửi diagnostic

**Mục đích nghiệp vụ.** Tránh gửi yêu cầu sai định dạng hoặc vượt quyền tới ECU.

**Yêu cầu chính xác.**

- Trước dispatch phải kiểm tra format/length, operation, addressing, profile được hỗ trợ và quyền caller.

**Giới hạn và xử lý lỗi.**

- Nếu sai, trả platform error tương ứng, không gửi local request hoặc CAN.


<a id="swe-ada-003"></a>
### SWE-ADA-003 — Tra cấu hình đích và chính sách operation

**Mục đích nghiệp vụ.** Giữ quyết định nghiệp vụ diagnostic tại một đầu mối.

**Yêu cầu chính xác.**

- ADA phải resolve logical target thành route local/external, cấu hình mạng ECU và operation policy.
- Unknown target hoặc config error phải dừng trước dispatch.

**Giới hạn và xử lý lỗi.**

- Không áp một session rule chung cho mọi request có cùng SID.


<a id="swe-ada-004"></a>
### SWE-ADA-004 — Đi đúng luồng diagnostic nội bộ

**Mục đích nghiệp vụ.** Giúp đọc dữ liệu chính TCU mà không mở mạng xe ngoài.

**Yêu cầu chính xác.**

- Route local phải qua RemoteDiag tới Diagnostic local server, rồi ADA kiểm tra response.
- Luồng này không acquire partial network và không phát CAN ra ngoài.


<a id="swe-ada-005"></a>
### SWE-ADA-005 — Xử lý yêu cầu tuần tự với hàng đợi hữu hạn

**Mục đích nghiệp vụ.** Tránh nhận công việc vượt khả năng xử lý của ADA.

**Yêu cầu chính xác.**

- ADA phải queue request để xử lý tuần tự.

**Giới hạn và xử lý lỗi.**

- Khi quá tải phải trả QUEUE_FULL thay vì nhận việc vô hạn.
- Không yêu cầu public progress/lifecycle API.


<a id="swe-ada-006"></a>
### SWE-ADA-006 — Chờ partial network sẵn sàng thật

**Mục đích nghiệp vụ.** Tránh gửi request chính trước khi có đường tới ECU ngoài.

**Yêu cầu chính xác.**

- Nếu cần external network, ADA gọi MCU management API và đợi READY.
- command accepted chưa đủ.
- Network preparation được retry hữu hạn.

**Giới hạn và xử lý lỗi.**

- Hết retry phải trả NETWORK_PREPARATION_FAILED và chưa gửi main request.


<a id="swe-ada-007"></a>
### SWE-ADA-007 — Chuẩn bị extended session khi operation cần

**Mục đích nghiệp vụ.** Giúp request chính chỉ chạy sau khi ECU đã chấp nhận session cần thiết.

**Yêu cầu chính xác.**

- Nếu operation policy yêu cầu, ADA gửi UDS10 03 thông thường qua RemoteDiag và kiểm tra kết quả trước main request.
- Thất bại trả SESSION_PREPARATION_FAILED, giữ ECU NRC thật nếu có và không truyền main request.


<a id="swe-ada-008"></a>
### SWE-ADA-008 — Kiểm tra response đúng yêu cầu ban đầu

**Mục đích nghiệp vụ.** Ngăn dữ liệu trả về sai SID hoặc nội dung được coi là thành công.

**Yêu cầu chính xác.**

- ADA cấp route/operation/timer configuration đã resolve cho RemoteDiag và gắn response với đúng original request/source.

**Giới hạn và xử lý lỗi.**

- Sai response format, SID hoặc echo phải trả INVALID_RESPONSE, không báo success.


<a id="swe-ada-009"></a>
### SWE-ADA-009 — Giữ nguyên phản hồi âm của ECU

**Mục đích nghiệp vụ.** Cho tester thấy lỗi ECU thật và phân biệt phản hồi đang chờ.

**Yêu cầu chính xác.**

- Với final valid ECU negative response, phải giữ raw PDU/NRC.
- Physical result thể hiện ECU_NEGATIVE_RESPONSE.
- NRC78 là pending theo protocol rules đã review, không phải terminal rejection.


<a id="swe-ada-010"></a>
### SWE-ADA-010 — Kết thúc khi hết thời gian chờ request chính

**Mục đích nghiệp vụ.** Tránh vô tình thực hiện lặp diagnostic có side effect.

**Yêu cầu chính xác.**

- Hết hạn chờ main request phải trả RESPONSE_TIMEOUT, không tự truyền lại UDS.
- Timeout không khẳng định ECU chưa thực hiện operation.


<a id="swe-ada-011"></a>
### SWE-ADA-011 — Trả một kết quả cuối cùng

**Mục đích nghiệp vụ.** Giữ API tester đơn giản nhưng vẫn biết nguồn từng response.

**Yêu cầu chính xác.**

- ADA phải trả một final result chứa các response có nguồn rõ ràng.

**Giới hạn và xử lý lỗi.**

- Không yêu cầu public lifecycle status hoặc streaming progress.
- Khi validation lỗi vẫn giữ raw bytes an toàn trong giới hạn profile.


<a id="swe-ada-012"></a>
### SWE-ADA-012 — Chọn chính sách functional theo operation

**Mục đích nghiệp vụ.** Tránh một chính sách chung làm sai ý nghĩa các dịch vụ UDS khác nhau.

**Yêu cầu chính xác.**

- ADA phải resolve functional preparation và completion policy theo operation.

**Giới hạn và xử lý lỗi.**

- Chỉ hỗ trợ first-positive hoặc collection-until-timer khi operation policy tương ứng đã định nghĩa.
- Không mặc định all-or-fail hoặc collect-all.


<a id="swe-ada-013"></a>
### SWE-ADA-013 — Duy trì session theo chính sách đã xác định

**Mục đích nghiệp vụ.** Tránh phát TesterPresent không cần thiết hoặc tin session cache quá lâu.

**Yêu cầu chính xác.**

- ADA điều phối session maintenance theo session/operation và standard timing áp dụng.
- không coi MCU/server state và expiry trong cache tồn tại mãi.

**Giới hạn và xử lý lỗi.**

- Không bật một TesterPresent timer vô điều kiện cho từng SID.


<details>
<summary>Truy vết nguồn yêu cầu và hồ sơ kiểm chứng hiện có</summary>

| Mã yêu cầu | Source | Verification scenario | Deferred gate |
|---|---|---|---|
| [SWE-ADA-001](#swe-ada-001) | A-IN/A-RESULT | CLI submits ReadVIN with only logical target; result associates correctly | Request identity scope defined before multi-client implementation |
| [SWE-ADA-002](#swe-ada-002) | A-IN/A-LOCAL | Mutated SID format, unsupported operation and denied caller show no downstream dispatch | Profile/schema limits at interface design |
| [SWE-ADA-003](#swe-ada-003) | A-IN/A-PREP | Local vs external, unknown target; same SID with DIDs requiring different session | DP-012 |
| [SWE-ADA-004](#swe-ada-004) | A-LOCAL | Local VIN read; MCU network/CAN counters unchanged | None for route principle |
| [SWE-ADA-005](#swe-ada-005) | A-POLICY/A-RESULT | Burst admissions, overload explicit, no progress API requirement | DP-001/003 capacity/scheduling scope |
| [SWE-ADA-006](#swe-ada-006) | A-PREP | MCU opens on retry then succeeds; permanent failure never sends main request | DP-008 count/backoff/deadline/shared holds |
| [SWE-ADA-007](#swe-ada-007) | A-PREP | Positive session then main request; session NRC/malformed/timeout prevents main send | DP-002/006 policy/reuse |
| [SWE-ADA-008](#swe-ada-008) | A-IN/A-RESULT | Wrong response SID/DID/length and wrong source context | DP-007/009 timer/late-response details |
| [SWE-ADA-009](#swe-ada-009) | A-RESULT, ISO AnnexA.1 NRC78 | Physical NRC31 vs NRC78→final positive | DP-009 pending/deadline mechanics |
| [SWE-ADA-010](#swe-ada-010) | A-RESULT | Drop response after successful transmission, count no automatic retry | DP-009 exact timer contract |
| [SWE-ADA-011](#swe-ada-011) | A-RESULT | Positive, negative, timeout, invalid response and mixed functional results | DP-010 encoding/limits |
| [SWE-ADA-012](#swe-ada-012) | A-POLICY/A-RESULT | Separate first-positive and collect-window fixtures, no blanket success from first NRC | DP-005/006/007 must resolve per operation |
| [SWE-ADA-013](#swe-ada-013) | A-PREP/A-POLICY; ISO9.2/9.6 | Default session without unnecessary keepalive; non-default maintenance fixtures | DP-002/003/004/011 |

</details>


## Boundaries and implementation readiness

ADA validation không bỏ qua session/security eligibility của Diagnostic server hoặc MCU API safety/transport checks. ISO-TP/frame thuộc MCU. RemoteDiag thực thi response-wait timer configuration; callbacks/deadlines và session-maintenance exception coordination phải chốt qua DP-009/004 trước implementation. Tài liệu này chưa chọn IPC, classes, threads, transaction database hoặc event bus.

Requirement còn gate DP là draft intent hợp lệ, chưa phải behavior sẵn sàng implement hoặc complete test procedures. Deferred register giữ owner/gate; user không phải tự nghĩ low-level business để tiếp tục phân tích. Acceptance tests cần concrete limits/default profile khi gate tương ứng đóng. Hiện chỉ document inspection; mọi product scenario NOT RUN.

## Implementation checkpoint — draft IPC 2026-12-16

Theo yêu cầu user, đã có [ADA draft code, trace Markdown và host evidence](../../sourceCode/services/ada/README.md) cho physical CURRENT_TCU22F190 qua RemoteDiag. Profile chỉ phục vụ review increment; không đổi các yêu cầu trên hoặc đóng DP. RemoteDiag chưa trả UDS backend responses nên các nghĩa vụ response validation/pending/timing/PN/session/queue vẫn cần đối chiếu current verification; internal auth đã được user loại khỏi scope.

## Implementation checkpoint — Diagnostic V1 2026-12-18

User đã giao implement ba service MCU/RemoteDiag/ADA và tester độc lập. [V1 design](../swe3/diagnostic-v1-design.md) lưu selected engineering policy/allocation; [verification hiện hành](../verification/ipc-correction-verification.md) ghi kết quả sau user review và [run guide](../../sourceCode/diagnostic.md) để đọc/chạy code. Các mô tả NOT_RUN hoặc chưa-backend ở checkpoint cũ phía trên là lịch sử tại thời điểm viết, không thay current status.

Coverage chỉ áp SIMCAN-USERSPACE-V1 và selected operations; không tự Verified toàn SWE.1 hoặc user-accept các DP. Kernel MCU-SIM-1 backend và local Diagnostic vẫn chưa implement; expiry/soak/quota/replay còn PARTIAL theo verification. Yêu cầu gốc và ID được giữ nguyên.

## Implementation supplement — V2

User yêu cầu hoàn thiện tiếp V1. [V2 design](../swe3/diagnostic-v2-design.md), [allocation/evidence map](../verification/diagnostic-v2-trace.md) và [current verification](../verification/diagnostic-v2-verification.md) giữ trạng thái mới. Local Diagnostic và kernel backend đã có implementation; runtime kernel acceptance vẫn phụ thuộc host có AF_CAN. Checkpoint/V1 NOT_IMPLEMENTED/NOT_RUN cũ là lịch sử theo version, không sửa requirement IDs hoặc tự đổi accepted baseline.
