# Diagnostic V2 — đọc và chạy hai luồng

V2 bổ sung Diagnostic server cho chính TCU và kernel transport implementation cho MCU. [Thiết kế](../docs/swe3/diagnostic-v2-design.md), [checkpoint resume](../docs/project/diagnostic-v2-progress.md), [verification](../docs/verification/diagnostic-v2-verification.md). Đọc trạng thái verification hiện tại trước khi kết luận acceptance; code có không đồng nghĩa kernel đã được chạy trên Cloud.

## Build và demo userspace

Cần C++17, Python3, Make, standalone Asio, OpenSSL/libcrypto và libsqlite3. [Hướng dẫn V1](diagnostic-v1.md) có setup Asio/native submodule. Với SQLite development package của host, build dùng header/pkg-config sẵn có; nếu chỉ có runtime libsqlite3.so.0, helper tải official header3.53.1 đã pin checksum vào ignored build cache. Không cần sudo trong workspace này.

```sh
make -j2 build-diagnostic-v2
python3 tools/run_diagnostic_v2.py
python3 tools/run_diagnostic_v2.py --uds 2201000101
python3 tools/run_diagnostic_v2.py --uds 1902FF
python3 tools/run_diagnostic_v2.py --uds 2C01F30001000102 --uds 22F300
python3 tools/run_diagnostic_v2.py --target ECU_A --uds 22F1A0
```

V2 launcher mặc định target CURRENT_TCU; dùng repeated --uds để giữ service sống qua chuỗi define/read. Dynamic definitions chỉ có trong RAM, nên các lượt launcher riêng không chia sẻ definition. State DTC của mỗi demo nằm trong thư mục artifacts được in ra stderr. Một request trả một JSON object; nhiều request trả JSON array. Exit0 khi mọi business result OK,2 khi có business error/NRC,1 khi launcher/transport lỗi.

Local flow: CLI→ADA→RemoteDiag→Diagnostic. External flow: CLI→ADA→RemoteDiag→MCU→simulator. Driver và từng service là process riêng. Demo mặc định dùng SIMCAN cho external, kernel không bị giả là READY khi Cloud không hỗ trợ AF_CAN.

## Các file nên đọc

- [DiagnosticState.cpp](services/diagnostic/service/src/DiagnosticState.cpp): catalog/DTC/dynamic DID, SQLite transaction và fixture controls.
- [DiagnosticMgr.cpp](services/diagnostic/service/src/DiagnosticMgr.cpp): authenticated RPC boundary và lifecycle.
- [RemoteDiagV1.cpp](services/remotediag/service/src/RemoteDiagV1.cpp): ExecuteLocal, forwarding metadata, cancel trước context handle.
- [ADAV1Mgr.cpp](services/ada/service/src/ADAV1Mgr.cpp): local multi-DID/dynamic validation, suppression và Stop cancellation.
- [KernelCanTransport.cpp](services/mcu/service/src/KernelCanTransport.cpp): Linux kernel backend; [CanTransport.cpp](services/mcu/service/src/CanTransport.cpp) là userspace backend riêng.

Các class *V1* vẫn được nâng cấp trong V2; public API major1 không bị đổi chỉ vì thêm một increment. V1 runner giữ để regression external và dependency-absence path; V2 runner có local server và bổ sung những assertion trước đây còn thiếu.

## Kiểm thử

```sh
python3 tools/check_diagnostic_v2.py --help
```

Suite nhanh kiểm local goldens, persistence, raw authenticated replay, quota và control/shutdown. Suite --long dùng actual wall-clock120 s/300 s; không dùng fake elapsed time để gọi expiry PASS. Chạy test timing khi không compile song song trên Cloud quota2CPU. Exact commands, latest reports và kernel-host entrypoint được ghi trong verification sau thực thi.

HMAC fixture xác thực, không mã hóa TCP. SQLite admin controls chỉ dành TEST_ADMIN; chúng không tạo các UDS14/2E ngoài profile. V2 vẫn là dự án mô phỏng/học tập, không kết nối hoặc reset phần cứng thật.

Current verification: finalfast17 PASS +actual421 s long1 PASS trên frozen source, V1regressionkhôngFAIL. Xem sanitizedreports/trace đểbiết scope. Kernelhost acceptance cònBLOCKED trongCloud, dùnghostentrypoint khiđủcapabilities.
