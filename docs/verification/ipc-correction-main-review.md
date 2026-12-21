# IPC correction — main-agent direct review

Reviewer: main agent (`/root`), cũng là integrator/author của support/build và production fixes. Đây là direct/self-review, không gắn nhãn independent review. Independent tester có [report riêng](ipc-correction-verification.md); user chưa accept corrected source. Base để so sánh là published7174bc1, không rewrite lịch sử đó.

## 1. Đối chiếu yêu cầu user

| User finding | Kiểm trực tiếp trong diff/source | Kết quả |
|---|---|---|
| MCU bị nén statements/blocks trên một dòng | Root .clang-format; format-check quét64owned C++files; MCU manager/interface/transport/tests đã format | Đã sửa |
| Cần style/skill/hook dùng chung | SKILL.md +AGENTS reference, Hook.md, quality.mk và executable precommit; code formatter loại trừ binderSocket/vendor | Đã có wiring; hook Git local được kích hoạt bằng make install-hooks khi chốt correction |
| MCU/Diagnostic thiếu API implementations | IMCUMgr/IDiagnosticMgr có pure virtual business methods, concrete native Proxy/Stub và .cpp codecs/dispatch. Consumers resolve Api và gọi method thật | Đã sửa |
| V1/V2 thành hai implementation | Xóa IADAV1/ADAV1Mgr/IRemoteDiagV1/RemoteDiagV1; một ADAMgr/RemoteDiagMgr và một build/run/test entrypoint hiện hành | Đã sửa; stable test/profile IDs giữ để trace |
| common thành runtime khác | Xóa Runtime/Call/IJsonService/generic operation string Invoke; support không có socket/process/registry/dispatcher; native Binder/Driver sở hữu IPC | Đã sửa |
| nlohmann tự thêm | Xóa vendored header/license/build references; không replacement JSON DOM. SQLite/downloader cũng bỏ, inventory ghi existing OpenSSL/Asio rõ ràng | Đã sửa; không cài runtime dependency mới |

Format-only equivalence được main kiểm bằng cách lấy23file tại HEAD, chạy đúng formatter rồi so byte với current file: toàn bộ ConfigMgr declarations và MCU CanTransport/KernelCanTransport headers/sources +existing transport tests khớp. ConfigMgr syntax check pass; không dùng task cleanup để fill business skeleton.

## 2. Lần theo call path thật

Main đọc [C++ CLI](../../sourceCode/tools/diagnostic_cli.cpp), [ADA binding](../../sourceCode/services/ada/interface/IADAMgr.cpp), [ADAMgr](../../sourceCode/services/ada/service/src/ADAMgr.cpp), [Remote binding](../../sourceCode/services/remotediag/interface/IRemoteDiagMgr.cpp), [RemoteDiagMgr](../../sourceCode/services/remotediag/service/src/RemoteDiagMgr.cpp), [MCU binding](../../sourceCode/services/mcu/interface/IMCUMgr.cpp), [Diagnostic binding](../../sourceCode/services/diagnostic/interface/IDiagnosticMgr.cpp) và native build adapter.

CLI tạo native Process/Binder → getService<ADAApi>() → ADAProxy.Execute → native transact/Driver/ADAStub → ADAMgr.Execute. ADA gọi typed RemoteDiagApi; local Remote gọi typed DiagnosticApi, external Remote gọi typed MCUApi. Mỗi service có runService composition root riêng. Client link public interface object, không peer manager. Không có đường generic JSON RPC để bypass interfaces mới.

Main chạy C++CLI qua separate processes cho CURRENT_TCU VIN/define/read và external ECU_A VIN. Independent tester kiểm thêm direct Remote Execute/Close local/external và full assertions. External path có CAN frame trace; local path kiểm zero PN/CAN. Chi tiết reports trong verification, không coi việc source có Proxy là đủ runtime proof.

## 3. Concurrency/lifecycle/bounds đã đọc

