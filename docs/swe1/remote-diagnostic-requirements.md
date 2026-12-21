# Software Requirements Specification — RemoteDiag Service

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

Current implementation/evidence update2026-12-19: published `a6c1095` có native typed Interface/Proxy/Stub, local server và kernel backend code. [Current design](../swe3/diagnostic-design.md), [requirement/code/case trace](../verification/ipc-correction-trace.md), [fresh reports](../verification/ipc-correction-verification.md) và [SYS.3 allocation](../sys3/implementation-allocation.md) là entry hiện hành. V1/V2/draft paragraphs dưới giữ lịch sử tại mốc viết; generic RPC/SQLite/V1 source không còn current implementation. Kernel actualwire/UbuntuBBB/full-SRS acceptance còn BLOCKED/deferred, không tự Verified từ existing software PASS.

## Vai trò của tài liệu

RemoteDiag chuyển diagnostic giữa ADA và backend local hoặc MCU. Nó giữ các budget chờ, kiểm tra record API và ghép chunks để trả đủ hoặc báo dữ liệu chưa đầy đủ.

ADA quyết định nghiệp vụ và kiểm tra nội dung UDS; MCU xác định ECU nguồn và ghép ISO-TP; RemoteDiag ghép dữ liệu API mà MCU đã chia.

**Thuật ngữ cần biết.**

- **PDU:** một bản tin UDS hoàn chỉnh.
- **Chunk:** phần dữ liệu API của một PDU đã ghép xong ở MCU; khác frame ISO-TP.
- **Budget/deadline:** khoảng thời gian cho phép và mốc cuối tuyệt đối của một lần chờ.
- **Partial:** chỉ có một phần bytes hoặc một phần tập response; luôn báo rõ loại thiếu.

*Biên tập cách trình bày ngày 2026-12-06. Đọc [quy ước trình bày spec](reading-guide.md); các ID, giới hạn và trạng thái Proposed/deferred vẫn giữ phạm vi đã ghi.*

Document: SRS-RD-001. Version:1.0 engineering draft. Ngày:2026-11-22. Owner: `remotediag-service` (tên process cũ remote-diagnostic-service đã thay). Tổng hợp user-reviewed scope và MCU contract; current implementation ở link đầu tài liệu, chưa whole-system baseline. Đây là standalone SWE.1 artifact từng thiếu trong package đã push.

## 1. Purpose, sources and precedence

RemoteDiag chuyển ADA execution request tới Diagnostic local hoặc MCU external transport bằng synchronous calls. Nó dùng routing/timer configuration caller cấp và ghép MCU API messages. Phạm vi này không là durable cloud-job service cũ hoặc engine nghiệp vụ UDS client/server.

Nguồn: [diagnostic proposal](../proposals/diagnostic/architecture.md) đã chốt local path, ADA sở hữu configuration, chain đồng bộ, MCU wire matching và Remote chunk assembly/timeout; [ADA SWE.1](ada-requirements.md), [MCU ICD](mcu-interface-contract.md), [Diagnostic SRS](diagnostic-requirements.md). Parents ở [SYS-RD addendum](../sys2/remote-diagnostic-addendum.md). Proposal cũ gán route-policy hoặc chỉ complete-PDU forwarding cho Remote là lịch sử; contract này tổng hợp các clarification về sau.

Chưa chọn generic multi-caller/Ethernet/thread model mới; DP-015 vẫn deferred. UDS reference ISO14229-1:2013 áp ở ADA/server interpretation. RemoteDiag không claim kiểm UDS semantics thay ADA.

## 2. Responsibility boundary

| Owner | Responsibility |
|---|---|
| ADA |Validate request/response, resolve ECU/network/session/operation policy, acquire/renew/release MCU PN, choose timer configuration and functional completion rules, return final tester result |
| RemoteDiag |Validate execution/API envelope, select supplied route, pack MCU calls, run configured waits, check chunk integrity, assemble response bytes, return complete/partial/error information |
| Local Diagnostic |Current ECU UDS server business, including supported DID/DTC/dynamic definition profile |
| MCU |PN resource state; CAN/ISO-TP; wire source matching; complete-PDU delivery through bounded API chunks |

