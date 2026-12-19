# Local Diagnostic service

Internal IPC hiện hành không dùng Auth/HMAC/credential/role ACL theo user. [Profile](../../../docs/architecture/internal-ipc-profile.md) giữ native-session ownership và business guards; rebuild clients/services cùng nhau. Các report lịch sử bên dưới chỉ áp dụng revision được ghi.

Diagnostic là UDS server của chính TCU, chạy một process riêng. Luồng CLI → ADA → RemoteDiag → Diagnostic không mở partial network hoặc CAN. Implementation hiện hành theo [LOCAL-DIAG-1](../../../docs/swe1/diagnostic-requirements.md) và [catalog](../../../docs/swe1/diagnostic-data-catalog.md); values là simulated fixtures, chưa claim ISO conformance.

| File | Trách nhiệm |
|---|---|
| [Types.h](interface/Types.h) | Public C++ DTOs, enum errors/addressing/quality và bounds |
| [IDiagnosticMgr.h](interface/IDiagnosticMgr.h), [IDiagnosticMgr.cpp](interface/IDiagnosticMgr.cpp) | Business methods, native ServiceProxy/ServiceStub, bounded binary payload codecs, Api0x1301/name tcu.diagnostic |
| [DiagnosticMgr.cpp](service/src/DiagnosticMgr.cpp) | Native Binder construction/create, verified CurrentCaller scope và process bootstrap |
| [DiagnosticState.cpp](service/src/DiagnosticState.cpp) | UDS/catalog, coherent RAM state, CAS/immutable captures và durable snapshot |
| [diagnostic_state_test.cpp](tests/diagnostic_state_test.cpp) | Pure DTO goldens, persistence, corruption, concurrent read/write và resource limits |
| [diagnostic_sync_fault_test.cpp](tests/diagnostic_sync_fault_test.cpp) | Actual syscall failure positions bằng linker fsync wrapper, không production test hook |

Public headers đặt trực tiếp trong interface/. Không có transport/registry/dispatcher thứ hai. Native binderSocket giữ framing/routing/correlation/executor/lifecycle; Stub decode bounded plain payload và lấy native caller context qua support/CallerContext.h rồi gọi business method. Authentication/role gate đã gỡ theo user; business/schema/CAS/deadline checks giữ nguyên. Composition root là service/src/main.cpp, bootstrap native `ipc::rpc::runService` với16 business threads và concurrent dispatch; business state vẫn đồng bộ bằng một mutex.

## Contract và quyền

RequestContext gồm api_major u16=1, request_id 1..64 printable ASCII bytes, call_deadline_mono_ns i64 absolute monotonic nanoseconds. Các request kế thừa context; không có operation string/generic Invoke. Result giữ request_id/source CURRENT_TCU/error/detail/fixture_revision/live_revision/did_lengths từ cùng business lock/snapshot. Errors là enum trong Types.h; storage failure không được chuyển thành NRC.

| Native operation ID / method | Typed input/output và quyền |
|---|---|
|1 Execute | ExecutionRequest(target CURRENT_TCU, Addressing Physical/Functional, uds_request Bytes≤64) → ExecutionResult(uds_response Bytes≤128, suppressed bool). Chỉ DIAG_BRIDGE |
|2 GetCapabilities | RequestContext → CapabilitiesResult(ready/reason/recovery_backup/profile_id/limits/live). DIAG_BRIDGE hoặc TEST_ADMIN |
|3 GetState | RequestContext → StateResult(capabilities + dataset). Chỉ TEST_ADMIN |
|4 SetLiveFixture | expected_live_revision/supply_voltage_mv u16/boot_counter u32/Quality Good hoặc NotReady → Result. Chỉ TEST_ADMIN; volatile CAS |
|5 ReplaceDtcDataset | expected_revision + Dataset → Result. Chỉ TEST_ADMIN; immutable same-key captures |
|6 ResetFixture | Replacement + confirm_reinitialize bool → Result. Chỉ TEST_ADMIN; reset toàn scenario/live/dynamic sau durable commit |
|7 ConfigureFaults | fail_next_commit bool → Result. Chỉ TEST_ADMIN; one-shot precommit fault |

Dataset có schema_version/catalog_version u16=1, revision u64 và vector đúng ba DTC. Revision0 trong fixture request nghĩa là next revision; nonzero phải bằng expected+1. Stored revision positive. DTC code u32 chỉ nhận012345/0ABCDE/112233; status u8 thuộc00/01/08/09; tối đa4 captures mỗi DTC. Capture gồm number u8 trong01..FE, catalog_version1, fixture_revision positive và fixed arrays2/4 bytes của0100/0101. Array lengths được bảo đảm bằng C++ type/wire layout. Captures được sort theo number; DTCs sort theo code. Same-key capture metadata/bytes bất biến với Replace; Reset có thể thay toàn scenario.

## Behavior và persistence

