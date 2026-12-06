# SWE.1 — Local Diagnostic DID/DTC catalog, profile LOCAL-DATA-1

## Vai trò của tài liệu

Catalog xác định dữ liệu và encoding cụ thể để Diagnostic và tester hiểu cùng một nghĩa. Nó giữ bảng DID/DTC, quy tắc dynamic DID và dữ liệu snapshot test.

Diagnostic dùng catalog để giải mã request và tạo response. Fixture control tạo trạng thái test có quyền; các byte vectors cuối file là dữ liệu tham chiếu riêng.

**Thuật ngữ cần biết.**

- **Static/dynamic DID:** dữ liệu được khai báo sẵn / dữ liệu được tester định nghĩa trong namespace đã cấp.
- **Snapshot DTC:** bản chụp dữ liệu đã lưu gắn với một DTC và record number, không phải giá trị live lúc đọc.
- **Encoding:** quy tắc chuyển giá trị thành bytes, gồm thứ tự byte và độ dài.
- **Fixture:** nguồn và trạng thái phục vụ mô phỏng/kiểm thử, chưa là ECU hoặc app thật.

*Biên tập cách trình bày ngày 2026-12-06. Đọc [quy ước trình bày spec](reading-guide.md); các ID, giới hạn và trạng thái Proposed/deferred vẫn giữ phạm vi đã ghi.*

Date: 2026-11-22. Status: **derived educational profile under user delegation, for review**, not a baseline or executed test result. Owner: local Diagnostic UDS server. The fixtures and bounds below are project choices, not data assigned by ISO or an OEM. Input references: [ADA requirements](ada-requirements.md), [diagnostic open points](../proposals/diagnostic/open-points.md), actual uploaded ISO 14229-1:2013 clauses 10.2, 10.6, 11.3 and Annex D.4. Only the relevant protocol conclusions are summarized; the licensed standard is not copied into the repository.

This catalog resolves the data-profile portion of DP-016/017. It specifies the local UDS server; it does not redefine external ECU simulator catalogs. CLI→ADA→RemoteDiag→Diagnostic is the local path. No MQTT, CAN, MCU network preparation, extended-session preparation or SecurityAccess is required for these local data operations. Local profile uses default session only and no security-protected DID. Whole-request maximum64 bytes; whole positive-response maximum128 bytes. Suppression/addressing/envelope rules are defined by the enclosing Diagnostic/ADA contract; golden responses below use physical requests with positive responses enabled.

LOCAL-DATA-1 is the data subprofile of LOCAL-DIAG-1 in [Diagnostic requirements](diagnostic-requirements.md), not a different server mode.

## 1. Protocol-source conclusions and project decisions

| Source in ISO 14229-1:2013 (printed pages) | Verified conclusion | Profile allocation |
|---|---|---|
| 10.2.1 pp106–107; Figure15 p110 | One response contains supported requested DIDs; repeated DID occurrences are repeated in response. A mixture is not necessarily all-or-fail | Read at most4 DID occurrences, preserve request order, omit ordinary unsupported entries; NRC31 if no requested DID is supported, with explicit unassigned allocated-dynamic exception below |
| Table146 p109 | Invalid request length/excess DID count→NRC13; response too long→NRC14; none supported/unassigned dynamic DID→NRC31 | Check full response size before producing a positive response; never truncate records |
| 10.6.1 p141 | Multiple definitions concatenate; redefinition requires clear. Overflow leaves the existing definition unchanged. Dynamic lifetime may be supplier-defined | Append references atomically;32 bytes/8 ranges per dynamic DID; volatile until clear or process restart |
| Table192 p143; Table193 p144 | Clear with DID clears that DID; no DID clears all. Clearing valid-range identifier must not fail merely because not presently defined | Define only F300–F303; accept clear for F200–F3FF, including undeclared identifiers as positive no-op |
| Table194 pp144–145; Table197 p146 | Position is1-based; unsupported source/target, invalid position/size and excessive composite length use NRC31 | Only static catalog sources; no memory-address or dynamic-to-dynamic definition |
| 11.3.1.2/.3 p180; continuation p181 | Status-mask matching is nonzero bitwise AND; only supported mask bits are used. No matching DTCs gives a positive empty result | Availability09; effective mask=request mask &09 |
| 11.3.1.4 p181 | 1903 enumerates stored snapshot associations as DTC number + record number, not snapshot data | Persist actual captured fixture records; 1903 returns only their identities |
| Annex D.4/Table D.14 p369 | DTCFormatIdentifier01 is ISO_14229-1_DTCFormat; this does not supply OEM meanings for project DTC numbers | Choose01 and explicitly fictional project DTC identities |