RemoteDiag được kiểm route đã cấp có thuộc backend capability hiện tại không. Không tự resolve ECU/network business mapping bằng bảng độc lập khác, thay target ngầm, vào extended session, lập lịch TesterPresent, release PN của ADA hoặc tự retry ECU request.

## 3. Semantic input/output

### 3.1 ADA input

Execution envelope gồm native caller-session/request identity; route LOCAL hoặc EXTERNAL cho physical, hoặc các local/external branch directives do ADA resolve rõ cho supported mixed functional plan; logical target/group/source constraints; profile/config revision được giữ cố định; raw UDS request; addressing; channel/branch config và delegated PN tokens cho external; timer profile/caller deadline; receive directive và result capacity.

Đây là execution configuration ADA suy ra, không bắt tester cung cấp thêm CAN/PN fields. Branch details theo [MCU ICD](mcu-interface-contract.md); local route bỏ CAN fields không liên quan. Unknown/inconsistent config phải fail trước dispatch. Native session phải lấy từ binding Context, không nhận caller identity do DTO tự khai; không role/credential check.

### 3.2 Synchronous result to ADA

Result giữ request identity và complete response entries có backend source identity, raw UDS bytes, original receive context cùng typed route/transport/API errors nếu có. Assembly chưa đủ phải là partial-data entry riêng, có source, response identity, expected total nếu biết, received length/prefix và timeout/failure cause. Không gọi partial bytes là complete valid UDS response.

Một subset của complete functional responder PDUs khác prefix của PDU chưa đủ. ADA diễn giải raw response và áp success/negative/first-positive/collection policy. Remote transport OK không chứng minh UDS positive. Không thêm tester lifecycle/progress, callback stream, durable job store hoặc app result ACK. Với mixed functional plan, Remote chỉ dispatch các branch được cấp và giữ branch results/errors; không tự tìm member hoặc chọn completion policy. Branch khác đã dispatch rồi xảy ra lỗi phải báo partial-dispatch; không báo rollback hoặc chưa ECU nào hành động.

Exact ADA–Remote signatures/continuation là SWE.2 interface gate DP-009. Phải giữ synchronous semantics và cho ADA validate intermediate NRC78 rồi tiếp tục existing receive context mà không retransmit main request. Không giải bằng cách để Remote parse NRC hoặc tạo tester API bất đồng bộ.

## 4. Requirements and planned scenarios


<a id="swe-rd-001"></a>
### SWE-RD-001 — Chỉ nhận cấu hình thực thi hợp lệ từ ADA

**Mục đích nghiệp vụ.** Tránh gửi diagnostic ra sai đường hoặc ngoài quyền đã cấp.

**Yêu cầu chính xác.**

- RemoteDiag chỉ nhận ADA invocation có quyền và execution envelope/configuration hợp lệ.
- Route, channel, revision hoặc bounds thiếu/sai phải bị từ chối trước mọi downstream send.


<a id="swe-rd-002"></a>
### SWE-RD-002 — Dùng quyết định route của ADA

**Mục đích nghiệp vụ.** Giữ một nơi duy nhất quyết định ECU và chính sách diagnostic.

**Yêu cầu chính xác.**

- RemoteDiag phải dùng LOCAL/EXTERNAL target/configuration do ADA resolve.

**Giới hạn và xử lý lỗi.**

- Không tự quyết business routing hoặc âm thầm thay channel, ECU hay session.


<a id="swe-rd-003"></a>
### SWE-RD-003 — Chuyển yêu cầu tới Diagnostic nội bộ

**Mục đích nghiệp vụ.** Giữ luồng local độc lập với phần mạng CAN.

**Yêu cầu chính xác.**

- LOCAL phải chuyển raw request qua synchronous API của Diagnostic local và trả response/source.

**Giới hạn và xử lý lỗi.**

- Không thực hiện MCU PN/CAN operation.


<a id="swe-rd-004"></a>
### SWE-RD-004 — Đóng gói yêu cầu MCU theo cấu hình đã nhận

**Mục đích nghiệp vụ.** Đảm bảo MCU nhận đủ thông tin đường truyền mà ADA đã chọn.

