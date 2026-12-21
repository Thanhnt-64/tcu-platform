# SWE.1 — Local Diagnostic server v0.1

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

Current implementation/evidence update2026-12-19: published `a6c1095` có native typed Interface/Proxy/Stub, local server và kernel backend code. [Current design](../swe3/diagnostic-design.md), [requirement/code/case trace](../verification/ipc-correction-trace.md), [fresh reports](../verification/ipc-correction-verification.md) và [SYS.3 allocation](../sys3/implementation-allocation.md) là entry hiện hành. V1/V2/draft paragraphs dưới giữ lịch sử tại mốc viết; generic RPC/SQLite/V1 source không còn current implementation. Kernel actualwire/UbuntuBBB/full-SRS acceptance còn BLOCKED/deferred, không tự Verified từ existing software PASS.

## Vai trò của tài liệu

Diagnostic là UDS server cho chính TCU giả lập. Nó đọc dữ liệu DID, quản lý định nghĩa dynamic DID và cung cấp các truy vấn DTC trong profile đã chọn.

RemoteDiag chuyển local request; Diagnostic tự kiểm tra request và tạo UDS response. Fixture API có đường riêng để cấp dữ liệu lỗi giả lập.

**Thuật ngữ cần biết.**

- **DID:** mã định danh một dữ liệu có thể đọc bằng service 0x22.
- **DTC:** mã lỗi và trạng thái được lưu trong kho diagnostic.
- **Dynamic DID:** DID do tester định nghĩa bằng các vùng dữ liệu nguồn; định nghĩa này chỉ tồn tại trong RAM.
- **NRC/SPRMIB:** mã phản hồi âm / cờ yêu cầu không gửi positive response; các quy tắc chi tiết theo từng service ở dưới.

*Biên tập cách trình bày ngày 2026-12-06. Đọc [quy ước trình bày spec](reading-guide.md); các ID, giới hạn và trạng thái Proposed/deferred vẫn giữ phạm vi đã ghi.*

Ngày:2026-11-22. Trạng thái: engineering draft đầy đủ để review, chưa implementation evidence hoặc user-approved normative baseline. User ủy quyền định nghĩa fixture và chọn server22/19(01,02,03)/2C ban đầu. Values/limits cụ thể thuộc educational profile `LOCAL-DIAG-1`, không phải ISO bắt buộc. Reference ISO14229-1:2013; [catalog/golden vectors](diagnostic-data-catalog.md), [reference notes](../references/iso14229-1-2013-review.md), [proposal](../proposals/diagnostic/architecture.md).

Luồng nghiệp vụ: [PlantUML](diagrams/local-diagnostic.puml), mô tả hành vi quan sát được; không phải class/thread design SWE.2.

## 1. Boundary and source allocation

Diagnostic là UDS server cho CURRENT_TCU do RemoteDiag gọi, không quản lý external CAN/ISO-TP hoặc partial network. ADA kiểm tester-facing requests/responses; Diagnostic tự kiểm protocol input và local catalog/rules trước mutation.

