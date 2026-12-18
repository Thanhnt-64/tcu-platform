# Diagnostic V1 — chạy và đọc code

> Hồ sơ tại mốc V1 f22c1ca. [V2](diagnostic-v2.md) đã bổ sung implementation local Diagnostic/kernel backend; các câu chưa-implement bên dưới mô tả V1, current status xem V2 verification.


V1 chạy chuỗi CLI → ADA → RemoteDiag → MCU → ECU simulator. ADA, RemoteDiag và MCU là ba process độc lập; binderSocket Driver là broker riêng, simulator cũng là process riêng. ConfigMgr và local Diagnostic chưa nằm trong increment này.

Đây là **SIMCAN-USERSPACE-V1**, môi trường học và kiểm thử. MCU xử lý các CAN frame SF/FF/CF/FC và ISO-TP trong userspace, simulator trao đổi frame qua UDP loopback. Kernel SocketCAN/CAN_ISOTP backend **chưa implement**; Cloud hiện cũng không hỗ trợ AF_CAN. Không dùng kết quả này để kết luận MCU-SIM-1 kernel profile đã đạt hoặc tuyên bố ISO conformance.

## Build

Cần Linux, C++17, Make, Python3, standalone Asio và OpenSSL development headers/libcrypto. Phiên hiện tại có Asio1.30.2 trong ignored `build/deps/asio/include`. Để dựng lại từ checkout mới:

```sh
git submodule update --init --recursive
# Nếu host đã có asio.hpp tại /usr/include, có thể bỏ bước tải Asio.
git clone --depth 1 --branch asio-1-30-2 https://github.com/chriskohlhoff/asio.git build/deps/asio-source
make -j2 build-diagnostic-v1 ASIO_INCLUDE="$PWD/build/deps/asio-source/asio/include"
```

Có thể cấp `ASIO_INCLUDE` tới installation sẵn có. Không cần sudo hoặc thay đổi network interface. Nlohmann JSON3.11.3 đã vendored với MIT license; OpenSSL và Asio dùng dependency của host/build cache. Xem [third-party manifest](third_party/README.md).

Build giữ nguyên submodule ở pin085a152; [prepare_v1_binder.py](../tools/prepare_v1_binder.py) tạo source copy dưới ignored `build/v1/binder-source`. Adaptation v2 bổ sung configurable concurrent Stub/worker pool, resolve timeout và TCP_NODELAY cho hai đầu TCP. Không update-remote trong build. Đây là downstream patch có version, chưa là upstream API hoặc template cuối cho mọi service.

## Chạy một request

```sh
python3 tools/run_diagnostic_v1.py
python3 tools/run_diagnostic_v1.py --uds 1902FF
python3 tools/run_diagnostic_v1.py --uds 1901FF --target GROUP_ALL --functional
python3 tools/run_diagnostic_v1.py --uds 22F1A0
```

Launcher tự cấp port, tạo key tạm trong environment, chờ readiness, gửi request và dừng toàn bộ process. Stdout là final JSON; stderr hiển thị readiness và thư mục artifacts dưới ignored `build/v1/runs/`. Exit0 khi nghiệp vụ OK,2 khi final business error,1 khi launcher/transport lỗi. `22F1A0` nhận4095bytes; hex dài là output thật. `22F1A1` kiểm pending78 rồi final positive; các lỗi khác chạy qua test runner.

Tester API có `api_major`, `operation=Execute`, `request_id`, `addressing`, logical `target`, `uds_hex` và absolute `call_deadline_mono_ns` dạng decimal string. Targets physical ECU_A/B/C; functional GROUP_CAN_1/GROUP_ALL. `CURRENT_TCU` trả BACKEND_UNAVAILABLE vì chưa nối local Diagnostic. Payload hex uppercase, không chứa ISO-TP PCI.

Khi chạy thủ công từng process, argv1 là Driver port; MCU cần `TCU_MCU_TRANSPORT=simcan`, `TCU_SIMCAN_PORT`. Mọi V1 actor cần `TCU_V1_ID` và `TCU_V1_AUTH_JSON` chứa role/instance/key32byte của actor và các peer được tin cậy. CLI: `build/v1/v1-client PORT SERVICE_NAME SERVICE_ID`, nhận một JSON từ stdin. Launcher là ví dụ cấu hình thực tế, không có credential mặc định.

## Đọc theo luồng

1. [IADAV1.h](services/ada/interface/IADAV1.h), [ADAV1Mgr.cpp](services/ada/service/src/ADAV1Mgr.cpp): resolve ECU/policy, FIFO8waiting+1active, PN preparation, session1003, TesterPresent, validate UDS.
2. [IRemoteDiagV1.h](services/remotediag/interface/IRemoteDiagV1.h), [RemoteDiagV1.cpp](services/remotediag/service/src/RemoteDiagV1.cpp): Execute/ContinueReceive/Close/Cancel, quản lý receive context, ghép API chunks256bytes; không parse SID/NRC.
3. [IMCUMgr.h](services/mcu/interface/IMCUMgr.h), [MCUMgr.cpp](services/mcu/service/src/MCUMgr.cpp): PN lease, single main transfer, records64byte header, ACK/cursor/quota/guard; [CanTransport.cpp](services/mcu/service/src/CanTransport.cpp) xử lý ISO-TP.
4. [ECU simulator](simulators/ecu_simulator.py): trả response wire thực tế; [Rpc.cpp](common/v1/Rpc.cpp) tái sử dụng native Process/Binder/Proxy/Stub, thêm authenticated envelope.

Sáu file typed draft cũ của ADA/RemoteDiag vẫn phục vụ regression và lịch sử review. Executables V1 dùng các file *V1*, không dùng stub NotImplemented cũ. JSON service binding là contract V1 rõ ràng, chưa có generated typed Proxy; cần chuẩn hóa trước khi mở rộng toàn platform.

## Kiểm chứng và phần còn thiếu

```sh
python3 tools/check_diagnostic_v1.py --build-dir build/v1 --driver build/v1/binder/driver --report build/v1/report.json
# Debug một nhóm, không coi các nhóm bị lọc là PASS:
python3 tools/check_diagnostic_v1.py --only DV1-10 --keep-artifacts build/v1/debug-long
make test-v1-rpc
```

[Kết quả độc lập](../docs/verification/diagnostic-v1-verification.md) phân biệt PASS/PARTIAL/NOT_RUN/BLOCKED. [Thiết kế V1](../docs/swe3/diagnostic-v1-design.md) lưu ownership, policy, timer và cách giải quyết DP trong increment. [Checkpoint](../docs/project/diagnostic-v1-progress.md) là điểm resume khi gián đoạn.

HMAC xác thực caller/reply, kiểm role và replay cache; không mã hóa TCP, không thay TLS/mTLS hoặc credential provisioning production. Scope còn thiếu: kernel backend, local Diagnostic/DID/DTC persistence, session reuse/multicaller dispatch, production config reload, BBB execution, real-time/soak và full standard conformance. Các phần này có backlog/evidence riêng; không được suy từ simulation PASS.