**Yêu cầu chính xác.**

- EXTERNAL phải encode MCU Begin configuration từ target/group, bus branches, addressing, PN delegation và profile đã giữ cố định.
- Backend capability không hỗ trợ phải thất bại trước TX.


<a id="swe-rd-005"></a>
### SWE-RD-005 — Giữ nguyên thông tin ECU nguồn của MCU

**Mục đích nghiệp vụ.** Tránh tạo hai cơ chế matching không thống nhất.

**Yêu cầu chính xác.**

- Phải giữ MCU-provided source/matching metadata và gắn API result với current caller/context.

**Giới hạn và xử lý lỗi.**

- Không triển khai thêm một hệ thống UDS request-ID correlation trên wire.


<a id="swe-rd-006"></a>
### SWE-RD-006 — Tách các loại thời hạn chờ

**Mục đích nghiệp vụ.** Giúp timeout ở từng lớp phản ánh đúng nguyên nhân.

**Yêu cầu chính xác.**

- Phải tách ADA–Remote call budget, Remote–MCU operation budget và ISO-TP/UDS timers.
- Các lần chờ dùng monotonic time theo timer contract đã chọn.


<a id="swe-rd-007"></a>
### SWE-RD-007 — Lấy mốc thời gian từ truyền thực tế

**Mục đích nghiệp vụ.** Tránh tính thời gian ECU chờ từ lúc mới nhận lệnh IPC.

**Yêu cầu chính xác.**

- Khi timer profile yêu cầu, phải dùng confirmed TX/backend timestamps thay vì IPC acceptance.
- Giữ dispatch outcome và uncertainty riêng cho từng branch.


<a id="swe-rd-008"></a>
### SWE-RD-008 — Chặn cuộc gọi vượt budget bên ngoài

**Mục đích nghiệp vụ.** Giúp RemoteDiag trả kết quả trong thời hạn ADA đang chờ.

**Yêu cầu chính xác.**

- Begin, Read và control deadlines phải bị chặn bởi remaining MCU/caller budgets, có phần dự trữ cleanup/return hữu hạn.

**Giới hạn và xử lý lỗi.**

- Không bắt đầu long blocking read mới khi outer time budget đã hết.


<a id="swe-rd-009"></a>
### SWE-RD-009 — Kiểm tra record MCU trước khi giữ dữ liệu

**Mục đích nghiệp vụ.** Tránh lỗi metadata gây ghép sai hoặc cấp phát quá mức.

**Yêu cầu chính xác.**

- Trước copy/allocation phải kiểm tra major, type, length, boot, handle, sequence, source, offset, total và end invariants của MCU record.
- Metadata sai là transport/API integrity error, không tạo ECU NRC giả.


<a id="swe-rd-010"></a>
### SWE-RD-010 — Ghép API chunks thành response đầy đủ

**Mục đích nghiệp vụ.** Cho phép nhận PDU dài mà không nhầm với việc ghép ISO-TP.

**Yêu cầu chính xác.**

- Phải ghép ordered API chunks theo MCU response identity/source, tối đa 4095 bytes mỗi PDU.
- API assembly khác MCU ISO-TP reassembly.
- Đọc lại identical cursor không được append bytes trùng.


<a id="swe-rd-011"></a>
### SWE-RD-011 — Xác nhận chunk sau khi đã giữ an toàn

**Mục đích nghiệp vụ.** Tránh MCU giải phóng dữ liệu mà RemoteDiag chưa giữ được.

**Yêu cầu chính xác.**

- Chỉ advance ACK sau khi chunk bytes/event context đã được nhận an toàn vào bounded result state của Remote.
- Được retry thao tác ACK/cursor an toàn, không gửi lại UDS.


<a id="swe-rd-012"></a>
### SWE-RD-012 — Trả phần dữ liệu đã nhận khi ghép hết hạn

**Mục đích nghiệp vụ.** Cho ADA biết kết quả chưa đầy đủ mà không tạo response thành công giả.

**Yêu cầu chính xác.**

- Nếu response-assembly deadline tới trước completion, phải trả received prefix là incomplete kèm timeout và expected/received lengths nếu biết.

**Giới hạn và xử lý lỗi.**

