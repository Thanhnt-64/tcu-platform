# Software Requirements Specification — MCU Communication Service

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

Current implementation/evidence update2026-12-19: published `a6c1095` có native typed Interface/Proxy/Stub, local server và kernel backend code. [Current design](../swe3/diagnostic-design.md), [requirement/code/case trace](../verification/ipc-correction-trace.md), [fresh reports](../verification/ipc-correction-verification.md) và [SYS.3 allocation](../sys3/implementation-allocation.md) là entry hiện hành. V1/V2/draft paragraphs dưới giữ lịch sử tại mốc viết; generic RPC/SQLite/V1 source không còn current implementation. Kernel actualwire/UbuntuBBB/full-SRS acceptance còn BLOCKED/deferred, không tự Verified từ existing software PASS.

## Vai trò của tài liệu

MCU service mô phỏng tầng adaptation: mở partial network, gửi/nhận CAN và ISO-TP, giữ tài nguyên transfer và cung cấp dữ liệu cho RemoteDiag qua API đồng bộ.

ADA giữ chính sách diagnostic và token PN; RemoteDiag chuyển yêu cầu và đọc chunks; MCU chịu transport/matching; ECU responder simulator là thành phần riêng.

**Thuật ngữ cần biết.**

- **Partial network (PN):** mạng logic cần sẵn sàng trước khi gọi nhóm ECU tương ứng.
- **Lease/token:** quyền giữ mạng có owner, thời hạn và thế hệ rõ ràng.
- **Handle/cursor:** mã transfer / vị trí đọc một record của transfer.
- **ACK/guard:** xác nhận đã giữ dữ liệu / khoảng chờ an toàn trước khi tái dùng kênh.

*Biên tập cách trình bày ngày 2026-12-06. Đọc [quy ước trình bày spec](reading-guide.md); các ID, giới hạn và trạng thái Proposed/deferred vẫn giữ phạm vi đã ghi.*

**Document:** SRS-MCU-001; **version:**1.0 engineering draft; **ngày:**2026-11-22; **profile:**MCU-SIM-1. Author/root integrator và network/transport peer agents. AI peer review không phải independent automotive assessment. User ủy quyền chọn profile cụ thể; defaults không được ghi sai thành từng approval riêng. Chưa implementation hoặc hardware/ISO conformance evidence.

## 1. Purpose and document set

Tài liệu đặc tả lower MCU communication service mô phỏng cho TCU. MCU sở hữu partial-network resources và external CAN/ISO-TP transfer; RemoteDiag ghép API chunks; ADA giữ diagnostic validation/session/operation policy.

| Read order | Artifact | Authority |
|---|---|---|
|1|This SRS|Scope, responsibility, selected limits and overarching requirements|
|2|[API/data-record ICD](mcu-interface-contract.md)|Exact operations, response/cursor/ACK/timeout semantics,64byte record layout,error codes|
|3|[MNET-1 network profile](mcu-network-profile.md)|Partial-network state, acquisition/release/retry/lease behavior|
|4|[MCU-CAN-1 transport profile](mcu-transport-profile.md)|CAN addresses, ISO-TP profile, frames/kernel capability gates|
|5|[Verification plan](../verification/mcu-verification.md)|Traceability,test procedures,boundary/fault campaigns|

Khi tài liệu chồng nội dung, shared ICD là chuẩn của numeric error names/encoding và lifecycle limits. Network/transport profile giải thích symbolic kernel causes nhưng không định nghĩa lại API return values. Behavioral conflict là review defect, không phải quyền chọn tùy ý một trong hai. Version change phải impact review cả bốn spec.

Sơ đồ: [boundary](diagrams/mcu-boundary.puml), [chunk transfer](diagrams/mcu-chunk-transfer.puml), [PN states](diagrams/mcu-network-states.puml).

## 2. Sources and scope

