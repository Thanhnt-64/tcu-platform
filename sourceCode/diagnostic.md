# Diagnostic — build, chạy và đọc code hiện hành

Chỉ có một bộ source hiện hành. V1/V2 là các mốc Git và báo cáo kiểm thử trước đây. Sau review của user, bốn service dùng interface typed theo mẫu ADA và native binderSocket; không chọn implementation bằng version suffix.

## Build

Cần C++17, Make, Python3, standalone Asio và OpenSSL/libcrypto development headers của host. [Dependency inventory](DEPENDENCIES.md) ghi mục đích từng dependency. Build không tải hoặc cài thêm thư viện.

```sh
git submodule update --init --recursive
make -j2 build-diagnostic
```

Nếu Asio không có ở `/usr/include` hoặc cache `build/deps/asio/include`, truyền `ASIO_INCLUDE=/absolute/path/to/asio/include`. Binary mặc định ở `build/diagnostic/bin/`. Xem [hướng dẫn GNU Make](../docs/build.md) để đổi `BUILD` hoặc cài qua `DESTDIR`.

## Chạy hai luồng

```sh
python3 tools/run_diagnostic.py --uds 22F190
python3 tools/run_diagnostic.py --uds 2C01F30001000102 --uds 22F300
python3 tools/run_diagnostic.py --target ECU_A --uds 22F190
python3 tools/run_diagnostic.py --target GROUP_ALL --functional --uds 1901FF
```

Launcher tạo từng process riêng: native Driver, ADA, RemoteDiag, MCU, Diagnostic và ECU simulator. Nó không tạo/cấp credential; chờ READY và dừng các process khi xong. CLI C++ thật gọi `ADAProxy::Execute`, in text dễ đọc; exit0 khi business thành công, exit2 khi có business error/NRC và exit1 khi lỗi launcher/transport.

CURRENT_TCU đi ADA → RemoteDiag → Diagnostic, không mở PN/CAN. ECU_A/B/C và functional groups đi ADA → RemoteDiag → MCU → ECU simulator. Launcher chọn explicit SIMCAN userspace, truyền CAN SF/FF/CF/FC qua UDP loopback. Đây không phải bằng chứng kernel SocketCAN.

Dynamic DID chỉ sống trong RAM của Diagnostic; nhiều `--uds` trong cùng launcher giữ definitions. Durable DTC snapshot nằm tại `diagnostic.bin` trong artifacts directory được launcher in ra.

Khi chạy riêng từng executable, argv1 là Driver port. User đã gỡ internal authentication: không cần TCU_ID/TCU_AUTH_CONFIG, không HMAC/role gate. [Current IPC profile](../docs/architecture/internal-ipc-profile.md) quy định native caller-session ownership và payload trực tiếp của service, phải rebuild các binaries/clients cùng nhau; existing persisted checksum format giữ nguyên. MCU mặc định kernel; SIMCAN cần TCU_MCU_TRANSPORT=simcan và simulator port.

## Source map

| Module | Public API/binding | Business implementation |
|---|---|---|
| ADA | [IADAMgr.h](services/ada/interface/IADAMgr.h), [ADAApi.h](services/ada/interface/ADAApi.h), [ADAApi.cpp](services/ada/interface/ADAApi.cpp) | [ADAMgr](services/ada/README.md): validate, resolve, FIFO, PN/session/TesterPresent và final result |
| RemoteDiag | [IRemoteDiagMgr.h](services/remotediag/interface/IRemoteDiagMgr.h), [IRemoteDiagMgr.cpp](services/remotediag/interface/IRemoteDiagMgr.cpp) | [RemoteDiagMgr.cpp](services/remotediag/service/src/RemoteDiagMgr.cpp): opaque routing, separate timers, API chunk assembly/ACK/cleanup |
| MCU | [IMCUMgr.h](services/mcu/interface/IMCUMgr.h), [IMCUMgr.cpp](services/mcu/interface/IMCUMgr.cpp) | [MCUMgr.cpp](services/mcu/service/src/MCUMgr.cpp): PN leases, transfer ownership/quota, CAN/ISO-TP transport |
| Diagnostic | [IDiagnosticMgr.h](services/diagnostic/interface/IDiagnosticMgr.h), [IDiagnosticMgr.cpp](services/diagnostic/interface/IDiagnosticMgr.cpp) | [DiagnosticState.cpp](services/diagnostic/service/src/DiagnosticState.cpp): selected 0x22/0x19/0x2C, DID/DTC và atomic binary storage |

`interface/Types.h` của từng module công bố DTO của chính API đó; Proxy/Stub có implementation thật trong `.cpp`. `service/src/main.cpp` chỉ bootstrap bằng native `runService`. Client link public interface objects, không link manager của service khác.

[Thiết kế binding hiện hành](../docs/swe3/diagnostic-design.md) mô tả operation IDs, dispatch và downstream native API additions. Proxy/Stub truyền trực tiếp `ipc::Bytes`. BinderSocket quản lý Process, registry, framing, routing, executor và correlation.

## Kiểm tra

```sh
make review-check
make check-config-declarations
make test-diagnostic-units
python3 tools/check_diagnostic.py --build-dir build/diagnostic/bin --report build/diagnostic/fast-report.json
python3 tools/check_diagnostic.py --build-dir build/diagnostic/bin --external --report build/diagnostic/external-report.json
python3 tools/check_diagnostic.py --build-dir build/diagnostic/bin --only DV2-LONG --long --report build/diagnostic/long-report.json
python3 tools/check_mcu_kernel.py --build-dir build/diagnostic/bin --report build/diagnostic/kernel-host-report.json
```

`--long` chạy thời gian thật khoảng421 giây cho lease120s/tombstone300s/capacity; không build đồng thời khi đo timing. Case IDs DV1/DV2 được giữ để truy vết assertion, không chọn hai implementation.

[Verification hiện hành](../docs/verification/ipc-correction-verification.md) phân biệt PASS/NOT_RUN/BLOCKED và main-agent review. Kernel backend đã có code nhưng host phải hỗ trợ AF_CAN, vcan0/vcan1 và allocation limits mới chạy acceptance; exit77 là BLOCKED. ConfigMgr vẫn declaration skeleton. Chưa tuyên bố toàn bộ SWE, BBB, soak hoặc ISO conformance đã đạt.

[Checkpoint](../docs/project/ipc-correction-progress.md) là điểm resume. Hướng dẫn source cũ còn trong Git tại [V1 f22c1ca](https://github.com/Thanhnt-64/tcu-platform/blob/f22c1ca/sourceCode/diagnostic-v1.md) và [V2 7174bc1](https://github.com/Thanhnt-64/tcu-platform/blob/7174bc1/sourceCode/diagnostic-v2.md); các lệnh đó chỉ áp dụng checkout cũ.