- Không trả prefix như complete UDS response hoặc điền zeros vào bytes thiếu.


<a id="swe-rd-013"></a>
### SWE-RD-013 — Phân biệt ba dạng dữ liệu chưa đầy đủ

**Mục đích nghiệp vụ.** Giúp ADA và tester hiểu đúng lớp gây thiếu kết quả.

**Yêu cầu chính xác.**

- Phải phân biệt partial API bytes, MCU ISO-TP reassembly failure có thể không có bytes, và partial functional response collection.

**Giới hạn và xử lý lỗi.**

- Không có response ECU không tự là NRC hoặc bằng chứng chắc chắn một record bị mất.


<a id="swe-rd-014"></a>
### SWE-RD-014 — Để ADA kiểm tra nội dung UDS

**Mục đích nghiệp vụ.** Giữ RemoteDiag là cầu nối, không tạo thêm chính sách diagnostic.

**Yêu cầu chính xác.**

- Complete UDS bytes phải được giữ nguyên cho ADA validation, kể cả wrong-DID response hoặc NRC78.

**Giới hạn và xử lý lỗi.**

- Không tự phân loại positive/NRC/final hay đổi P2* theo payload.


<a id="swe-rd-015"></a>
### SWE-RD-015 — Phân biệt kết quả đọc và thành công diagnostic

**Mục đích nghiệp vụ.** Tránh coi dấu kết thúc dữ liệu là ECU đã thực hiện thành công.

**Yêu cầu chính xác.**

- NO_DATA là bounded read outcome.
- END_PDU đánh dấu một PDU.
- TERMINAL/END_OF_STREAM là backend resource events theo MCU ICD.

**Giới hạn và xử lý lỗi.**

- Không trạng thái nào riêng lẻ chứng minh ECU diagnostic success.


<a id="swe-rd-016"></a>
### SWE-RD-016 — Giữ riêng lỗi hạ tầng và lỗi ECU

**Mục đích nghiệp vụ.** Giúp ADA phản hồi đúng nguồn gây lỗi.

**Yêu cầu chính xác.**

- Lỗi MCU, kernel, network và local backend phải có origin/cause riêng khi báo ADA.

**Giới hạn và xử lý lỗi.**

- Không tạo7F SID NRC cho transport hoặc storage fault.


<a id="swe-rd-017"></a>
### SWE-RD-017 — Không tự truyền lại request có side effect

**Mục đích nghiệp vụ.** Tránh ECU thực hiện cùng thao tác hai lần sau mất reply.

**Yêu cầu chính xác.**

- Không tự reissue main UDS sau response timeout, mất Begin reply hoặc backend restart.

**Giới hạn và xử lý lỗi.**

- Chỉ dùng stable MCU operation identity, query hoặc retry-same-Begin contract để đối chiếu reply.


<a id="swe-rd-018"></a>
### SWE-RD-018 — Giải phóng MCU context trong giới hạn thời gian

**Mục đích nghiệp vụ.** Giữ tài nguyên hữu hạn mà không trì hoãn kết quả ADA vô thời hạn.

**Yêu cầu chính xác.**

- Phải kết thúc MCU context bằng Close/Cancel hữu hạn và tuân guard/reuse semantics.
- Cleanup không được chặn ADA return vô hạn.
- uncertainty phải báo rõ và có backend lifetime bound.

**Giới hạn và xử lý lỗi.**

- Chỉ Close sau khi đã copy bytes cần giữ.


<a id="swe-rd-019"></a>
### SWE-RD-019 — Giữ ADA là nơi điều phối PN và session

**Mục đích nghiệp vụ.** Tránh RemoteDiag tự mở mạng hoặc tạo lưu lượng maintenance ngoài yêu cầu.

**Yêu cầu chính xác.**

- Không acquire/renew/release PN do ADA sở hữu, đổi session hoặc tự phát maintenance nếu ADA chưa yêu cầu.
- Vẫn hỗ trợ chuyển request10/3E thông thường theo cấu hình đã cấp.
- không tự lập lịch chúng.


<a id="swe-rd-020"></a>
### SWE-RD-020 — Loại bỏ dữ liệu của MCU context cũ