User đã xác nhận: ADA→RemoteDiag→MCU đồng bộ; ADA gọi trực tiếp MCU API cho partial network; MCU giữ network readiness/CAN/ISO-TP/source matching; RemoteDiag ghép API chunks và trả timeout/partial bytes khi phù hợp; ADA–Remote và Remote–MCU có timer agreements riêng; chỉ mô phỏng MCU; các caller/transport độc lập khác deferred. Xem [diagnostic scope](../proposals/diagnostic/architecture.md) và [open decisions](../proposals/diagnostic/open-points.md).

Protocol reference có sẵn: ISO14229-1:2013 chỉ cho UDS-facing distinctions và ngoại lệ functional3E80. CAN transport là restricted classic ISO-TP profile; chưa cung cấp/chọn ISO15765-2 edition cho conformance. Linux kernel/options phải kiểm chứng, không suy từ nhãn Ubuntu. Chưa claim full AUTOSAR partial networking hoặc ECU firmware implementation.

Phạm vi: một mcu-communication-service process; hai virtual CAN interfaces thật; network/control API; physical+functional transport; complete-PDU receive/API chunks; deadlines/resources/security/health; restart/fault behavior; external ECU responders cấu hình riêng.

Ngoài phạm vi: realMCU firmware, vehicle power, transceiver/NM wake frames thật, Ethernet/DoIP/CANFD/29bit/extended-addressing/extended-length4096+, persistent diagnostic jobs, tự retry UDS, arbitrary rawCAN API, business DID/NRC/session và caller độc lập mới. Libraries/kernel là lựa chọn implementation; ECU simulator là equipment riêng.

## 3. Functional allocation and terminology

```text
ADA -------- Acquire/Renew/Release PN --------> MCU control API
ADA -> RemoteDiag -- Begin/Read/ACK/Close ----> MCU transfer API
                                             CAN_ISOTP / SocketCAN
                                             vcan0 / vcan1 -> ECU simulators
```

- **Lease:** quyền/nhu cầu giữ network thuộc ADA, expiry120 s, renew rõ ràng; khác UDS session hoặc transport handle.
- **Transfer:** một main external context giữ config/PN, có thể gồm functional branches trên cả hai bus. Profile đầu chỉ một active main context toàn hệ thống.
- **PDU:** complete UDS payload từ ISO-TP, tối đa 4095 bytes. MCU không diễn giải ý nghĩa diagnostic.
- **API chunk:** phần của complete PDU ≤256 bytes, header64 bytes, có sequence/response/source metadata; khác CAN frame.
- **Record:** một DATA/TRANSPORT_ERROR/TERMINAL entry bất biến trong stream, có global sequence.
- **Read timeout:** chưa có next record trong bounded call; chưa chứng minh ECU không trả lời hoặc operation đã final.
- **Terminal:** MCU đã kết thúc thu transport resource; không phải đánh giá UDS success/NRC.
- **Partial API data:** Remote chỉ copy prefix của PDU qua chunks. ISO-TP incomplete error có thể không có bytes để trích; phải giữ khác biệt này.

Network/transfer state công bố là dữ liệu quản lý tài nguyên tầng dưới. Không bắt tester có request lifecycle/progress API; proposal request-status cũ vẫn bị loại.

## 4. Operating environment and profile constants

BBB/Ubuntu chạy MCU/RemoteDiag/ADA chung Linux monotonic clock. Harness tạo isolated vcan0/vcan1 và ECU responders cùng network namespace/kernel. ADA/Remote là process riêng; native binding cấp caller-session, không authentication/role ACL. Resource owner do native session quyết định, không lấy từ flag/identity trong DTO. Thiếu kernel support/privilege phải NOT_READY hoặc test BLOCKED, không giả transport success.

Các hằng số chính:

- Network:2buses;8configured responders;1main transfer;64lease slots;120slease và30srenew;50msready fixture;1500msstart deadline/2000msAcquire API;3ADAattempts, gaps200/400 ms.
- Data:4095physical/7functional PDU bounds;256API chunk bytes;64 KiB retainedpayload/32PDU/512DATA descriptors;32nonterminal events và reservedterminal.
- Timing:5000msTXbudget;30000msTX/RX lifetime;1000msRead wait;5000msterminal retention;100msCancel/Close ceiling;200msquietguard/max2000msquarantine;PN transferpin ≤32000 ms kể cả guard.
- History:300stombstone/1024operation cache. Không parameter nào âm thầm override budget khác; mỗi wait phải bị chặn bởi mọi limit áp dụng.

Reference workload thường:3 ECU peers A/B CAN_1 vàC CAN_2; một main physical/functional plan; controlled4095 byte responses; Remote đọc/ACK; một ADA owner có hai live PN tokens; maintenance3E80 mỗi 2 s ở scenario phù hợp. Stress thêm8responders/overflow/slow caller/faults. Target MCU userspace RSS ≤32 MiB, không tính external responders/kernel buffers; phải đo cùng whole-TCU target ≤256 MiB, chưa claim đạt. Kernel buffers/FDs/pools cũng có bound/report; evidence ghi cả empty/cold setup và fault states.

## 5. Top-level software requirements


<a id="swe-mcu-001"></a>
### SWE-MCU-001 — Tách MCU adaptation khỏi chính sách diagnostic

**Mục đích nghiệp vụ.** Giữ transport và ECU responder có trách nhiệm độc lập.

**Yêu cầu chính xác.**

- MCU phải là adaptation service riêng, chỉ nhận major1 methods và advertised capabilities.

**Giới hạn và xử lý lỗi.**

- Không gộp external response server hoặc UDS tester policy vào MCU.


<a id="swe-mcu-002"></a>
### SWE-MCU-002 — Công bố khả năng thực tế trước khi sử dụng

**Mục đích nghiệp vụ.** Cho caller biết runtime có đáp ứng profile đã chọn không.

**Yêu cầu chính xác.**

- GetCapabilities phải báo actual runtime boot UUID, profile revision, CAN/ISO-TP support, mappings, limits và error version trước khi client dùng resource.


<a id="swe-mcu-003"></a>
### SWE-MCU-003 — Giới hạn thời gian từng API đồng bộ

**Mục đích nghiệp vụ.** Tránh một lệnh đọc đang chờ chặn điều khiển tài nguyên.

**Yêu cầu chính xác.**

- API đồng bộ phải có monotonic deadline riêng cho từng call.
- Read hoặc TX đang chờ không được chặn cancel/release/GetState vượt các bounds của chúng.


<a id="swe-mcu-004"></a>
### SWE-MCU-004 — Gắn tài nguyên với đúng caller và lần chạy

**Mục đích nghiệp vụ.** Tránh dùng handle cũ hoặc đọc dữ liệu của process khác.

**Yêu cầu chính xác.**

- Handles/leases/cursors phải liên kết owner instance, MCU boot và config/network epoch áp dụng.
- Restart hoặc identity cũ phải bị từ chối mà không TX ngoài ý muốn hoặc lộ dữ liệu.


<a id="swe-mcu-005"></a>
### SWE-MCU-005 — Chỉ cấp network token khi mạng sẵn sàng

**Mục đích nghiệp vụ.** Tránh caller gửi diagnostic sau một lệnh mới được nhận nhưng chưa mở mạng.

**Yêu cầu chính xác.**

- Acquire chỉ success khi READY và token đã commit.
- Logical acquisition phải idempotent, retry/rollback hữu hạn và dùng shared-hold semantics theo MNET-1.


<a id="swe-mcu-006"></a>
### SWE-MCU-006 — Giữ đủ tài nguyên trước khi truyền

**Mục đích nghiệp vụ.** Tránh request chỉ gửi được một phần vì thiếu receiver hoặc token.

**Yêu cầu chính xác.**