The selected data contents, sort order, persistence, fixture injection and resource caps are engineering choices. They are not normative claims about an actual vehicle.

## 2. Static DID catalog

DID number is two-byte unsigned big-endian. Data has no implicit NUL terminator or extra length byte. ASCII is US-ASCII. Numeric fields are unsigned big-endian with exact widths and no offset.

| DID | Name/source | Data length | Initial value | Initial data bytes | Domain / lifecycle |
|---|---|---:|---|---|---|
| F190 | Project VIN fixture |17 | `TCUDEMO0000000001` | `54 43 55 44 45 4D 4F 30 30 30 30 30 30 30 30 30 31` | Fixed fixture; exactly17 ASCII bytes, not a real registered VIN |
| F189 | Project application software-version fixture |8 | `00.01.00` | `30 30 2E 30 31 2E 30 30` | Fixed fixture; value identifies this educational profile, not the built binary automatically |
| 0100 | `supply_voltage_mv` fixture |2 |12000 mV | `2E E0` |0..65535 mV; initialized to12000 on process start; not read from BBB electrical supply |
| 0101 | `boot_counter` fixture |4 |42 | `00 00 00 2A` |0..4294967295; initialized to42 on process start; does not increment from actual restarts |

F190/F189 are recognizable DID assignments in the standard's DID taxonomy, but the strings are deliberately synthetic. 0100/0101 are chosen project manufacturer-specific identifiers. These fixtures do not introduce Vehicle Data/CAN dependencies. Authorized fixture injection may change0100/0101 for testing; it cannot rewrite F190/F189 through UDS. No WriteDataByIdentifier0x2E is supported.

## 3. ReadDataByIdentifier0x22 behavior


<a id="swe-data-001"></a>
### SWE-DATA-001 — Kiểm tra số DID trước khi đọc dữ liệu

**Mục đích nghiệp vụ.** Tránh đọc nguồn từ một request không đúng cấu trúc.

**Yêu cầu chính xác.**

- Request phải là SID22 rồi1..4 DID occurrences, length3/5/7/9 bytes.
- Length khác hoặc >4 occurrences trả `7F 22 13` trước record reads.


<a id="swe-data-002"></a>
### SWE-DATA-002 — Trả static DID đúng encoding và thứ tự

**Mục đích nghiệp vụ.** Giúp tester diễn giải đúng dữ liệu kể cả DID lặp.

**Yêu cầu chính xác.**

- Static records trả chính xác bytes đã định nghĩa.
- DID lặp phải trả DID/data records lặp cùng thứ tự.
- unknown DID được bỏ nếu còn DID khác hỗ trợ.


<a id="swe-data-003"></a>
### SWE-DATA-003 — Phân biệt dynamic DID chưa define với DID lạ

**Mục đích nghiệp vụ.** Tránh dùng quy tắc bỏ qua để che một dynamic DID đã cấp nhưng chưa có định nghĩa.

**Yêu cầu chính xác.**

- Allocated dynamic DID F300..F303 còn undefined phải trả `7F 22 31`, kể cả có supported static DID, theo explicit clause Table146.
- Unsupported thông thường như DEAD hoặc unallocated F304 được bỏ nếu còn DID hỗ trợ.
- không còn DID hỗ trợ thì trả `7F 22 31`.

**Giới hạn và xử lý lỗi.**

- Không thêm artificial data hoặc placeholder record.


<a id="swe-data-004"></a>
### SWE-DATA-004 — Đọc dữ liệu cùng một bản trạng thái

**Mục đích nghiệp vụ.** Tránh response ghép dữ liệu từ các thời điểm cập nhật khác nhau.

**Yêu cầu chính xác.**

- Phải resolve mọi supported data từ một coherent fixture/definition snapshot của request.
- Tính full response size trước.
- nếu >128 bytes trả `7F 22 14`, không partial positive payload.


<details>
<summary>Truy vết nguồn yêu cầu và hồ sơ kiểm chứng hiện có</summary>