Nguồn: A-LOCAL/A-IN/A-RESULT trong [ADA spec](ada-requirements.md), quyết định local scope22/11 và intent STK-011/012. Allocation mới khác nghĩa tester-execution/job ở SYS-DIAG cũ. [Scope impact](#scope-impact) ghi thay đổi; không gán SYS-DIAG-001..012 làm direct parents cho mọi local requirement. [SYS-LD addendum](../sys2/local-diagnostic-addendum.md) cấp local parents. Cross-package ADA/RemoteDiag/MCU reconciliation còn DP-013, không phải thiếu parent của local server.

## 2. Selected profile

- SIDs hỗ trợ:22,19,2C. Service19 có01/02/03;2C có01/03. Các SID khác kể cả10/11/27/3E chưa hỗ trợ trong local profile đầu; không xóa chúng khỏi future roadmap hoặc external responder profile.
- Chỉ default session; chưa có extended-session switch/security unlock. DIDs/DTC/2C đã chọn không đòi prerequisite session/security chưa hỗ trợ. Không cần S3/TesterPresent engine để duy trì default session.
- Bốn static DIDs F190/F189/0100/0101 và bốn dynamic slots F300..F303. Fixture phải theo catalog values và exact encoding đã định nghĩa.
- Request PDU ≤64 bytes, positive response PDU ≤128 bytes theo local buffer. Service22 tối đa 4 DID occurrences, tính cả duplicate. Mỗi dynamic DID ≤32 bytes và8 source ranges, chỉ static sources. Không pagination hoặc positive response bị cắt.
- HandleRequest nhận native caller-session/request context, target CURRENT_TCU, original addressing PHYSICAL/FUNCTIONAL và raw PDU. Trả original context/source với complete response PDU hoặc response-suppressed disposition rõ. Suppression là routing outcome nội bộ; không phải public lifecycle/progress hoặc ECU response giả. Chưa chọn transport binding/IDL.
- Handler đồng bộ trả complete local result trong local-call deadline đã cấu hình. Processing target đề xuất ≤100 ms sau valid admission với healthy initialized store và một active handler. Underlying call failure trả typed platform/backend error, không NRC giả hoặc empty-success. Platform map qua error contract hiện có, không tự replay.

## 3. Requirements and verification

Mỗi mục có ID dưới đây là một software requirement của profile đã chọn. Procedures là kế hoạch; chưa product test nào Pass.


<a id="swe-diag-001"></a>
### SWE-DIAG-001 — Nhận diagnostic nội bộ đúng đích

**Mục đích nghiệp vụ.** Ngăn request sai đích tác động Diagnostic.

**Yêu cầu chính xác.**

- Nhận local request qua typed internal API, thường do RemoteDiag chuyển tiếp; không credential hoặc role gate.
- Phải giữ caller/request/source context và từ chối sai local target tại API boundary trước UDS action.


<a id="swe-diag-002"></a>
### SWE-DIAG-002 — Tự kiểm tra request tại server

**Mục đích nghiệp vụ.** Giữ Diagnostic an toàn ngay cả khi caller đã kiểm tra trước.

**Yêu cầu chính xác.**

- Phải nhận nguyên addressing và suppression bit, kiểm tra SID rồi format/subfunction của service hỗ trợ theo ISO rule áp dụng.

**Giới hạn và xử lý lỗi.**

- Không tin rằng ADA đã kiểm tra thay server.


<a id="swe-diag-003"></a>
### SWE-DIAG-003 — Giữ profile chỉ có default session

**Mục đích nghiệp vụ.** Cho phép các dịch vụ đã chọn hoạt động mà không cần session/security chưa hỗ trợ.

**Yêu cầu chính xác.**

- Phải thực hiện default-only profile.

**Giới hạn và xử lý lỗi.**

- Không đòi prerequisite1003/27 không được hỗ trợ cho operation đã triển khai.


<a id="swe-diag-004"></a>
### SWE-DIAG-004 — Chỉ trả positive PDU hoàn chỉnh

**Mục đích nghiệp vụ.** Giúp tester nhận đủ dữ liệu và đúng cấu trúc của service.

**Yêu cầu chính xác.**

- Positive PDU phải có chính xác service-specific echo/data và complete length.

**Giới hạn và xử lý lỗi.**

- Không trả partial positive như success.


<a id="swe-diag-005"></a>
### SWE-DIAG-005 — Phản hồi đúng lỗi SID và subfunction

**Mục đích nghiệp vụ.** Giúp tester phân biệt dịch vụ chưa hỗ trợ với request sai định dạng.

**Yêu cầu chính xác.**

- Với supported service sai request length, trả NRC13 áp dụng.
- Unsupported SID physical trả11.
- unsupported subfunction của implemented service trả12.
- Phải kiểm tra supported subfunction trước format riêng.
- bit7 không thuộc numeric subfunction ID.


<a id="swe-diag-006"></a>
### SWE-DIAG-006 — Xử lý yêu cầu không gửi positive response

**Mục đích nghiệp vụ.** Tôn trọng suppression mà vẫn thực hiện operation hợp lệ.

**Yêu cầu chính xác.**

- Với19/2C có SPRMIB=true, phải thực hiện operation hợp lệ nhưng không gửi positive PDU.
- Negative response theo7.5.
- không chặn mọi error một cách chung.


<a id="swe-diag-007"></a>
### SWE-DIAG-007 — Áp dụng suppression đúng cho functional request

**Mục đích nghiệp vụ.** Tránh bỏ nhầm phản hồi lỗi cần gửi cho tester.

**Yêu cầu chính xác.**

- Functional NRC11/12/31/7E/7F được suppress theo7.5.
- applicable13 không được bỏ ngầm.
- profile này không phát78 trong healthy synchronous handling thông thường.

**Giới hạn và xử lý lỗi.**

- Nếu từng phát RCRRP78 thì final-response rules vẫn áp dụng dù suppression thường bật.


<a id="swe-diag-008"></a>
### SWE-DIAG-008 — Giới hạn request đọc DID

**Mục đích nghiệp vụ.** Ngăn request quá lớn trước khi đọc nguồn dữ liệu.

**Yêu cầu chính xác.**

- Service22 dùng catalog encoding/sources, request ít nhất 3 bytes và DID-pair length hợp lệ.
- Quá4DID occurrences trả13 trước provider reads.


<a id="swe-diag-009"></a>
### SWE-DIAG-009 — Giữ thứ tự các DID được yêu cầu

**Mục đích nghiệp vụ.** Giúp tester ghép đúng từng DID với dữ liệu trả về.

**Yêu cầu chính xác.**

- Service22 trả supported requested DIDs theo occurrence order, kể cả duplicate records.
- Unknown IDs được bỏ khi có supported DID khác.
- không có supported DID trả31.
- F300..F303 đã cấp nhưng chưa define tuân ngoại lệ dynamic ở010.


<a id="swe-diag-010"></a>
### SWE-DIAG-010 — Đọc dynamic DID theo định nghĩa hiện hành

**Mục đích nghiệp vụ.** Tránh trả dữ liệu giả cho DID chưa được định nghĩa.

**Yêu cầu chính xác.**

- Requested allocated F300..F303 còn undefined phải trả31 theo explicit dynamic clause Table146, kể cả request trộn static DID hỗ trợ.
- Unallocated ID dùng generic unsupported handling.
- Dynamic read đã define dùng source values hiện tại trong một logical request snapshot, theo ordered stored ranges, không dùng values đóng băng lúc define.


<a id="swe-diag-011"></a>
### SWE-DIAG-011 — Kiểm tra độ dài toàn response DID

**Mục đích nghiệp vụ.** Tránh một positive response bị cắt cụt mà tester không biết.

**Yêu cầu chính xác.**

- Trước response commit phải tính toàn22 response length.
- không truncated records hoặc partial positive.

**Giới hạn và xử lý lỗi.**

- Nếu >128 bytes, trả14.


<a id="swe-diag-012"></a>
### SWE-DIAG-012 — Kiểm tra vùng dữ liệu khi define DID

**Mục đích nghiệp vụ.** Giữ dynamic DID chỉ tham chiếu những bytes hợp lệ.

**Yêu cầu chính xác.**

- 2C01 phải kiểm tra target allocation F300..F303, static source tồn tại, vị trí1-based, size khác0 và range bounds. 0100/0101 phải lấy toàn scalar ở position1,size2/4.
- ASCII cho bounded byte slices.

**Giới hạn và xử lý lỗi.**

- Sai range trả31, không partial mutation.


<a id="swe-diag-013"></a>
### SWE-DIAG-013 — Giữ định nghĩa cũ khi define vượt giới hạn

**Mục đích nghiệp vụ.** Tránh thay đổi một phần dynamic DID khi request hỏng.

**Yêu cầu chính xác.**

- 2C01 gồm header4 bytes và ít nhất 1 complete4 byte range.
- Cấu trúc sai trả13.
- Mỗi DID tối đa 8 cumulative ranges/32 cumulative result bytes.
- vượt capacity trả31 và giữ toàn prior definition.


<a id="swe-diag-014"></a>
### SWE-DIAG-014 — Nối thêm định nghĩa theo thứ tự

**Mục đích nghiệp vụ.** Giữ rõ ý nghĩa của các lần define liên tiếp.

**Yêu cầu chính xác.**

- 2C01 hợp lệ lặp cho DID hiện có phải append source definitions theo thứ tự trong một thay đổi nguyên tử.
- Muốn replace content phải clear rồi define.


<a id="swe-diag-015"></a>
### SWE-DIAG-015 — Xóa dynamic DID trong namespace cho phép

**Mục đích nghiệp vụ.** Giúp thao tác xóa lặp lại an toàn và có phạm vi rõ.

**Yêu cầu chính xác.**

- 2C03 chỉ nhận length2 clearall hoặc4 clearspecified.
- Clear trong dynamic namespace F200..F3FF hợp lệ phải success dù nonexistent.
- ngoài namespace trả31.
- Define allocation vẫn chỉF300..F303.


<a id="swe-diag-016"></a>
### SWE-DIAG-016 — Giữ dynamic definitions trong RAM

**Mục đích nghiệp vụ.** Phân biệt dữ liệu tạm với catalog và DTC bền vững.

**Yêu cầu chính xác.**

- Sau service restart, dynamic definitions đều undefined.
- không cam kết lưu qua restart.
- Dynamic clear không xóa static catalog hoặc persistent DTC records.


<a id="swe-diag-017"></a>
### SWE-DIAG-017 — Giới hạn subfunction đọc DTC

**Mục đích nghiệp vụ.** Đảm bảo tester chỉ dùng các khả năng đã chọn cho bản đầu.

**Yêu cầu chính xác.**

- Service19 hỗ trợ đúng 01/02/03 sau chuẩn hóa SPRMIB. 01/02 length3.
- 03 length2.
- Subfunction khác trả12.
- format supported sai trả13.


<a id="swe-diag-018"></a>
### SWE-DIAG-018 — Lọc DTC bằng các bit thật sự hỗ trợ

**Mục đích nghiệp vụ.** Tránh báo DTC từ bit trạng thái ngoài profile.

**Yêu cầu chính xác.**

- Service19 dùng availability09, format01 và registered DTC records/status trong catalog. effective mask=requestMask&09.
- chọn DTC khi(status&effectiveMask)!=0.


<a id="swe-diag-019"></a>
### SWE-DIAG-019 — Đếm DTC từ cùng một trạng thái kho

**Mục đích nghiệp vụ.** Giữ số lượng trả về nhất quán trong một request.

**Yêu cầu chính xác.**

- 1901 trả59 01 09 01 countMSB countLSB, tính từ một consistent DTC-memory view.


<a id="swe-diag-020"></a>
### SWE-DIAG-020 — Trả danh sách DTC theo thứ tự xác định

**Mục đích nghiệp vụ.** Giúp tester và test fixture đọc kết quả ổn định.

**Yêu cầu chính xác.**

- 1902 trả59 02 09 rồi các record DTC3 byte/status1 byte, sắp DTC tăng dần.

**Giới hạn và xử lý lỗi.**

- Không match vẫn là positive chỉ có header.


<a id="swe-diag-021"></a>
### SWE-DIAG-021 — Chỉ liệt kê snapshot thực sự được lưu

**Mục đích nghiệp vụ.** Tránh tạo dữ liệu snapshot không tồn tại.

**Yêu cầu chính xác.**

- 1903 trả59 03 rồi các DTC3 byte/snapshotRecordNumber đã lưu thật, sắp DTC rồi record.
- Snapshot store rỗng trả5903.

**Giới hạn và xử lý lỗi.**

- Không thêm status/availability byte hoặc snapshot payload.


<a id="swe-diag-022"></a>
### SWE-DIAG-022 — Quản lý kho DTC có giới hạn

**Mục đích nghiệp vụ.** Giữ dữ liệu chẩn đoán qua restart mà không che kho bị hỏng.

**Yêu cầu chính xác.**

- Diagnostic sở hữu DTC/snapshot state và bounded persistent representation.
- Khởi đầu3 catalog DTCs, tối đa 4snapshots/DTC,total12.
- không âm thầm ghi đè corrupt existing state.

**Giới hạn và xử lý lỗi.**

- Chỉ seed khi explicit first initialization.


<a id="swe-diag-023"></a>
### SWE-DIAG-023 — Tách fixture thay đổi DTC khỏi UDS

**Mục đích nghiệp vụ.** Cho phép mô phỏng lỗi mà vẫn giữ kết quả lưu nhất quán.

**Yêu cầu chính xác.**

- Internal fixture injection được đổi nguyên tử registered DTC status, chỉ supported09 bits, và snapshot records.
- memory view đổi sau successful commit.

**Giới hạn và xử lý lỗi.**

- Không tạo unknown DTC hoặc automatic monitor/debounce/aging.
- Chỉ ACK mutation sau persist.


<a id="swe-diag-024"></a>
### SWE-DIAG-024 — Giữ bytes đã chụp của snapshot

**Mục đích nghiệp vụ.** Đảm bảo danh sách snapshot có dữ liệu gốc tương ứng.

**Yêu cầu chính xác.**

- Snapshot records phải chứa immutable captured fixture0100/0101 thật cùng record identity/capture metadata. 1903 chỉ liệt kê identifiers.
- không tạo fake record entries.
- Update/read dùng coherent state.


<a id="swe-diag-025"></a>
### SWE-DIAG-025 — Báo lỗi kho DTC thay vì tạo kết quả giả

**Mục đích nghiệp vụ.** Giữ dữ liệu chẩn đoán đáng tin khi storage lỗi.

**Yêu cầu chính xác.**

- Store failure lúc startup không được tạo valid DTC results giả.
- Immutable read view đã load chỉ được giữ khi biết validity.
- failed fixture update giữ committed view trước đó và báo test-control failure.


<a id="swe-diag-026"></a>
### SWE-DIAG-026 — Giữ diagnostic local trong phạm vi mô phỏng

**Mục đích nghiệp vụ.** Tránh request nội bộ tác động CAN hoặc nguồn BBB ngoài thiết kế.

**Yêu cầu chính xác.**

- Phải tuân request/response/buffer/mutation bounds, caller identity và test-only controls.
- Local ECU không được thay CAN/network hoặc reboot BBB cho unsupported11.


<details>
<summary>Truy vết nguồn yêu cầu và hồ sơ kiểm chứng hiện có</summary>

| Mã yêu cầu | Source | Verification |
|---|---|---|
| [SWE-DIAG-001](#swe-diag-001) | A-LOCAL; profile | Credential-free caller accepted; wrong target sends no mutation |
| [SWE-DIAG-002](#swe-diag-002) | ISO7.5, profile | Unsupported10 returns service-not-supported under physical addressing; supported19 wrong length vs unsupported subfunction distinguished |
| [SWE-DIAG-003](#swe-diag-003) | User scope | 22/19/2C succeed from startup without setup;10/27 unsupported |
| [SWE-DIAG-004](#swe-diag-004) | ISO10.2/10.6/11.3 | Golden vectors and buffer-size boundaries |
| [SWE-DIAG-005](#swe-diag-005) | ISO7.5/8.2.1 | 19 04 rejected12;19 01 missing mask rejected13;19 81 FF parsed as sub01+SPRMIB |
| [SWE-DIAG-006](#swe-diag-006) | ISO7.5/8.2.1 | 2C81 definition changes state without positive;physical malformed1981 emits negative13 |
| [SWE-DIAG-007](#swe-diag-007) | ISO7.5/AnnexA.1 | Functional unsupported SID silent;functional bad supported request format returns13 |
| [SWE-DIAG-008](#swe-diag-008) | ISO10.2/Table146;profile | 22 only/odd trailing bytes/5DIDs rejected;validzero data preserved |
| [SWE-DIAG-009](#swe-diag-009) | ISO10.2.1/Figure15 | Mixed FFFF+0100 returns0100;allFFFF→31;0100 twice repeated |
| [SWE-DIAG-010](#swe-diag-010) | ISO10.6;profile | Read F300 before definition→31;change fixture voltage after define→new dynamic value |
| [SWE-DIAG-011](#swe-diag-011) | ISO10.2/Table146/Figure15;profile | Four32byte dynamic DIDs require137bytes→7F2214 |
| [SWE-DIAG-012](#swe-diag-012) | ISO10.6/Table197 | Zero position/size,beyond source length,dynamic source rejected |
| [SWE-DIAG-013](#swe-diag-013) | ISO10.6.1/Table197;profile | Valid first definition then invalid/overflow append leaves earlier read unchanged |
| [SWE-DIAG-014](#swe-diag-014) | ISO10.6.1 | Define VIN first4 then append voltage2;read6bytes in order |
| [SWE-DIAG-015](#swe-diag-015) | ISO10.6/Table192/193;profile | Clear F304 positive no-op,clear F190→31,clearall removes slots |
| [SWE-DIAG-016](#swe-diag-016) | Profile | Define/restart/read→31;DTC state retained |
| [SWE-DIAG-017](#swe-diag-017) | ISO11.3 | 1903 no mask positive;1903FF→13;1904→12 |
| [SWE-DIAG-018](#swe-diag-018) | ISO11.3.1.2/.3,AnnexD.4;profile | FF/01/08/02/00 masks match catalog |
| [SWE-DIAG-019](#swe-diag-019) | ISO11.3/Table271 | Masks FF→3,01→2,08→2,00→0 under initial fixture |
| [SWE-DIAG-020](#swe-diag-020) | ISO11.3/Table272;profile | FF list3;00/unsupported-bit-only02 header590209 |
| [SWE-DIAG-021](#swe-diag-021) | ISO11.3.1.4/Table273 | Initial two records;empty snapshot fixture;04 staysunsupported |
| [SWE-DIAG-022](#swe-diag-022) | User storage scope;profile | First start seed;restart retains state;corrupt store→NOT_READY not zero-DTCsuccess |
| [SWE-DIAG-023](#swe-diag-023) | Profile | Invalid bits/CAS reject; no role gate;commit fault leaves old status/snapshots;restart after ack recovers |
| [SWE-DIAG-024](#swe-diag-024) | User03scope;profile | Change current DID later does not mutate already captured snapshot |
| [SWE-DIAG-025](#swe-diag-025) | Profile | Unavailable/corrupt store,atomic update failure,no silent reseed |
| [SWE-DIAG-026](#swe-diag-026) | A-LOCAL;profile | Oversize API validation,malformed input,11 request no reset |

</details>


## 4. Provider/data behavior

Static VIN/software fixture theo catalog. Supply voltage0100 và boot counter0101 là simulated diagnostic records, chưa tích hợp PowerMgr. Test-only provider có thể cập nhật chúng nguyên tử; một request22 đọc coherent view. F189 không tự lấy executable version thật; tích hợp sau là explicit profile change.

DTC store chỉ hỗ trợ testFailed bit0 và confirmedDTC bit3, mask09. Test injection tạo simulated status bits; chưa claim đầy đủ ECU diagnostic event manager/operation-cycle lifecycle. Service03 liệt kê IDs của snapshots đã lưu có captured contents;04 retrieval chưa hỗ trợ. Test ResetFixture cần explicit confirm và valid revision, chỉ đổi test-owned state; không phải UDS14 ClearDiagnosticInformation hoặc UDS11 ECUReset.

## 5. Errors, readiness and persistence

UDS responses biểu diễn protocol outcomes hợp lệ. Internal API/storage failure không biến thành NRC giả. Init không load coherent data thì capability NOT_READY và local API trả typed backend-unavailable; ADA/RemoteDiag map qua REQUEST_INTERRUPTED/error cause hiện có, không giả ECU đã trả NRC. Healthy supported request trả positive/NRC/suppressed disposition đồng bộ. Không bắt buộc public progress API hoặc cloud result store.

DTC/snapshot store dùng schema_version1; first initialization tạo deterministic seed rõ ràng. Unexpected/corrupt version làm not-ready; operator có thể reset isolated fixture có quyền, không xóa lỗi ngầm. Committed DTC/snapshot mutations tồn tại qua restart. Spec chưa chứng minh abrupt physical power-loss atomicity; SWE.2 chọn storage/durability strategy đáp ứng acknowledgement guarantees và fault tests. Dynamic definitions chỉ RAM, mất khi Diagnostic restart. Không tự lưu diagnostic session/security vì chỉ default/no security.

## 6. Verification and completion

[Catalog golden vectors](diagnostic-data-catalog.md) là chuẩn bytes của LOCAL-DIAG-1 fixture, không áp cho mọi vehicle ECU. Chúng hỗ trợ decoder/server tests sau này mà không copy implementation. Test phải dẫn SWE-DIAG IDs, build/profile/input chính xác và actual result. Hiện NOT RUN; chỉ reference/document inspection.

Các campaign cần có: DID/DTC vectors; multi-DID mixed/duplicate; atomic2C append/clear/restart; out-of-range/source limits; DTC status-mask/filter/snapshot list; suppression/addressing matrix; storage commit/corrupt/startup failure; sai caller/target/oversized input; xác nhận không external traffic.

<a id="scope-impact"></a>
## 7. Scope impact and remaining design work

- Trong slice này, hướng local server thay nghĩa Diagnostic=external execution của SYS.3 cũ; MCU/RemoteDiag/ADA giữ external transport/routing/tester side. Phải cập nhật global allocation/parent IDs qua DP-013 trước cross-package baseline, giữ Git history.
- Không kế thừa default/extended/unlock của external simulator ECU-PROFILE-1 vào local profile. Unsupported10/27 là chủ đích, không được chặn các service22/19/2C đã triển khai.
- DP-016/017 về local DID/DTC đã được file/catalog này specified for review: inputs/limits/persistence/scenarios có lựa chọn cụ thể. Chưa được gọi full feature verified/useraccepted trước review/implementation evidence.
- SWE.2 còn chọn catalog representation, provider interfaces, storage transaction, IPC binding và module/thread design. Sau local spec review không còn business question chưa giải quyết chặn LOCAL-DIAG-1; feasibility và platform baseline reconciliation vẫn là project gates.

## 8. System→software traceability

| Parent | Software requirements | Catalog rules |
|---|---|---|
| SYS-LD-001 | SWE-DIAG-001/026 | Local path/caller boundary |
| SYS-LD-002 | SWE-DIAG-002..007/017 | Protocol/profile source table |
| SYS-LD-003 | SWE-DIAG-008..011 | SWE-DATA-001..004 |
| SYS-LD-004 | SWE-DIAG-012..016 | SWE-DATA-005..010 |
| SYS-LD-005 | SWE-DIAG-017..021 | SWE-DATA-011..014 |
| SYS-LD-006 | SWE-DIAG-022..025 | SWE-DATA-015..019 |
| SYS-LD-007 | SWE-DIAG-001/004..007/026 | Bounds/atomicity/caller tests |
| SYS-LD-008 | SWE-DIAG-023..026 | SWE-DATA-015..020 |

Các finding đã làm rõ: allocated dynamic DID chưa define có ngoại lệ NRC31 riêng; RAM definitions tồn tại qua nhiều request, chỉ clear/restart làm mất; persistent-store failure là platform readiness failure, không phải serviceNRC giả.

## Implementation supplement — V2

User yêu cầu hoàn thiện tiếp V1. [V2 design](../swe3/diagnostic-v2-design.md), [allocation/evidence map](../verification/diagnostic-v2-trace.md) và [current verification](../verification/diagnostic-v2-verification.md) giữ trạng thái mới. Local Diagnostic và kernel backend đã có implementation; runtime kernel acceptance vẫn phụ thuộc host có AF_CAN. Checkpoint/V1 NOT_IMPLEMENTED/NOT_RUN cũ là lịch sử theo version, không sửa requirement IDs hoặc tự đổi accepted baseline.