**Mục đích nghiệp vụ.** Tránh trộn bytes của lần truyền trước vào lần truyền mới.

**Yêu cầu chính xác.**

- Khi MCU boot/profile/context mất hiệu lực, phải từ chối stale chunks/handles, chỉ giữ result/prefix đã biết an toàn và báo interruption.

**Giới hạn và xử lý lỗi.**

- Không ghép old bytes với new transfer.


<a id="swe-rd-021"></a>
### SWE-RD-021 — Giới hạn bộ nhớ ghép và trả kết quả

**Mục đích nghiệp vụ.** Ngăn response lớn hoặc nhiều dữ liệu làm tăng bộ nhớ vô hạn.

**Yêu cầu chính xác.**

- Assembly/result buffers, descriptors và caller limits phải hữu hạn.
- không cắt ngầm hoặc allocation vô hạn.

**Giới hạn và xử lý lỗi.**

- Khi hết result capacity phải trả platform failure/incomplete rõ ràng.


<a id="swe-rd-022"></a>
### SWE-RD-022 — Giữ phạm vi một caller ADA cho bản đầu

**Mục đích nghiệp vụ.** Tránh thêm concurrency chưa được user lựa chọn.

**Yêu cầu chính xác.**

- Slice hiện tại hỗ trợ một ADA execution context mỗi lúc.

**Giới hạn và xử lý lỗi.**

- Không yêu cầu generic multiclient/Ethernet concurrency và không ấn định thread để đáp ứng spec này.


<a id="swe-rd-023"></a>
### SWE-RD-023 — Ghi log đủ điều tra mà không lộ quyền

**Mục đích nghiệp vụ.** Cho phép phân tích lỗi truyền mà vẫn bảo vệ credential và lease.

**Yêu cầu chính xác.**

- Không ghi credential hoặc lease secrets vào log.
- không thêm public progress API bắt buộc.

**Giới hạn và xử lý lỗi.**

- Chỉ ghi request/transfer/source/error/timer metadata trong giới hạn.


<a id="swe-rd-024"></a>
### SWE-RD-024 — Giữ contract theo phiên bản trong suốt lần truyền

**Mục đích nghiệp vụ.** Tránh dữ liệu đang ghép bị hiểu lại theo profile mới.

**Yêu cầu chính xác.**

- Source/field definitions và failure behavior phải khớp MCU/local Diagnostic contracts có phiên bản.
- Profile change không được âm thầm diễn giải lại active response buffer hoặc làm retransmit.


<details>
<summary>Truy vết nguồn yêu cầu và hồ sơ kiểm chứng hiện có</summary>

