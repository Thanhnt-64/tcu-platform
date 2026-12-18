# Local Diagnostic service — V2

Diagnostic là UDS server của **chính TCU**, chạy trong một process riêng. Luồng là CLI → ADA → RemoteDiag → Diagnostic; request local không mở partial network, không đi CAN/MCU và không reset BBB.

Implementation theo [LOCAL-DIAG-1](../../../docs/swe1/diagnostic-requirements.md) và [catalog LOCAL-DATA-1](../../../docs/swe1/diagnostic-data-catalog.md). Những DID/DTC và giới hạn này là dữ liệu mô phỏng của dự án, không phải cấu hình ECU thương mại hoặc tuyên bố ISO conformance.

## Vai trò của các file

| File | Trách nhiệm |
|---|---|
| [IDiagnosticMgr.h](interface/IDiagnosticMgr.h) | Native binder API trait `tcu.diagnostic`, service ID `0x1301` |
| [DiagnosticMgr.h](service/include/DiagnosticMgr.h), [DiagnosticMgr.cpp](service/src/DiagnosticMgr.cpp) | Process bootstrap, đọc trusted caller từ Runtime, gọi business state |
| [DiagnosticState.h](service/include/DiagnosticState.h), [DiagnosticState.cpp](service/src/DiagnosticState.cpp) | UDS parser/catalog, dynamic definitions, DTC state và transaction boundary |
| [diagnostic_state_test.cpp](tests/diagnostic_state_test.cpp) | Golden byte vectors, bounds, rollback, restart, concurrent views và corrupt-store recovery |

State được bảo vệ bằng một mutex. Mỗi request đọc dữ liệu và `did_lengths` từ cùng snapshot; admin mutation chỉ công bố state mới sau khi SQLite COMMIT thành công. Dynamic DID definitions chỉ giữ ordered source references trong RAM; đọc lại lấy current source values. Không Singleton, không gộp implementation vào RemoteDiag.

## Protocol đã triển khai

- `0x22`: F190, F189, 0100, 0101 và dynamic F300..F303; tối đa 4 DID occurrences, giữ duplicate/order, bỏ ordinary unknown DID khi còn record hỗ trợ. Allocated dynamic DID chưa define trả NRC31, kể cả request trộn static.
- `0x19`: subfunctions 01/02/03, availability `09`, format `01`; status mask lọc bằng bitwise AND. 03 chỉ liệt kê các snapshot association thật, không phát snapshot payload.
- `0x2C`: define/append01 và clear03. Mỗi slot tối đa 8 ranges / 32 bytes; rejected append không đổi định nghĩa cũ. Clear namespace F200..F3FF rộng hơn define allocation F300..F303. Không define-by-memory02.
- Profile chỉ default session. Những SID khác trả NRC11 dưới physical addressing. SPRMIB và functional NRC suppression theo SRS; `suppressed:true` là internal routing outcome, không phải positive UDS PDU giả.
- Request tối đa 64 bytes, positive PDU tối đa 128 bytes. Kiểm format/unsupported subfunction trước provider/storage readiness. Provider không sẵn sàng hoặc kho hỏng trả typed platform error, không bịa NRC cho storage failure.

## API và quyền

Semantic request chung có `api_major:1`, `request_id` dài 1..64 printable ASCII, `operation`, `call_deadline_mono_ns` là absolute monotonic nanoseconds dạng decimal string. Runtime xác thực role/instance; role không lấy từ JSON body.

`Execute` chỉ cho **DIAG_BRIDGE**; thêm `target:"CURRENT_TCU"`, `addressing:"PHYSICAL"|"FUNCTIONAL"`, `uds_hex` uppercase không khoảng trắng. Reply giữ request ID/source, `error`, `uds_hex:null|string`, `suppressed`, `fixture_revision`, `live_revision` và `did_lengths`. Bốn static lengths cố định; dynamic lengths có thể thay sau define/clear. RemoteDiag/ADA dùng metadata cùng snapshot để kiểm cấu trúc raw PDU.

Các controls dưới đây chỉ cho **TEST_ADMIN**, tách khỏi UDS:

| Operation | Input / kết quả |
|---|---|
| GetState | Trả `ready`, `revision`, complete `dataset`, `live`, giới hạn và tên recovery backup hiện tại; không thay state |
| GetCapabilities | Như summary GetState, không trả full dataset; DIAG_BRIDGE cũng có quyền read-only |
| SetLiveFixture | `expected_live_revision`, `supply_voltage_mv:0..65535`, `boot_counter:0..4294967295`, optional `quality:"GOOD"|"NOT_READY"`; update volatile, tăng live revision |
| ReplaceDtcDataset | `expected_revision`, complete `dataset`; CAS conflict trả REVISION_CONFLICT, validation lỗi giữ bản cũ, existing capture cùng key phải bất biến |
| ResetFixture | Cùng CAS/schema; cho phép thay cả test scenario, reset live defaults và clear dynamic RAM sau successful durable commit |
| ConfigureFaults | `fail_next_commit:bool`; injected pre-commit failure trả STORAGE_ERROR, rollback giữ committed dataset trước đó |