- Trước mọi send, transfer admission phải kiểm tra/giữ nguyên tử toàn branch tokens, receivers và resources.
- Race release/fault phải có kết quả xác định.


<a id="swe-mcu-007"></a>
### SWE-MCU-007 — Giữ nội dung UDS nguyên vẹn

**Mục đích nghiệp vụ.** Để ADA và Diagnostic chịu trách nhiệm kiểm tra nghiệp vụ.

**Yêu cầu chính xác.**

- MCU chỉ thực hiện transport/API validation hữu hạn, không validate SID/DID/session.
- Positive, NRC78 và error PDUs được trả nguyên bytes như dữ liệu opaque.


<a id="swe-mcu-008"></a>
### SWE-MCU-008 — Xác định ECU theo bus và receiver mapping

**Mục đích nghiệp vụ.** Tránh hai bus có CAN ID giống nhau bị coi là cùng ECU.

**Yêu cầu chính xác.**

- Physical targets và functional branch plans dùng bus-addressing đã cấu hình.
- Source identity lấy từ bus+receiver mapping, không chỉ CAN ID hoặc caller assertion.


<a id="swe-mcu-009"></a>
### SWE-MCU-009 — Giữ thời hạn tuyệt đối của transfer

**Mục đích nghiệp vụ.** Ngăn caller kéo dài tài nguyên bằng các lần đọc hoặc gia hạn.

**Yêu cầu chính xác.**

- Main transfer lifetime tính tuyệt đối từ admission.
- Read/Ack, pending PDUs hoặc lease renew không kéo dài nó.

**Giới hạn và xử lý lỗi.**

- Chỉ có một global main slot, không queue vô hạn.


<a id="swe-mcu-010"></a>
### SWE-MCU-010 — Tránh truyền lặp khi gửi lại Begin

**Mục đích nghiệp vụ.** Giữ request có side effect chỉ xuất hiện một lần trên wire.

**Yêu cầu chính xác.**

- Begin operationID idempotency phải ngăn duplicate wire send khi retry sau mất reply.
- Nội dung conflict trả typed error.
- capacity đầy phải reject trước TX.


<a id="swe-mcu-011"></a>
### SWE-MCU-011 — Tách nhận lệnh và hoàn tất truyền

**Mục đích nghiệp vụ.** Giúp timer và caller biết branch nào đã thật sự gửi.

**Yêu cầu chính xác.**

- Request source/timestamps phải gắn confirmed transport events.
- Command accepted khác perbranch TX complete.
- Partial dispatch phải được báo rõ và không thể undo request đã gửi.


<a id="swe-mcu-012"></a>
### SWE-MCU-012 — Chỉ công bố PDU ISO-TP hoàn chỉnh

**Mục đích nghiệp vụ.** Tránh trả bytes nhận dở thành UDS response hợp lệ.

**Yêu cầu chính xác.**

- CAN/ISO-TP reassembly chỉ ở MCU/kernel.
- Sequence/FC/link/reassembly errors tạo typed events, không partial fabricated success.

**Giới hạn và xử lý lỗi.**

- Chỉ PDU đã nhận trọn thành công mới phát DATA.


<a id="swe-mcu-013"></a>
### SWE-MCU-013 — Chia PDU thành các chunk API bất biến

**Mục đích nghiệp vụ.** Cho RemoteDiag nhận dữ liệu dài trong giới hạn mỗi record.

**Yêu cầu chính xác.**

- Whole PDU được chia thành chunks bất biến ≤256 byte, dùng exact64 byte header và offset/total/end semantics theo ICD. 4095 bytes tạo16chunks, chunk cuối255.


<a id="swe-mcu-014"></a>
### SWE-MCU-014 — Đọc lại cursor mà không mất dữ liệu

**Mục đích nghiệp vụ.** Cho caller retry một lần đọc khi chưa nhận được reply.

**Yêu cầu chính xác.**