Một mutex bảo vệ mọi mutable state và metadata phản hồi. 22 hỗ trợ bốn static DIDs và F300..F303, tối đa4 occurrences, giữ duplicate/order và ordinary unknown omission. Allocated dynamic DID chưa define trả31 kể cả mixed22. 2C01 append static references nguyên tử, tối đa8 ranges/32bytes; numeric scalar chỉ whole-value, ASCII cho phép substring. 2C03 clear namespace F200..F3FF hoặc clear-all, idempotent. 19 hỗ trợ01/02/03, mask09/format01;03 chỉ trả identifiers của captures đã lưu thật. SPRMIB chỉ suppress positive; functional NRC suppression giữ13/14. Format/subfunction được kiểm trước provider/store readiness. Provider NotReady trả typed BackendUnavailable cho valid live reads, static VIN/software vẫn đọc được.

`TCU_DIAG_STATE_DIR` phải cấu hình rõ. Thư mục mới thật sự trống mới initialize revision1. `diagnostic.bin` là bounded binary snapshot gồm magic, service dataset codec và SHA-256 checksum qua existing support utility. File phải regular/no-follow, nonempty và≤16384bytes trước allocate/load. Không implicit reseed corrupt/unreadable/missing store. Dataset và metadata đều validate trước phục vụ19. Live fixture/dynamic references chỉ RAM, reset về defaults/empty sau restart; committed DTC/captures giữ qua restart.

Commit ghi một staging file cố định `.diagnostic.pending` (0600/exclusive/no-follow), fsync file, atomic rename rồi fsync directory. Chỉ công bố memory view/ACK sau successful directory sync. Injected fault hoặc write/file-sync/rename failure trước rename giữ old file/revision. Directory-sync failure sau rename trả OutcomeUncertain, latch NOT_READY và yêu cầu explicit recovery; không rollback giả hoặc ACK. Deadline được kiểm trước mutation/rename; nếu native caller timeout sau commit thì cần query revision, không tự replay. Admission cap100ms không là hard real-time guarantee cho filesystem syscall bị stall.

NOT_READY chỉ recovery bằng ResetFixture(expected_revision0, valid revision1 dataset, confirm_reinitialize=true). Original regular file được hardlink sang diagnostic.bin.quarantine-<monotonic>; atomic replacement không sửa original evidence. Tối đa16 quarantine files, mỗi file≤16384bytes; staging chỉ một tên cố định. Oversized/nonregular original hoặc artifacts yêu cầu operator cleanup sandbox có chủ đích, trả ResourceExhausted. Precommit fault xảy ra trước tạo evidence/staging và giữ exact old bytes. Không xóa evidence tự động. Stale staging sau crash chỉ được dọn khi committed file đã validate thành công.

## Kiểm tra

Root quản lý native binder build adapter và integration executable. Unit tests dùng support/BinaryCodec.cpp, Utilities.cpp và interface codec, host OpenSSL đã có của authentication; không thêm runtime library. Dùng adapted binder headers ở build/diagnostic/binder-source và Asio ở build/deps/asio/include. Ví dụ sau build adapter:

```sh
g++ -std=c++17 -O0 -g -Wall -Wextra -Wpedantic -Werror \
  -ffunction-sections -fdata-sections -IsourceCode \
  -IsourceCode/services/diagnostic/interface \
  -IsourceCode/services/diagnostic/service/include \
  -Ibuild/deps/asio/include \
  -Ibuild/diagnostic/binder-source/framework/application/include \
  -Ibuild/diagnostic/binder-source/framework/logging/include \
  -Ibuild/diagnostic/binder-source/framework/protocol/include \
  -Ibuild/diagnostic/binder-source/framework/rpc/include \
  -Ibuild/diagnostic/binder-source/framework/runtime/include \
  -Ibuild/diagnostic/binder-source/framework/transport/include \
  sourceCode/services/diagnostic/service/src/DiagnosticState.cpp \
  sourceCode/services/diagnostic/interface/IDiagnosticMgr.cpp \
  sourceCode/support/BinaryCodec.cpp sourceCode/support/Utilities.cpp \
  sourceCode/services/diagnostic/tests/diagnostic_state_test.cpp \
  -Wl,--gc-sections -pthread -lcrypto -o /tmp/diagnostic-state-test
/tmp/diagnostic-state-test
```

Để chạy actual sync-failure test, thay test source thành diagnostic_sync_fault_test.cpp và thêm `-Wl,--wrap=fsync`; dùng output riêng. Linker garbage collection chỉ loại native proxy/auth functions không dùng trong pure DTO unit; test không giả native IPC. Process/authenticated IPC regressions do root/tester chạy riêng. Formatter dùng root .clang-format/clang-format18.1.8. [Checkpoint](../../../docs/project/ipc-correction-progress.md) ghi executed checks và review status.

| Requirements | Implementation/test observation |
|---|---|
| SWE-DIAG-001..007/026 | Typed admission, verified role, target/bounds, suppression và malformed precedence |
| SWE-DIAG-008..011; SWE-DATA-001..004 | Static/mixed/duplicate vectors, dynamic undefined exception, coherent response/lengths, overflow |
| SWE-DIAG-012..016; SWE-DATA-005..010 | Atomic append/clear,8ranges/32bytes, scalar/ASCII rules, RAM restart |
| SWE-DIAG-017..021; SWE-DATA-011..014 | All01/02/03 vectors, masks, actual stored capture identifiers, concurrent old/new views |
| SWE-DIAG-022..025; SWE-DATA-015..020 | CAS writers, immutable captures, restart, corrupt/checksum/oversized recovery and pre/post-rename sync errors |