| Mã yêu cầu | Verification |
|---|---|
| [SWE-DATA-001](#swe-data-001) | Zero/odd/incomplete/5-occurrence vectors |
| [SWE-DATA-002](#swe-data-002) | Duplicate and mixed supported/unknown vectors |
| [SWE-DATA-003](#swe-data-003) | Unknown-only and dynamic-before-define |
| [SWE-DATA-004](#swe-data-004) | Concurrent fixture update and repeated32-byte dynamic DID |

</details>


Read response is `62` followed by each supported DID and its exact-length data. No status/length byte is inserted between DID and data. LOCAL-DATA-1 treats Table146’s explicit unassigned-dynamic NRC31 as an exception to Figure15 generic supported-DID filtering; this interpretation is documented rather than silently conflating undefined allocated DID with an unknown static identifier. ADA/client must use the catalog or dynamic definition to validate boundaries. These are diagnostic fixture values, not Vehicle Data quality-wrapper payloads.

## 4. DynamicallyDefineDataIdentifier0x2C

### 4.1 Definition model and bounds

- Allocation targets: **F300, F301, F302, F303** only; at most4 currently defined records.
- Supported operation: `2C 01 <target DID> [<source DID:2><position:1><size:1>]...` with at least1 range and exact4-byte range items.
- Every target holds an ordered list of static-source references, **at most8 ranges and32 resulting data bytes total**. Bounds apply across all append requests, not separately to each request.
- Position is1-based, size≥1 and position+size−1≤source record length. Source must be one of F190/F189/0100/0101; unknown source and dynamic source are rejected.
- For numeric elemental0100/0101, select the whole scalar: position1 and size2/4 respectively. Partial numeric scalar extraction is outside this profile. ASCII record positions are individual character-byte elements, so bounded substring selections from F190/F189 are allowed.
- Definitions hold references, **not copied data at definition time**. Reading a dynamic DID resolves current source bytes within the coherent read snapshot. Source fixture update changes subsequent dynamic reads but never changes stored DTC snapshot captures.
- A define request to an existing target **appends**. To replace, clear first. Validate the entire proposed append before mutation; any invalid range/count/size/target leaves the previous definition unchanged.
- Definition state is local-server shared state within this single-ADA-caller profile, not keyed by a CAN socket or remote ECU. It is volatile and starts empty after Diagnostic process restart. No additional session transition is required/supported by this local profile.

### 4.2 Clear, negative responses and lifetime


<a id="swe-data-005"></a>
### SWE-DATA-005 — Nối thêm nguồn vào dynamic DID

**Mục đích nghiệp vụ.** Giữ thứ tự nguồn dữ liệu khi define nhiều lần.

**Yêu cầu chính xác.**

- Define01 phải append theo semantics, thứ tự và bounds đã định nghĩa.
- Thành công trả `6C 01 <target DID>`.


<a id="swe-data-006"></a>
### SWE-DATA-006 — Phân biệt sai format với subfunction chưa hỗ trợ

**Mục đích nghiệp vụ.** Giúp tester nhận đúng nguyên nhân request bị từ chối.

**Yêu cầu chính xác.**

- Define không có range hoặc tail không là bội4, clear length khác2/4 trả NRC13.
- Unsupported base subfunction, kể cả02, trả NRC12.


<a id="swe-data-007"></a>
### SWE-DATA-007 — Từ chối toàn bộ lần append không hợp lệ

**Mục đích nghiệp vụ.** Giữ định nghĩa dynamic DID trước đó không bị thay đổi một phần.

**Yêu cầu chính xác.**

- Allocation target/source không hỗ trợ, dynamic source, invalid/partial-scalar range hoặc vượt total byte/range bound trả NRC31.
- Rejected append giữ earlier definition nguyên vẹn.


<a id="swe-data-008"></a>
### SWE-DATA-008 — Xóa riêng một DID theo namespace

**Mục đích nghiệp vụ.** Cho phép clear lặp lại ngay cả khi chưa có định nghĩa.

**Yêu cầu chính xác.**

- `2C 03 <DID>` chấp nhận mọi identifier trong F200..F3FF, trả `6C 03 <DID>` và xóa allocated definition nếu có.
- Undeclared identifier trong namespace là positive no-op.
- ngoài namespace trả NRC31.


<a id="swe-data-009"></a>
### SWE-DATA-009 — Xóa toàn bộ dynamic definitions

**Mục đích nghiệp vụ.** Giúp tester dọn dữ liệu tạm bằng thao tác lặp lại an toàn.

**Yêu cầu chính xác.**

- `2C 03` xóa mọi allocated dynamic records và trả `6C 03`.
- Specific clear và clear-all đều idempotent.


<a id="swe-data-010"></a>
### SWE-DATA-010 — Xóa định nghĩa tạm sau restart

**Mục đích nghiệp vụ.** Tránh hiểu dynamic DID trong RAM là dữ liệu đã lưu bền vững.

**Yêu cầu chính xác.**

- Dynamic DID definitions bị bỏ khi process restart.
- không tự negotiate extended-session/security.
- Allocated F300..F303 đã clear/mất phải gây31 kể cả mixed22.
- unallocated unknown IDs vẫn dùng generic omission rule.


<details>
<summary>Truy vết nguồn yêu cầu và hồ sơ kiểm chứng hiện có</summary>

| Mã yêu cầu | Verification |
|---|---|
| [SWE-DATA-005](#swe-data-005) | Define then append vs clear-and-redefine |
| [SWE-DATA-006](#swe-data-006) | Wrong length and unsupported operation |
| [SWE-DATA-007](#swe-data-007) | Boundary/overflow/rollback vectors |
| [SWE-DATA-008](#swe-data-008) | F300 defined/undefined; F304 no-op;0100 rejected |
| [SWE-DATA-009](#swe-data-009) | Repeat clear-all;22 dynamic returns31 |
| [SWE-DATA-010](#swe-data-010) | Restart/clear and subsequent22 |

</details>


No define-by-memory-address02, periodic DID service0x2A, arbitrary memory access or nested dynamic reference is added. F200..F3FF **clear-valid namespace** is broader than the four-slot **define allocation subset**; this distinction is intentional.

## 5. DTC and actual stored snapshot fixtures

### 5.1 Initial committed dataset, revision1

Global `DTCStatusAvailabilityMask=09` (supported bits0 testFailed and3 confirmedDTC). Global `DTCFormatIdentifier=01`. Status values are controlled fixtures, not a real monitor/debounce/aging state machine. Other status bits are zero and cannot be injected as supported without a profile revision.

| DTC bytes / project name | Initial status | Stored snapshot associations |
|---|---:|---|
| `01 23 45` / `DEMO_FAULT_A` |09 | Snapshot record01, captured data below |
| `0A BC DE` / `DEMO_FAULT_B` |08 | Snapshot record02, captured data below |
| `11 22 33` / `DEMO_FAULT_C` |01 | None |

DTC names/numbers have **no claimed OEM meaning**, no assumed SAE P-code decoding and no claim they are assigned real faults. DTCs are sorted by ascending unsigned24-bit code when reported. Record numbers01/02 identify actual persisted snapshot objects associated with their DTCs, not merely hardcoded output labels.

Both initial captures have an immutable captured-values record:

| Stored snapshot key | Ordered captured DID/data fields | Capture payload representation |
|---|---|---|
| `(012345,01)` |0100=`2E E0`;0101=`00 00 00 2A` | Two fields: `01 00 2E E0`, `01 01 00 00 00 2A` |
| `(0ABCDE,02)` |0100=`2E E0`;0101=`00 00 00 2A` | Two fields: `01 00 2E E0`, `01 01 00 00 00 2A` |

The stored representation also records catalog version and fixture revision captured. It is **not** an invented wire response for1904; only1903 snapshot identification is supported here. The ordered field list includes both DID identifiers and exact captured bytes. Later changes to live0100/0101 or DTC status do not mutate existing capture content.

### 5.2 ReadDTCInformation0x19 algorithms

For01/02, `effective_mask=request_mask &09`; select a configured DTC iff `(stored_status & effective_mask)!=0`. Unsupported mask bits are ignored rather than NRC31. Mask00 or mask containing only unsupported bits yields count0/empty list. A DTC with status00 remains configured/stored but does not match these queries. Snapshot03 is **not filtered** by a status mask and may still enumerate a stored capture whose DTC status later becomes00.


<a id="swe-data-011"></a>
### SWE-DATA-011 — Đếm DTC đúng mask và revision

**Mục đích nghiệp vụ.** Giữ kết quả đếm nhất quán với dữ liệu đã commit.

**Yêu cầu chính xác.**

- `19 01 <mask>` đúng 3 bytes trả `59 01 09 01 <count MSB><count LSB>`.
- Count phải khớp selection rule của cùng một committed fixture revision.


<a id="swe-data-012"></a>
### SWE-DATA-012 — Liệt kê DTC phù hợp mask

**Mục đích nghiệp vụ.** Giúp tester đọc đúng DTC và status trong một kết quả ổn định.

**Yêu cầu chính xác.**

- `19 02 <mask>` đúng 3 bytes trả `59 02 09` rồi các `<DTC:3><status:1>` phù hợp theo thứ tự tăng.

**Giới hạn và xử lý lỗi.**

- Không match trả positive chỉ header.


<a id="swe-data-013"></a>
### SWE-DATA-013 — Liệt kê liên kết DTC và snapshot đã lưu

**Mục đích nghiệp vụ.** Tránh nhầm danh sách định danh với nội dung snapshot.

**Yêu cầu chính xác.**

- `19 03` đúng 2 bytes trả `59 03` rồi mọi association `<DTC:3><snapshot number:1>` đã lưu, sắp DTC rồi record number.

**Giới hạn và xử lý lỗi.**

- Không thêm status availability, status byte, field count hoặc captured data.


<a id="swe-data-014"></a>
### SWE-DATA-014 — Giữ response đọc DTC đúng định dạng

**Mục đích nghiệp vụ.** Tránh liệt kê liên kết chưa có dữ liệu chụp thực tế.

**Yêu cầu chính xác.**

- 01/02/03 sai length trả `7F 19 13`.
- unsupported base subfunction kể cả04 trả `7F 19 12`.
- Read dùng một committed fixture revision và không liệt kê association chưa có stored capture.


<details>
<summary>Truy vết nguồn yêu cầu và hồ sơ kiểm chứng hiện có</summary>

| Mã yêu cầu | Verification |
|---|---|
| [SWE-DATA-011](#swe-data-011) | FF/01/08/00/80 vectors |
| [SWE-DATA-012](#swe-data-012) | FF/01/08/00 vectors |
| [SWE-DATA-013](#swe-data-013) | Initial two captures, empty captures, status00 with capture |
| [SWE-DATA-014](#swe-data-014) | Length/unsupported/injection-race vectors |

</details>


## 6. Persistence and fixture-injection boundary


<a id="swe-data-015"></a>
### SWE-DATA-015 — Khôi phục dataset đã lưu sau restart

**Mục đích nghiệp vụ.** Giữ dữ liệu test đã inject thay vì tự seed lại mặc định.

**Yêu cầu chính xác.**

- DTC statuses, snapshot objects thật và associations phải tồn tại qua Diagnostic restart.
- normal restart không ghi defaults đè valid injected dataset.

**Giới hạn và xử lý lỗi.**

- Chỉ với test storage mới thật sự rỗng mới initialize dataset revision1 một lần.


<a id="swe-data-016"></a>
### SWE-DATA-016 — Kiểm tra toàn bộ dataset trước khi phục vụ

**Mục đích nghiệp vụ.** Ngăn kho hỏng được trình bày như dữ liệu diagnostic hợp lệ.

**Yêu cầu chính xác.**

- Trước19 reads phải load/validate schema/catalog version, đúng configured DTC codes, status subset09, unique associations, numbers01..FE và exact capture DID lengths.
- Kho corrupt/unreadable làm capability data NOT_READY.
- không thay ngầm bằng defaults hợp lệ.
- Trả typed internal/backend-unavailable theo Diagnostic spec, không bịa ECU NRC cho storage failure.


<a id="swe-data-017"></a>
### SWE-DATA-017 — Thay dataset test theo một lần commit

**Mục đích nghiệp vụ.** Giữ read đồng thời luôn thấy toàn bộ bản cũ hoặc toàn bộ bản mới.

**Yêu cầu chính xác.**

- Authorized test-admin fixture operation riêng với UDS được replace full validated dataset nguyên tử.
- Validation/write lỗi giữ old revision.
- racing reads không thấy partial combinations.

**Giới hạn và xử lý lỗi.**

- Chỉ báo success sau durable commit.


<a id="swe-data-018"></a>
### SWE-DATA-018 — Giới hạn dữ liệu được test injection tạo

**Mục đích nghiệp vụ.** Tránh fixture tạo DTC hoặc snapshot ngoài catalog.

**Yêu cầu chính xác.**

- Injection chỉ đặt configured DTC statuses00/01/08/09 và tối đa 4 captures mỗi configured DTC.
- Record numbers01..FE phải unique trong DTC, mỗi capture có0100/0101 exact-length bytes.

**Giới hạn và xử lý lỗi.**

- Không tạo arbitrary DTC codes, unsupported bits hoặc dangling associations.


<a id="swe-data-019"></a>
### SWE-DATA-019 — Giữ snapshot đã chụp bất biến

**Mục đích nghiệp vụ.** Bảo toàn ý nghĩa dữ liệu chụp và thao tác recapture.

**Yêu cầu chính xác.**

- Existing captures bất biến.
- cùng key nhưng khác bytes phải bị từ chối.
- Muốn recapture phải dùng number mới hoặc reset-fixture operation để replace toàn test scenario.
- Xóa captures là explicit fixture action, không do status/age tự phát.


<a id="swe-data-020"></a>
### SWE-DATA-020 — Giữ fixture controls ngoài nghiệp vụ UDS

**Mục đích nghiệp vụ.** Cho phép test có quyền mà không thêm các dịch vụ diagnostic ngoài phạm vi.

**Yêu cầu chính xác.**

- Test fixture operations là local authorized controls có revision/precondition checks.

**Giới hạn và xử lý lỗi.**

- Không thêm diagnostic service14/2E, cloud command, real power monitor, debounce, DTC aging/healing hoặc automatic snapshot capture trigger.


<details>
<summary>Truy vết nguồn yêu cầu và hồ sơ kiểm chứng hiện có</summary>

| Mã yêu cầu | Verification |
|---|---|
| [SWE-DATA-015](#swe-data-015) | Restart after injection |
| [SWE-DATA-016](#swe-data-016) | Corrupt store/read failure; valid malformed request remains13 |
| [SWE-DATA-017](#swe-data-017) | Kill/write failure and concurrent1903 |
| [SWE-DATA-018](#swe-data-018) | Bounds, duplicate association, unsupported data |
| [SWE-DATA-019](#swe-data-019) | Same-key mutation rejected; explicit sandbox reset |
| [SWE-DATA-020](#swe-data-020) | Ensure unsupported UDS remains unsupported and no actual BBB input dependency |

</details>


Live source-value fixture updates to0100/0101 are volatile, default on process start and must be explicitly identified as such in fixture controls. DTC snapshot captures persist independently. `boot_counter=42` is synthetic data, not a promise to count restarts. Service storage implementation/transaction mechanism belongs to SWE.2; only atomic/durable visible behavior is specified here.

## 7. Golden UDS PDU vectors

Hex is complete UDS PDU, no CAN PCI/padding, no RemoteDiag envelope. Each group states its precondition. Expected bytes are computed from this educational catalog, not copied OEM fixtures.

### 7.1 Static and mixed22 — initial live fixture

| Request | Expected response |
|---|---|
| `22 F1 90` | `62 F1 90 54 43 55 44 45 4D 4F 30 30 30 30 30 30 30 30 30 31` |
| `22 F1 89` | `62 F1 89 30 30 2E 30 31 2E 30 30` |
| `22 01 00 01 01` | `62 01 00 2E E0 01 01 00 00 00 2A` |
| `22 01 00 DE AD 01 01` | `62 01 00 2E E0 01 01 00 00 00 2A` (unknownDEAD omitted) |
| `22 DE AD` | `7F 22 31` |
| `22 DE AD F3 00` with F300 unassigned | `7F 22 31` |
| `22 01 00 F3 00` with allocated F300 unassigned | `7F 22 31` (explicit dynamic-definition exception) |
| `22 01 00 F3 04` (F304 unallocated/unknown) | `62 01 00 2E E0` (generic unknown-DID omission) |
| `22 01 00 01 00` | `62 01 00 2E E0 01 00 2E E0` (duplicate occurrence preserved) |
| `22 01` or `22` | `7F 22 13` |
| `22 01 00 01 00 01 00 01 00 01 00` (five occurrences) | `7F 22 13` |

### 7.2 Define/append/read/clear — ordered sequence, start with all dynamic slots empty

| Step / request | Expected response / postcondition |
|---|---|
|1 `2C 01 F3 00 01 00 01 02` | `6C 01 F3 00`; F300 references whole0100 |
|2 `22 F3 00` | `62 F3 00 2E E0` |
|3 `2C 01 F3 00 01 01 01 04` | `6C 01 F3 00`; append0101, not overwrite |
|4 `22 F3 00` | `62 F3 00 2E E0 00 00 00 2A` |
|5 `2C 01 F3 00 01 00 00 02` | `7F 2C 31`; position0, earlier six-byte definition unchanged |
|6 `2C 01 F3 01 F3 00 01 02` | `7F 2C 31`; dynamic source prohibited, F301 remains unassigned |
|7 `2C 03 F3 00` | `6C 03 F3 00`; F300 now unassigned |
|8 repeat `2C 03 F3 00` | `6C 03 F3 00`; undeclared supported-range clear remains positive |
|9 `22 F3 00` | `7F 22 31` |
|10 `2C 03 F3 04` | `6C 03 F3 04`; valid clear namespace, no definition allocation for F304 |
|11 `2C 03 01 00` | `7F 2C 31`; not dynamic namespace |
|12 `2C 03` | `6C 03`; clear-all, repeat is also positive |
|13 `2C 02 F3 00 11 00 01` | `7F 2C 12`; memory-address subfunction unsupported |
|14 `2C 01 F3 00 01 00 01` | `7F 2C 13`; incomplete source-range tuple |

For the32-byte/8-range boundary: define F303 with eight repetitions of tuple `01 01 01 04`; request length36 bytes; response `6C 01 F3 03`. Read gives `62 F3 03` plus eight repetitions of `00 00 00 2A`. An append of a ninth identical tuple returns `7F 2C 31` and leaves the32-byte definition intact. Request `22 F3 03 F3 03 F3 03 F3 03` would create137 bytes (`1+4*(2+32)`), so response is `7F 22 14`, never truncated positive.

Updating live0100 to11000 (`2A F8`) through the authorized volatile fixture control changes a previously defined F300=`0100+0101` read to `62 F3 00 2A F8 00 00 00 2A`; it must not change the stored DTC snapshots. Restart clears dynamic slots and live0100/0101 defaults, while preserving committed DTC snapshots/status dataset.

### 7.3 DTC vectors — initial committed dataset revision1

| Request | Expected response |
|---|---|
| `19 01 FF` | `59 01 09 01 00 03` |
| `19 01 01` | `59 01 09 01 00 02` |
| `19 01 08` | `59 01 09 01 00 02` |
| `19 01 00` | `59 01 09 01 00 00` |
| `19 01 80` | `59 01 09 01 00 00` (unsupported bit ignored) |
| `19 02 FF` | `59 02 09 01 23 45 09 0A BC DE 08 11 22 33 01` |
| `19 02 01` | `59 02 09 01 23 45 09 11 22 33 01` |
| `19 02 08` | `59 02 09 01 23 45 09 0A BC DE 08` |
| `19 02 00` | `59 02 09` |
| `19 02 80` | `59 02 09` |
| `19 03` | `59 03 01 23 45 01 0A BC DE 02` |
| `19 03 00` or `19 01` | `7F 19 13` |
| `19 04 01 23 45 01` | `7F 19 12` (snapshot data-read subfunction not selected) |

After an authorized atomic fixture update sets012345 status00 but preserves its capture, `19 01 FF` counts2 and `19 02 FF` omits012345; `19 03` is unchanged. After an explicit dataset replacement with no captures, `19 03` returns exactly `59 03`, not invented record identifiers. These updates are fixture controls, not UDS clear-DTC14.

## 8. Completion and verification boundary

The profile closes data-definition decisions with concrete bounded behavior. It does not close ADA/RemoteDiag sync timeout, functional completion, MCU chunk matching, ISO-TP kernel feasibility or broader diagnostic impact reconciliation. Test vectors here still need implementation/execution with revision/evidence before any Pass claim. References to DP-016/017 should be marked resolved only by the integrating owner after cross-review of the enclosing Diagnostic requirements and this catalog.