- ReadChunk tại cursor chưa ACK không phá dữ liệu và trả một stable record.
- Retry không advance position hoặc retransmit diagnostic data.


<a id="swe-mcu-015"></a>
### SWE-MCU-015 — Giải phóng dữ liệu sau ACK đúng thứ tự

**Mục đích nghiệp vụ.** Tránh mất PDU chưa được caller giữ đủ.

**Yêu cầu chính xác.**

- Contiguous-prefix ACK phải idempotent, không ACK unseen/future records.

**Giới hạn và xử lý lỗi.**

- Chỉ giải phóng whole-PDU payload credit sau khi finalchunk được acknowledged.


<a id="swe-mcu-016"></a>
### SWE-MCU-016 — Phân biệt kết thúc stream và thành công ECU

**Mục đích nghiệp vụ.** Tránh generic transport tự quyết định kết quả UDS.

**Yêu cầu chính xác.**

- API NO_DATA, end_pdu, TERMINAL và transport failure phải phân biệt được.
- MCU không tự kết thúc physical/functional main context chỉ từ response SID/NRC.


<a id="swe-mcu-017"></a>
### SWE-MCU-017 — Giới hạn payload và metadata nhận

**Mục đích nghiệp vụ.** Ngăn tràn buffer hoặc ghi đè dữ liệu chưa được ACK.

**Yêu cầu chính xác.**

- Phải tuân64 KiB payload/32PDU/512DATA/32events và reserve terminal capacity.
- Capacity failure phải hiển thị.
- không ghi đè unACKed bytes hoặc giữ memory vô hạn.


<a id="swe-mcu-018"></a>
### SWE-MCU-018 — Giữ kết quả sau terminal trong thời hạn ngắn

**Mục đích nghiệp vụ.** Cho caller lấy nốt dữ liệu mà không giữ transfer mãi.

**Yêu cầu chính xác.**

- Phải stop RX tại absolute/fatal terminal, giữ existing records ≤5 s để drain và không kéo dài lifetime/PNpin.
- Auto-close giải phóng data và giữ tombstone hữu hạn.


<a id="swe-mcu-019"></a>
### SWE-MCU-019 — Phân biệt Close và Cancel

**Mục đích nghiệp vụ.** Giúp caller chọn dừng xử lý hay bỏ dữ liệu chưa đọc.

**Yêu cầu chính xác.**

- Close bỏ records caller chưa tiêu thụ và invalidates data handle.
- Cancel dừng execution nhưng giữ terminal stream ≤5 s cho owner nếu chưa explicit close.
- Cả hai ACK hữu hạn và không hứa undo ECU side effects.


<a id="swe-mcu-020"></a>
### SWE-MCU-020 — Chờ đường truyền yên trước khi tái sử dụng

**Mục đích nghiệp vụ.** Giảm nguy cơ response muộn bị gán cho request mới.

**Yêu cầu chính xác.**

- Reuse endpoint phải có transport quiescence và200 ms quiet.
- Drain tối đa 2 s.
- vượt thì channel FAULT, không reuse không an toàn.
- Phải nêu giới hạn late-wire ambiguity ngoài fixture guard.


<a id="swe-mcu-021"></a>
### SWE-MCU-021 — Tách thời gian giữ PN khỏi lưu result

**Mục đích nghiệp vụ.** Tránh việc caller đọc chậm giữ mạng quá lâu.

**Yêu cầu chính xác.**

- Network pin kết thúc sau RX/TX+guard ≤32 s, không đợi đọc retained API result cuối.
- ADA token expired/released không cho phép transfer mới.


<a id="swe-mcu-022"></a>
### SWE-MCU-022 — Giới hạn maintenance TesterPresent

**Mục đích nghiệp vụ.** Cho phép gửi maintenance đã chọn mà không tạo scheduler UDS thứ hai.

**Yêu cầu chính xác.**

- SendMaintenance chỉ nhận configured owner-session functional3E80 khi PN ready, với bus TX/rate hữu hạn.