Dataset schema: `{schema_version:1,catalog_version:1,revision?:nextRevision,dtcs:[...]}`. Bắt buộc đủ ba DTC `012345`, `0ABCDE`, `112233`, không duplicate/unknown code. Mỗi entry có `status` thuộc 00/01/08/09 và `captures` tối đa 4. Capture là `{number:1..254,catalog_version:1,fixture_revision:positiveInteger,fields:{"0100":"fourHexDigits","0101":"eightHexDigits"}}`. Number unique trong DTC; fields và metadata được giữ bất biến nếu key vẫn tồn tại. Nếu có `dataset.revision`, nó phải bằng expected revision + 1; có thể bỏ field này để server gán next revision.

## Persistence, thời gian và recovery

`TCU_DIAG_STATE_DIR` phải được cấu hình rõ. Kho mới chỉ seed revision1 khi thư mục thật sự trống; file tồn tại nhưng rỗng/hỏng không được tự ghi defaults. SQLite lưu một validated JSON dataset, tối đa 16384 bytes, với synchronous FULL và durable transaction. Dynamic definitions/live fixture không persist qua restart; injected DTC statuses/captures có persist.

Main database và từng SQLite sidecar được kiểm regular-file và tối đa 1 MiB trước load; `max_page_count` được đặt/read-back để bound live database. SQLite length/SQL limits và progress callback mỗi 1000 VM steps kiểm processing deadline/Stop. Handler dùng deadline sớm hơn giữa caller deadline và 100 ms từ admission; busy timeout 20 ms. Đây là healthy-load target, không phải hard real-time guarantee cho OS/fsync bị stall. Nếu deadline hết sau một commit đã xảy ra, caller phải query revision để đối chiếu, không tự replay mutation.

Kho NOT_READY chỉ được reinitialize bởi `ResetFixture` có `expected_revision:0`, valid revision1 dataset và **`confirm_reinitialize:true`**. Original database/sidecars được rename sang `.quarantine-*`; failed replacement được giữ `.reset-failed-*`, original được phục hồi nếu recovery thất bại. Không silently xóa corruption evidence. Tối đa 16 recovery artifacts, mỗi attempt dành trước 8 slots; hết headroom trả RESOURCE_EXHAUSTED để operator dọn sandbox có chủ đích. Controls này chỉ tác động thư mục test đã cấu hình, không thực hiện UDS reset hay thay phần cứng.

## Build và kiểm tra unit

Ở repo root, `make build-diagnostic-v2` tạo `build/v1/diagnostic-service` cùng các service của chuỗi. Process argv1 là native Driver port; cần auth environment của common Runtime và `TCU_DIAG_STATE_DIR`. Root quản lý launcher/build chung; [checkpoint V2](../../../docs/project/diagnostic-v2-progress.md) giữ trạng thái tích hợp.

Standalone business unit test:

```sh
g++ -std=c++17 -O0 -g -Wall -Wextra -Wpedantic -Werror \
  -IsourceCode/third_party/nlohmann/include \
  -IsourceCode/services/diagnostic/service/include \
  -Ibuild/deps/sqlite/include \
  sourceCode/services/diagnostic/service/src/DiagnosticState.cpp \
  sourceCode/services/diagnostic/tests/diagnostic_state_test.cpp \
  -pthread -l:libsqlite3.so.0 -o build/v1/diagnostic-state-test
build/v1/diagnostic-state-test
```

Trên host đã có SQLite development package, có thể thay include/lib bằng cấu hình host. Unit này truyền trusted role vào private business boundary để kiểm state machine; nó **không thay** authenticated IPC integration từ independent tester.

## Trace và evidence của module

| Requirement group | Implementation | Unit observation |
|---|---|---|
| SWE-DIAG-001..007 /026 | Handle, Execute, Wire | Role/target rejection, unsupported services, physical/functional suppression, malformed-format precedence |
| SWE-DIAG-008..011 / SWE-DATA-001..004 | ReadDid, Source | Static/mixed/duplicate vectors, undefined dynamic, coherent lengths, response overflow và valid zero values |
| SWE-DIAG-012..016 / SWE-DATA-005..010 | Dynamic, definitions | ASCII slices, whole-scalar rule, atomic invalid append, 8-range/32-byte bound, clear namespace, volatile restart |
| SWE-DIAG-017..021 / SWE-DATA-011..014 | Dtc, Reload | All selected DTC vectors/masks, stored snapshot enumeration, committed snapshots during concurrent writer/reader |
| SWE-DIAG-022..025 / SWE-DATA-015..020 | ValidateDataset, Commit, Recover | Twelve captures, invalid dataset/immutable capture rejection, CAS, fault rollback, restart persistence, corrupt/oversize failure and explicit recovery |

Business unit build và execution đã PASS với C++17 / warnings-as-errors trên Cloud, sau file/progress hardening. Independent process/IPC, kernel hoặc whole-system acceptance có evidence riêng do root/tester quản lý; module tự kiểm không được gọi là independent review.
