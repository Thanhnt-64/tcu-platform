# Diagnostic V1 — checkpoint để tiếp tục sau credit reset

> Historical checkpoint. Để resume công việc hiện tại, đọc [IPC correction checkpoint](ipc-correction-progress.md); không rerun commands cũ trên source đã thay binding.

Status: **SIMCAN V1 code/test + bàn giao hoàn tất; publication xác minh bằng Git remote, chưa whole-spec acceptance**. Checkpoint này được root cập nhật theo yêu cầu user lưu process. Đây là file tiếp tục công việc; không thay spec hoặc verification evidence chi tiết.

## Mục tiêu và authorization còn hiệu lực

User yêu cầu code V1 MCU, RemoteDiag và ADA thông luồng đúng spec; chia ba coder + một tester, root điều phối. Sau khi hoàn tất phải push. Mỗi đợt push đúng một commit mới, chỉ gộp/amend phần chưa publish, không rewrite shared history hoặc merge master.

Repo /workspace/tcu-platform, branch project-setup. Remote publication cuối xác minh là d8f17b2 (Remote draft); local HEAD trước V1 là d652c7c (ADA draft chưa push). Kiểm tra git log/status/ls-remote trước khi gộp/push vì user cũng đang dùng VS Code Remote SSH cùng workspace.

## Source hiện có và trách nhiệm