**Giới hạn và xử lý lỗi.**

- Không reset main context, không tự receive collection, periodic scheduler hoặc P2 policy.


<a id="swe-mcu-023"></a>
### SWE-MCU-023 — Giữ API lỗi không gây tác động ngoài ý muốn

**Mục đích nghiệp vụ.** Tránh metadata lỗi biến thành request CAN hoặc NRC giả.

**Yêu cầu chính xác.**

- Malformed API/record/cursor, oversize hoặc security error không được gây partial side effects.
- Structured errors giữ origin và không tạo ECU NRC.


<a id="swe-mcu-024"></a>
### SWE-MCU-024 — Cung cấp trạng thái tài nguyên và log an toàn

**Mục đích nghiệp vụ.** Giúp tìm lỗi giữ tài nguyên mà không lộ credential hoặc token.

**Yêu cầu chính xác.**

- Phải có resource/network/transfer health counters và bounded redacted logs.
- Log được ghi opaque correlation IDs, không credential hoặc plaintext token material.


<a id="swe-mcu-025"></a>
### SWE-MCU-025 — Chỉ đổi profile khi không còn tài nguyên hoạt động

**Mục đích nghiệp vụ.** Giữ route và dữ liệu đang truyền được hiểu theo cùng cấu hình.

**Yêu cầu chính xác.**

- Chỉ đổi profile/route config khi inactive và không reservations/tokens/transfers/guards.
- config mới tăng revision.
- Restart tạo boot mới, không tự replay UDS.


<a id="swe-mcu-026"></a>
### SWE-MCU-026 — Tách fault injection khỏi API truyền UDS

**Mục đích nghiệp vụ.** Cho phép tái hiện lỗi trong fixture có giới hạn, không mở raw bus/board-control API.

**Yêu cầu chính xác.**

- Phải có fixture controls cho network startfail/linkdown, FC-CFfault, chunk client delay và restart tests.
- Không có public API rawCAN tùy ý hoặc board power command thật; fixture methods không đòi role/credential.


<a id="swe-mcu-027"></a>
### SWE-MCU-027 — Kiểm chứng bằng frame CAN thật trên vcan

**Mục đích nghiệp vụ.** Giữ kết quả integration phản ánh protocol đã chọn.

**Yêu cầu chính xác.**

- Reference simulator phải dùng actual vcan protocol frames và ECU responders riêng.
- không thay ISO-TP bằng mockbytes rồi báo integration Pass.

**Giới hạn và xử lý lỗi.**

- Thiếu feature gate phải NOT_READY/BLOCKED.


<a id="swe-mcu-028"></a>
### SWE-MCU-028 — Chỉ báo nguyên nhân kernel có bằng chứng

**Mục đích nghiệp vụ.** Tránh lỗi được phân loại chính xác giả tạo.

**Yêu cầu chính xác.**

- Kernel timers/cancel/errno behavior phải được kiểm chứng capability.
- không bịa precise ISO event hoặc success.

**Giới hạn và xử lý lỗi.**

- Nếu chưa có precise cause, trả generic INTERNAL_ERROR kèm safe errno detail.


<a id="swe-mcu-029"></a>
### SWE-MCU-029 — Đo tính khả thi của profile đã chọn

**Mục đích nghiệp vụ.** Giữ giới hạn tài nguyên và thời gian có thể đánh giá được.

**Yêu cầu chính xác.**

- Phải đạt selected control/retention/resource bounds dưới reference load đã khai báo.
- Feasibility thất bại cần profile/design review rõ ràng.
- không âm thầm bỏ constraint.


<a id="swe-mcu-030"></a>
### SWE-MCU-030 — Phân biệt các lớp thiếu dữ liệu

**Mục đích nghiệp vụ.** Giúp caller hiểu dữ liệu thiếu ở API, ISO-TP hay tập ECU functional.

**Yêu cầu chính xác.**