- Native business executor cho RPC, MainLooper/InputMgr riêng cho peer events; callback weak-owner, bounded coalescing, deactivate/quit/join. Sync response không bị chuyển thành observer events.
- ADA mutex chỉ bảo vệ FIFO/ownership/accounting, unlock trước downstream calls. Một active/eight waiting; owner loss và Stop đánh thức queue/cancel active Remote request. Remote giữ context read lock nhưng không giữ global admission mutex qua RPC; metadata/cleanup locks tách rõ. MCU unlock domain mutex cho transport I/O; Diagnostic cung cấp coherent reads và CAS mutations.
- Separate tester/receive/MCU deadlines và cleanup/reply reserve. Native resolve lẫn transact nhận remaining budget. Early cancel/lost Begin giữ stable operation identity; không retransmit diagnostic request. Remote chưa thả uncertain admission slot khi queued Begin còn có thể admit.
- MCU Header64byte được encode/decode offset/big-endian explicit, không memcpy C++struct. Transfer/source/offset/length/flags/cursor và whole-PDU credits được giữ. Remote chỉ ghép API chunks, không ghép CAN ISO-TP lần hai; giữ verified partial prefix khi timeout/error.
- DTO string/blob/count/enum có giới hạn và reject trailing bytes; native control cap và per-result/PDU/record quotas được giữ. Auth registry/replay và Diagnostic snapshot/quarantine đều bounded.
- Diagnostic binary commit chỉ publish memory/ACK sau file fsync/rename/directory fsync; precommit errors giữ old bytes/revision, postrename ambiguity latch NOT_READY. Corrupt store không tự reseed; recovery explicit và bounded forensic evidence. Dynamic DID/live fixture RAM, DTC/captures durable.

Đây là review trên engineering profile hiện tại, không chứng minh mọi interleaving, arbitrary caller model hoặc hard real-time syscall latency. DP-015/Ethernet chưa được mở rộng trong correction.

## 4. Findings và sửa producer

| Finding | Sửa và kiểm chứng |
|---|---|
| New Stub auth exception bị native base catch thành InternalError | Catch AuthenticationError ở cả4Stub → PermissionDenied; native role/replay/tamper tests pass |
| Service có thể publish trước validate credential config | create gọi InstanceId trước manager publication; startup thiếu config không READY |
| Flat Types.h bị include-path collision trong build đầu | Mỗi target có own public include trước peer public dirs; full build warnings-as-errors pass |
| External Remote BootBytes xác nhận lowercase UUID rồi gọi uppercase-only ParseHex | Chuyển validated nibble sang uppercase trước decode; C++CLI external và full external suite pass |
| Periodic TesterPresent call cộng20ms làm tổng120ms, MCU ceiling100ms | Budget80+20ms reserve; targeted long response và full external trace có3E80, không nới assertion/deadline |
| Native buildcopy thiếu upstream examples/tools cho full regression | Adapter copy đầy đủ required upstream test sources; marker buộc vào pin+adapter hash để patch thay đổi được rebuild |

Tester giữ attempt1 FAIL và các harness migration corrections có contract evidence; không xóa history hoặc sửa assertion để tạo PASS.

## 5. Verification gate

Main đã chạy fresh full build, format/architecture/spec/diff checks, Config declarations, Diagnostic state/sync-fault units, injected kernel transport, realUDP STmin và ADA validation units. Native upstream regression đã PASS đầy đủ (Looper/transport/protocol/RPC/Driver/process/subscription/rebind/shutdown/logging và14tooltests). Startup thiếu trusted config cả4service đã được thực thi và đều từ chối trước READY. Final frozen fast17groups, external18groups/19IDs và actual420.7s expiry đã PASS,239file hashes không đổi; [current verification](ipc-correction-verification.md) là authority cho executed results.

Kernel SocketCAN actualwire vẫn BLOCKED nếu host thiếu AF_CAN/vcan. User review, BBB, soak, whole-SWE và ISO conformance không được đánh PASS từ correction này. Main chấp nhận correction trong phạm vi engineering profile đã kiểm: native interfaces/dependency/layout/format đã đối chiếu trực tiếp; fresh regression và frozen hashes đã lưu. User review vẫn pending, kernel/Ubuntu/BBB acceptance vẫn là task riêng. Final hook/diff/spec checks là gate trước local commit, không thay review này.

Main đọc thêm BeginTransfer: `auto args=supplied; auto& branches=args.branches` và sort trước Fingerprint, nên concern về branch order đã được loại trừ bằng source inspection; không giữ redundant sorting patch hoặc ghi thành producer bug. Tester bổ sung kiểm reversed two-bus replay/no retransmission. Final shutdown test có thể nhận native Unavailable khi Driver mất service; harness đã phải phân loại đúng native kind/status thay vì string exception của runtime cũ. Các bounds/termination assertions vẫn giữ nguyên.

Main checks có [sanitized evidence](evidence/ipc-correction-main-checks.json) với command/log hashes. Host chạy kiểm thử là Debian13.7/Linux6.18.64 x86_64, GCC14.2/OpenSSL3.5.7; target Ubuntu/BeagleBone Black chưa được chạy trong các host tests này. Target OS requirement không tự đổi theo Cloud host.
