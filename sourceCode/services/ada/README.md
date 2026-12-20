# ADA — Abstract Diagnostic Access

ADA nhận yêu cầu của tester, quyết định đích, điều phối một giao dịch diagnostic và trả kết quả cuối. Cấu trúc theo [service_a](../../binderSocket/services/service_a), đổi tên thư mục api thành interface. [Sơ đồ component](../../../docs/swe3/diagrams/ada-components.puml) và [luồng IPC](../../../docs/swe3/diagrams/diagnostic-native-binding.puml) mô tả cùng implementation.

## Đọc từ phía caller

- [IADAMgr.h](interface/IADAMgr.h) chỉ khai báo hai hàm đồng bộ. [Types.h](interface/Types.h) định nghĩa request và result.
- Client dùng Binder include [ADAApi.h](interface/ADAApi.h) để gọi `binder.getService<tcu::ada::ADAApi>()`. [ADAApi.cpp](interface/ADAApi.cpp) đóng gói DTO vào ipc::Bytes và dispatch ở Stub. Giữ nguyên tcu.ada, service ID 0x1101, Execute 1, GetStats 2 và schema 2.
- [main.cpp](src/main.cpp) dùng runService. Cấu hình 16 Binder worker cho phép GetStats và các RPC khác tiến triển trong khi Execute chờ kết quả.

## Theo một request đọc VIN

Với `CURRENT_TCU 22F190`, [ADAMgr](include/ADAMgr.h) gọi [resolveRequest](src/RequestPlan.cpp) để kiểm tra request và chọn route. [ADAMgr.cpp](src/ADAMgr.cpp) lấy endpoint bằng Binder::callingPeer(), kiểm tra trùng ID trong cùng endpoint rồi xếp FIFO. Một request được chạy và tối đa tám request chờ. Worker nhả khóa hàng đợi trước khi gọi dịch vụ khác.

[DiagnosticTransaction](src/DiagnosticTransaction.cpp) gọi RemoteDiag để đi tới Diagnostic nội bộ. Với đích ngoài như ECU_A, ADA xin lease của MCU trước. Nếu operation yêu cầu extended session, ADA thực hiện 10 03, duy trì TesterPresent 3E 80 theo profile và dừng maintenance trước khi trả lease. Lỗi RPC không làm gửi lại request UDS chính.

[ResponseWindow](src/ResponseWindow.cpp) theo dõi nguồn ECU, tổng byte, kết quả pending và partial qua các lần ContinueReceive. [UdsValidation.h](include/UdsValidation.h) kiểm tra nội dung UDS. Mỗi bước chuẩn bị session và request chính có cửa sổ nhận riêng.

## Khi tester mất kết nối

[PeerListener](src/PeerListener.cpp) nhận onDisconnect từ Binder và post endpoint cho [DisconnectHandler](src/DisconnectHandler.cpp). Handler chạy trên Looper của ADA. Nó báo ADAMgr đánh dấu request chờ và hủy giao dịch đang chạy của endpoint đó. Khi dừng service, ADAMgr ngừng nhận callback, đánh thức các worker, yêu cầu hủy, drain Looper và join worker trước khi hủy Handler.

## Build và chạy

Từ thư mục gốc của repo, chạy trên host đã có [dependency](../../DEPENDENCIES.md).

```sh
make -j2 build-diagnostic build-sldd
python3 tools/run_diagnostic.py --target CURRENT_TCU --uds 22F190
```

Có thể tìm request_id của CLI trong logs/tcu.ada-*.jsonl ở thư mục artifacts để xem hai dòng Started và Completed. Xem [SWE.1](../../../docs/swe1/ada-requirements.md), [SWE.3](../../../docs/swe3/diagnostic-design.md), [IPC](../../../docs/architecture/internal-ipc-profile.md) và [các quyết định còn mở](../../../docs/proposals/diagnostic/open-points.md).