- Events/docs/tests phải phân biệt partial API delivery, incomplete ISO-TP PDU và partial functional response-set.


<details>
<summary>Truy vết nguồn yêu cầu và hồ sơ kiểm chứng hiện có</summary>

| Mã yêu cầu | Source/related requirement | Verification |
|---|---|---|
| [SWE-MCU-001](#swe-mcu-001) | User ownership;SYS-MCU-001 | MC-01/02 |
| [SWE-MCU-002](#swe-mcu-002) | SYS-MCU-001/007 | MC-01/10 |
| [SWE-MCU-003](#swe-mcu-003) | User sync;SYS-MCU-002/007 | MC-03/04 |
| [SWE-MCU-004](#swe-mcu-004) | SYS-MCU-007/008 | MC-10/11 |
| [SWE-MCU-005](#swe-mcu-005) | User PN;SYS-MCU-003 | MN-01..10 |
| [SWE-MCU-006](#swe-mcu-006) | SYS-MCU-003/004 | MC-05/06 |
| [SWE-MCU-007](#swe-mcu-007) | SYS-MCU-001/004 | V-MTR-08 |
| [SWE-MCU-008](#swe-mcu-008) | SYS-MCU-004 | V-MTR-02/04/06 |
| [SWE-MCU-009](#swe-mcu-009) | SYS-MCU-002/004/007 | MC-04/07 |
| [SWE-MCU-010](#swe-mcu-010) | SYS-MCU-004/007 | MC-05/08 |
| [SWE-MCU-011](#swe-mcu-011) | SYS-MCU-004/007 | V-MTR-07/MC-06 |
| [SWE-MCU-012](#swe-mcu-012) | SYS-MCU-004/005 | V-MTR-05/12/16 |
| [SWE-MCU-013](#swe-mcu-013) | SYS-MCU-005 | MC-07/09 |
| [SWE-MCU-014](#swe-mcu-014) | SYS-MCU-005/007 | MC-08/09 |
| [SWE-MCU-015](#swe-mcu-015) | SYS-MCU-005/007 | MC-07/09 |
| [SWE-MCU-016](#swe-mcu-016) | SYS-MCU-004/005 | MC-04/07 |
| [SWE-MCU-017](#swe-mcu-017) | SYS-MCU-005/007 | MC-07/12 |
| [SWE-MCU-018](#swe-mcu-018) | SYS-MCU-005/007 | MC-07/10 |
| [SWE-MCU-019](#swe-mcu-019) | SYS-MCU-006/007 | MC-03/10 |
| [SWE-MCU-020](#swe-mcu-020) | SYS-MCU-006 | V-MTR-14/MC-10 |
| [SWE-MCU-021](#swe-mcu-021) | SYS-MCU-003/006 | MN-10/11,MC-10 |
| [SWE-MCU-022](#swe-mcu-022) | ISO7.5.6;SYS-MCU-004 | V-MTR-17 |
| [SWE-MCU-023](#swe-mcu-023) | SYS-MCU-002/007/008 | MC-02/09/11 |
| [SWE-MCU-024](#swe-mcu-024) | SYS-MCU-007/008 | MC-11/12 |
| [SWE-MCU-025](#swe-mcu-025) | SYS-MCU-007/008 | MN-15,MC-10 |
| [SWE-MCU-026](#swe-mcu-026) | SYS-MCU-008 | MC-11/12 |
| [SWE-MCU-027](#swe-mcu-027) | SYS-MCU-001/004 | V-MTR-19/MC-01 |
| [SWE-MCU-028](#swe-mcu-028) | SYS-MCU-004/007 | V-MTR-12/19 |
| [SWE-MCU-029](#swe-mcu-029) | SYS-MCU-007 | MC-03/12 |
| [SWE-MCU-030](#swe-mcu-030) | User partial;SYS-MCU-005 | MC-07/09 |

</details>


## 6. Exceptional behavior and implementation constraints

- Pre-admission errors không phát request. Lỗi sau transmission không bảo đảm ECU chưa hành động; retained TX outcome/bytes phải nêu uncertainty. MCU không tự retry UDS.
- Stream rỗng trước mọi FF không phải ISO-TP CF timeout. Read timeout là NO_DATA, khác transferexpiry. MCU không tạo NRC cho ECU silence.
- Network fault revoke epoch và fail affected transfer dù lease còn hợp lệ. App result spool không giữ hardware PN hoạt động.
- Local bus fault không được âm thầm kéo down host interface không liên quan hoặc PowerMgr. Control unavailable phải có reason. systemd giữ process supervision; software stop khác abrupt power loss.
- Phải kiểm length/integer overflow trước allocation, dùng widened arithmetic cho offset+length. Returned records có memory ownership rõ; bytes bất biến tới ACK/Close. Không yêu cầu hoặc cho phép per-call thread creation vô hạn trong resource envelope. C++ containers/RAII/thread pool/eventloop là SWE.2/3 choices, không do SRS này ấn định.
- Phải test synchronous cancel responsiveness khi read/TX/kernel close bị block. Cancellation accepted khác safe channel reuse. Native API không interrupt đáng tin phải dùng quarantine/reset/supervision để giữ bounded resources và explicit error.
- Same-host monotonic/localIPC reference binding không dùng nguyên trạng cho MCU phần cứng có clock riêng; physical MCU link cần framing/clock/security profile riêng.

## 7. Traceability and readiness

[SYS-MCU addendum](../sys2/mcu-communication-addendum.md) cấp system parents. [ICD](mcu-interface-contract.md), SWE-MNET-001..024 và SWE-MTR-001..020 triển khai chi tiết SRS, không là các lựa chọn cạnh tranh. DP-008/012/014 đã specified ở mức MCU-SIM-1 engineering draft. DP-009 chỉ đóng MCU API bounds ở đây; ADA/Remote timer policy còn riêng. Multiindependentcaller DP-015 vẫn deferred.

Draft đầy đủ nghĩa là business/API/error/limit/scenario choices đã viết và peer review. Chưa chứng minh kernel feasibility, physical conformance, implementation tests, whole SYS.3 baseline hoặc user approval từng default. SWE.2 có thể phân bổ modules/IDL/binding/threads/storage cho MCU slice; phải chạy capability gates trước khi accept code theo profile.

## Implementation checkpoint — Diagnostic V1 2026-12-18

User đã giao implement ba service MCU/RemoteDiag/ADA và tester độc lập. [V1 design](../swe3/diagnostic-v1-design.md) lưu selected engineering policy/allocation; [verification hiện hành](../verification/ipc-correction-verification.md) ghi kết quả sau user review và [run guide](../../sourceCode/diagnostic.md) để đọc/chạy code. Các mô tả NOT_RUN hoặc chưa-backend ở checkpoint cũ phía trên là lịch sử tại thời điểm viết, không thay current status.

Coverage chỉ áp SIMCAN-USERSPACE-V1 và selected operations; không tự Verified toàn SWE.1 hoặc user-accept các DP. Kernel MCU-SIM-1 backend và local Diagnostic vẫn chưa implement; expiry/soak/quota/replay còn PARTIAL theo verification. Yêu cầu gốc và ID được giữ nguyên.

## Implementation supplement — V2

User yêu cầu hoàn thiện tiếp V1. [V2 design](../swe3/diagnostic-v2-design.md), [allocation/evidence map](../verification/diagnostic-v2-trace.md) và [current verification](../verification/diagnostic-v2-verification.md) giữ trạng thái mới. Local Diagnostic và kernel backend đã có implementation; runtime kernel acceptance vẫn phụ thuộc host có AF_CAN. Checkpoint/V1 NOT_IMPLEMENTED/NOT_RUN cũ là lịch sử theo version, không sửa requirement IDs hoặc tự đổi accepted baseline.