| Mã yêu cầu | Source / parent | Verification intent |
|---|---|---|
| [SWE-RD-001](#swe-rd-001) | User/API safety;SYS-RD-001 | VRD-01 |
| [SWE-RD-002](#swe-rd-002) | User ownership;SYS-RD-001 | VRD-01/02 |
| [SWE-RD-003](#swe-rd-003) | User local agreement;SYS-RD-002 | VRD-02 |
| [SWE-RD-004](#swe-rd-004) | User external route;SYS-RD-003 | VRD-03 |
| [SWE-RD-005](#swe-rd-005) | User MCU matching;SYS-RD-003 | VRD-03/04 |
| [SWE-RD-006](#swe-rd-006) | User timer agreement;SYS-RD-004 | VRD-05 |
| [SWE-RD-007](#swe-rd-007) | MCU ICD;SYS-RD-004 | VRD-05/06 |
| [SWE-RD-008](#swe-rd-008) | User sync;MCU ICD;SYS-RD-004 | VRD-05/10 |
| [SWE-RD-009](#swe-rd-009) | MCU ICD;SYS-RD-005 | VRD-07 |
| [SWE-RD-010](#swe-rd-010) | User chunk agreement;SYS-RD-005 | VRD-08 |
| [SWE-RD-011](#swe-rd-011) | MCU ICD;SYS-RD-005 | VRD-08 |
| [SWE-RD-012](#swe-rd-012) | User partial agreement;SYS-RD-005 | VRD-09 |
| [SWE-RD-013](#swe-rd-013) | User/MCU ICD;SYS-RD-005 | VRD-04/09 |
| [SWE-RD-014](#swe-rd-014) | User ADA validation;SYS-RD-001/005 | VRD-04 |
| [SWE-RD-015](#swe-rd-015) | MCU ICD;SYS-RD-005 | VRD-08/09 |
| [SWE-RD-016](#swe-rd-016) | User error agreement;SYS-RD-006 | VRD-06/09 |
| [SWE-RD-017](#swe-rd-017) | User retry limit;MCU ICD;SYS-RD-006 | VRD-06/10 |
| [SWE-RD-018](#swe-rd-018) | MCU ICD;SYS-RD-006 | VRD-10 |
| [SWE-RD-019](#swe-rd-019) | User owner agreement;SYS-RD-001 | VRD-11 |
| [SWE-RD-020](#swe-rd-020) | MCU ICD;SYS-RD-006 | VRD-10 |
| [SWE-RD-021](#swe-rd-021) | SYS-RD-007 | VRD-07/12 |
| [SWE-RD-022](#swe-rd-022) | User deferred concern;SYS-RD-007 | VRD-12 |
| [SWE-RD-023](#swe-rd-023) | System security intent;SYS-RD-007 | VRD-11/12 |
| [SWE-RD-024](#swe-rd-024) | SYS-RD-001/007 | VRD-07/10 |

</details>


## 5. Buffer and timeout contracts

Receiver limits theo MCU-SIM-1: PDU1..4095 bytes; API DATA ≤256 bytes; tối đa 8 configured source ECUs trong external plan. Remote result/assembly phải có finite limit trước code; tham chiếu64 KiB payload/32complete PDUs, tách khỏi MCU credit. Binding không trả được một envelope thì SWE.2 phải chọn smaller receive batch/result limit rõ hoặc compatible binding; không vượt encoded-message bound hoặc truncate ngầm. First binding phải biểu diễn được physical response4095 bytes.

Hai budget agreements giữ riêng. Outer ADA deadline gồm execution segments ADA chọn; Remote–MCU Begin/Read/control theo ICD: Begin ≤5 s, Readwait ≤1 s, Close/Cancel ≤100 ms và overhead reserve. Read hết hạn chưa tự là UDS timeout; Remote dùng overall/assembly timer contract đã chọn. Ceiling30 s của MCU là resource lifetime, không bắt ADA chờ30 s.

Tới configured assembly timeout khi chunk/PDU chưa đủ, chỉ giữ verified prefix đã copy, báo timeout và bắt đầu bounded cancel/close phù hợp. Chunk tới thêm không tự renew response timer, trừ timer type khai riêng inter-chunk timer. Không để timer trùng cạnh tranh quyết định outcome. Initial/pending/inter-chunk/functional timing và continuation còn DP-009/005; các policy này chưa được coi hoàn tất để implement.

## 6. Selected verification cases

Mọi scenario NOT RUN. Component verification có thể dùng fixture API endpoints; CAN/ISO-TP integration phải dùng actual vcan traffic và ECU simulators riêng.

| Case | Input / action | Expected observation |
|---|---|---|
| VRD-01 |External request missing channel/profile; caller tries override unrelated target |Reject before MCU send; no guessed mapping or ADA policy substitution |
| VRD-02 |LOCAL22F190; local positive/NRC/platform error variants |Only local Diagnostic called; no MCU/network frames; original bytes/error origin returned |
| VRD-03 |A onCAN_1 and C onCAN_2 use same CAN response ID7E8 in configured cases; also an ADA-resolved functional plan including CURRENT_TCU and externalA |MCU invocation selects correct bus/source; mixed plan invokes local once plus only specified external branches; source/branch errors preserved without new policy |
| VRD-04 |Functional raw responses B then A, including7F2278 and wrong echoed DID |No source reorder/collapse or Remote semantic success/negative classification; ADA receives raw data |
| VRD-05 |MCU admits command then delays TX; separate short/long ADA-provided timer configurations |Wait follows chosen start marker and budget, not one hardcoded timer; wait never overrides earlier caller deadline |
| VRD-06 |Drop Begin reply after actual transmit; lose final ECU response; inject MCU transport error |Same operation queried/reconciled, no second request; timeout/error distinct from ECU NRC |
| VRD-07 |Corrupt record total/offset/end/boot/source/length; caller result buffer limit |No invalid write/allocation or silent truncate; integrity/resource failure to ADA |
| VRD-08 |Complete4095PDU delivered as15x256+255; lose one read/ACK reply and retry |Exact4095 reconstruction, no duplicate bytes, ACK only accepted prefix, END_PDU not whole collection end |
| VRD-09 |Timeout after two256byte API chunks of known4095PDU; separately MCU fails before complete ISO-TP; separately one functional responder silent |First case512verified bytes+timeout/incomplete (notsuccess); second typed error/no invented bytes; third ADA policy decides collection outcome |
| VRD-10 |Caller deadline/cancel/MCU restart while pending; late old cursor/context; Close reply lost |Bounded return/cleanup, no auto replay, no old/new byte merge, guard/retention follow ICD |
| VRD-11 |No session/network/maintenance directive; authorized ordinary1003/3E request in separate fixture |No spontaneous side effect; explicit request forwarded; ADA PN lease not released by Remote |
| VRD-12 |Burst invocation while one active context, slow MCU and near buffer limit |Bounded admission/resource behavior, no promise of generic multithread fairness, no secret logs/leaks |

## 7. Traceability and deferred gates

| Parent | Software allocation |
|---|---|
| SYS-RD-001 |SWE-RD-001/002/014/019/024 |
| SYS-RD-002 |SWE-RD-003 |
| SYS-RD-003 |SWE-RD-004/005 |
| SYS-RD-004 |SWE-RD-006..008 |
| SYS-RD-005 |SWE-RD-009..015 |
| SYS-RD-006 |SWE-RD-016..018/020 |
| SYS-RD-007 |SWE-RD-021..024 |

[DP register](../proposals/diagnostic/open-points.md) giữ functional preparation/completion từng operation, ADA request/session scheduling, pending continuation/timer ownership và late-wire limits. MCU API chunk format/credits đã cụ thể, nhưng chưa đóng hết ADA–Remote policy. DP-015 multiclient còn user-deferred, chưa chọn thread model. SRS này không phục hồi old durable cloud-job ownership. File này bổ sung standalone artifact còn thiếu; runtime/profile feasibility chưa đo và global diagnostic reconciliation vẫn riêng.

Kết quả peer review trước: đã sửa wording single-route để giữ ADA-resolved mixed local/external functional branches trong scope. Chưa thấy mandatory contract mismatch khác với MCU ICD ở phạm vi đó; chưa chạy software tests.

## Implementation checkpoint — Diagnostic V1 2026-12-18

User đã giao implement ba service MCU/RemoteDiag/ADA và tester độc lập. [V1 design](../swe3/diagnostic-v1-design.md) lưu selected engineering policy/allocation; [verification hiện hành](../verification/ipc-correction-verification.md) ghi kết quả sau user review và [run guide](../../sourceCode/diagnostic.md) để đọc/chạy code. Các mô tả NOT_RUN hoặc chưa-backend ở checkpoint cũ phía trên là lịch sử tại thời điểm viết, không thay current status.

Coverage chỉ áp SIMCAN-USERSPACE-V1 và selected operations; không tự Verified toàn SWE.1 hoặc user-accept các DP. Kernel MCU-SIM-1 backend và local Diagnostic vẫn chưa implement; expiry/soak/quota/replay còn PARTIAL theo verification. Yêu cầu gốc và ID được giữ nguyên.

## Implementation supplement — V2

User yêu cầu hoàn thiện tiếp V1. [V2 design](../swe3/diagnostic-v2-design.md), [allocation/evidence map](../verification/diagnostic-v2-trace.md) và [current verification](../verification/diagnostic-v2-verification.md) giữ trạng thái mới. Local Diagnostic và kernel backend đã có implementation; runtime kernel acceptance vẫn phụ thuộc host có AF_CAN. Checkpoint/V1 NOT_IMPLEMENTED/NOT_RUN cũ là lịch sử theo version, không sửa requirement IDs hoặc tự đổi accepted baseline.