| Phần | Files / trạng thái |
|---|---|
| Shared runtime root | sourceCode/common/v1/Rpc.hpp/.cpp, Client.cpp; HMAC request/reply, role/instance trusted context, absolute RPC budget gồm resolve; build và auth smoke PASS |
| Native dispatch adaptation root | tools/prepare_v1_binder.py; pin085a152, copy nguồn vào ignored build/v1/binder-source rồi áp optional concurrency/worker/resolve timeout. Submodule gốc giữ sạch. Default legacy serial2workers; V1 concurrent16 (client2). Native rpc_test/driver_test PASS |
| MCU coder | sourceCode/services/mcu/** + sourceCode/simulators/ecu_simulator.py; engine PN/transfer/record/ACK/guard đã compile/link. SIMCAN framebus qua UDP có actual SF/FF/CF/FC. Kernel SocketCAN backend chưa implement/không khả dụng ở Cloud, profile đó NOT_READY |
| Remote coder | interface/IRemoteDiagV1.h, service/include/RemoteDiagV1.h, src/RemoteDiagV1.cpp; binary64record validation, complete/partial assembly, continuation/cancel/close, bounded resource/context lifetime; build PASS |
| ADA coder | interface/IADAV1.h, service/include/ADAV1Mgr.h, src/ADAV1Mgr.cpp, UdsValidation.h/tests; FIFO8+1, PN retry, session prep, response/NRC78 validation, functional policies; build PASS |
| Independent tester | tools/check_diagnostic_v1.py, docs/verification/diagnostic-v1-verification.md; runner có independent64byte record decoder + actual full-process cases. Các coder cũ từng bị usage limit; root tiếp quản sửa producer sau evidence tester |

## Kết quả kiểm thử gần nhất

Latest source change: root self-review bổ sung `MCUMgr::Impl::~Impl` gọi transport.reset() trong destructor body, join raw-this CAN reader trước reverse destruction của maps/mutex. Không reset trong Stop khi Invoke TX còn sống. Build PASS; full suite saufix lần10 exit0, strict active-RX shutdown11 yêu cầuMCUexit0 cũngPASS. Final reports + sourcehashes đã cập nhật và tester đã freeze runner/kếtthúc.

**Full healthy-load suite exit0**:18PASSgroups bao phủ19caseIDs,5PARTIAL(DV1-17/19/21/22/24),KERNEL-CAN BLOCKED. Không FAIL. Report `/workspace/scratch/diagnostic-v1-final-report-attempt10.json`; artifact tương ứng `diagnostic-v1-final-artifacts-attempt10`. Opt-in capacity cache report `diagnostic-v1-capacity-attempt4.json` kiểm1024network IDs/1025th rejection. Local CURRENT_TCU explicit unavailable/zeroCAN đã thêmDV1-03 và isolated rerun8 PASS. Sanitized reports + source hash manifest đã lưu tại docs/verification/evidence/.

Đã sửa các producer bugs: MCU ReadChunk bounded wait bình thường trảNO_DATA27 (actual expiry mới7), ADA SendMaintenance absolute ceiling100ms không cộng20ms, downstream native TCP_NODELAY2đầu, Remote read allowance1040ms tính resolution/delivery mà không dời overall deadline. Debug timing logs không chứa payload/credentials. Long4095byte vàpartial512byte+timeout PASS, actual3E80 xuất hiện đúng. Failed long attempt4 xảy ra khi root compile hai regression builds tranh quota2CPU; giữ failurehistory, healthy retest không nớiSTmin/window.

Native adaptation v2 transport_test/rpc_test/driver_test exit0; Config/Remote/ADA declaration checks +legacyADA smoke PASS. Root launcher VIN/functional/long/localUnavailable smoke PASS. Validator unit PASS. Auth/legacyRemote finalcheck exit0/PASS. [Verification MD](../verification/diagnostic-v1-verification.md) là current test status authority; không suy5PARTIAL thànhwholeSWE verified.

## Lệnh tiếp tục

Standalone Asio1.30.2 headers đã copy từ /tmp sang ignored **build/deps/asio/include** để credit/runtime resume không phụ thuộc /tmp. Root Make tự chọn cache này nếu tồn tại. Nlohmann3.11.3 vendored với MIT license, SHA256 header9bea4c8066ef4a1c206b2be5a36302f8926f7fdc6087af5d20b417d0cf103ea6; OpenSSL development library có sẵn. Nếu toàn bộ ignored build mất, cần phục hồi Asio đúngversion trước build.

```sh
make -j2 build-diagnostic-v1
python3 tools/check_diagnostic_v1.py --build-dir build/v1 --driver build/v1/binder/driver --simulator sourceCode/simulators/ecu_simulator.py --report /workspace/scratch/diagnostic-v1-report.json --fail-fast
make test-v1-rpc
python3 tools/check_specs.py
```

Binaries build/v1/mcu-service, remotediag-service, ada-service, v1-client; nativeDriver build/v1/binder/driver. Actors env TCU_V1_ID + TCU_V1_AUTH_JSON={actor:{role,instance,key}}; CLI stdinJSON/stdoutJSON. Tester sinh ephemeral randomkeys; không commit/key/log credential. MCU admin API ConfigureFaults/GetStats và semantic envelope theo MCU ICD. Startup argv1DriverPort, TCU_MCU_TRANSPORT=simcan + TCU_SIMCAN_PORT.

## Working profile / phần cần mô tả rõ

SIMCAN-USERSPACE-V1 là adapter test riêng vì Cloud CapEff/Bnd0 và AF_CAN errno97. Không claim kernel CAN_ISOTP/vcan hoặc MCU-SIM-1 transport requirements đã verify. Transport-kernel implementation và test vẫn là gap phải báo đúng.

ADA:22F190 functional FIRST_POSITIVE;19 01/02/03 functional COLLECT_UNTIL_TIMER. F1A0/F1A2 long4095 dùng whole-PDU receive window5s (ISO-TP STmin5ms mất~3s), F1A1pending78 P2*2s. Long fixtures fresh1003 prep, maintenance3E80 nếu cần2s, cleanup reserve650ms và quietguard250ms. Đây là engineering V1 profile, chưa biến mọi DP thành user baseline.

LOCAL CURRENT_TCU chưa có Diagnostic product service, trả BACKEND_UNAVAILABLE; không giả chuyển local qua MCU. Per-call bounds/lease lifecycle/record validation đã có coverage trong verification; các PARTIAL vẫn cần test bổ sung. Publish README/trace/evidence phải phân biệt PASS/FAIL/NOT_RUN/BLOCKED và implementation gaps.

## Publication và công việc tiếp theo

- Tester đã kết thúc; reports/sourceSHA256manifest ở docs/verification/evidence. Root auxiliarychecks, launcher, structural/whitespace đã PASS. Native pin085a152 sạch. Không cần rerun suite nếu source không đổi.
- User authorize push đúngmộtcommit. Trước publication, remote verified d8f17b2; các local d652c7c/WIP cần gộp thànhmộtcommit atopmốcđó. **Nếu file này đã nằm trong commit trên remote thì bước gộp/push đã xong**, không chạy lại reset hoặc amend published history. Xác minh bằng git log/status/ls-remote.
- Không force-push/merge master. Git history/remote là publication authority; không tạo thêm commit chỉ để chép SHA vào chính checkpoint.
- User review V1 code/policy/deviations tiếp theo; TASK-036 kernelbackend và TASK-037 localDiagnostic chưa triển khai. Selected profile không tự baseline/Accepted; retain5PARTIALcase limitations.

## Nếu bị ngắt ngay lúc bàn giao

Đọc file này + verification current summary; `git status --short`, `git log -4 --oneline`, `git ls-remote origin refs/heads/project-setup`. Nếu publish đã thành công thì không tạo thêm commit chỉ đổi checkpoint; Git history/remote là authority. Không rerun whole suite khi source không đổi và evidence đã đầy đủ. Nếu có failure mới thì ghi context/source/test tương ứng trước sửa.
