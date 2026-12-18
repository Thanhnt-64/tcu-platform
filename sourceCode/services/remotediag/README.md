# RemoteDiag — bản draft tích hợp binderSocket

> Current increment: [Diagnostic V1](../../diagnostic-v1.md) dùng các file *V1* và backend MCU thật qua simulator. Phần typed draft dưới đây giữ làm lịch sử/regression; các câu “chưa backend” ở dưới chỉ mô tả draft cũ.


User yêu cầu implement draft để review cách dùng thư viện socketbinder. Bản này giữ đúng sáu file C++ ban đầu, có executable và ba API gọi qua IPC thật; chưa kết nối Diagnostic/MCU.

## Đọc code theo thứ tự

| File | Nội dung đã implement |
|---|---|
| [IRemoteDiagMgr.h](interface/IRemoteDiagMgr.h) | Request/result review profile, shared interface, RemoteDiagProxy, RemoteDiagStub và RemoteDiagApi |
| [IRemoteDiagMgr.cpp](interface/IRemoteDiagMgr.cpp) | Payload codec, typed Proxy gọi transact, Stub giải mã rồi gọi implementation |
| [RemoteDiagMgr.h](service/include/RemoteDiagMgr.h) | Root implementation, factory create(Binder), owner-thread Run/Stop và ownership Looper/InputMgr |
| [RemoteDiagMgr.cpp](service/src/RemoteDiagMgr.cpp) | Ba API draft, weak disconnect callback, lifecycle và entry point runService |
| [RemoteDiagInputMgr.h](service/include/RemoteDiagInputMgr.h) | Handler cho external events; typed peer/config notices |
| [RemoteDiagInputMgr.cpp](service/src/RemoteDiagInputMgr.cpp) | Nhận callback, đưa message vào MainLooper, dispatch về root, count limit và deactivate barrier |

## Cách dùng thư viện

RemoteDiagProxy kế thừa `ServiceProxy<IRemoteDiagMgr>`, RemoteDiagStub kế thừa `ServiceStub<IRemoteDiagMgr>`. RemoteDiagMgr cũng implement cùng interface đó. RemoteDiagApi cung cấp id/name/Interface/Proxy/Stub cho `Binder.publish` và `Binder.getService`.

Entry point dùng `runService<RemoteDiagApi, RemoteDiagMgr>`: framework tạo Process/Binder, gọi create, publish Stub rồi gọi Run của service. Run báo API đã publish, chờ signal và dừng MainLooper trên owner thread trước khi Process teardown. READY ở đây chỉ là IPC review endpoint sẵn sàng; backend diagnostic chưa sẵn sàng.

Fixture client dùng `Process.start`, `Binder.getService<RemoteDiagApi>()` rồi gọi qua IRemoteDiagMgr. Framework giữ socket, framing, Driver routing, request correlation và executor. Payload codec riêng chỉ đóng/gỡ fields của RemoteDiag, không tạo thêm một core IPC.

RPC đi từ Stub vào RemoteDiagMgr trên Asio service executor, không qua InputMgr. Callback peer-disconnect từ framework capture weak_ptr, giữ owner trong lúc enqueue và chuyển scalar peer ID bằng value vào InputMgr/MainLooper. Mất một peer chưa được diễn giải là MCU mất kết nối. ConfigurationChanged có handler thật nhưng chưa đăng ký với ConfigMgr.

RemoteDiagMgr sở hữu Looper, InputMgr và thread. Stop chặn post mới bằng Deactivate, quit Looper rồi join trước khi hủy Handler. Callback không giữ strong cycle. Native per-Stub strand vẫn giữ serial invocation; chưa thay dispatch của binderSocket hoặc mở generic multi-caller business.

## Hành vi của ba API

- `Execute`: kiểm tra các field cơ bản của review profile rồi trả NotImplemented vì chưa nối backend. Không tự gửi UDS, mở PN, chọn ECU hoặc tạo diagnostic response.
- `ContinueReceive`: kiểm tra request/context ID rồi trả NotImplemented; không retransmit hoặc tự parse NRC78.
- `Cancel`: kiểm tra request/context ID rồi trả NotImplemented; không báo cancel thành công, rollback hoặc ECU chưa thực thi.

Missing/invalid semantic fields trả domain InvalidArgument. Payload hỏng/version sai/field quá dài/trailing bytes bị codec từ chối; framework trả transport InvalidRequest. Unknown operation trả transport NotFound. Một RPC được chuyển thành công với status Ok vẫn có thể mang domain NotImplemented; đây không phải UDS positive response.

Review profile v1 dùng service name tcu.remotediag, service ID0x1001, operation IDs1/2/3 và domain error codes1=NotImplemented,2=InvalidArgument. Payload có byte version1 và các byte strings length-prefixed u16 big-endian; enum route/addressing một byte. Bounds: ID/target/context64bytes, UDS request4095bytes, detail160bytes; InputMgr giới hạn64pending events theo counter, ngoài một Handler đang xử lý. Đây là engineering draft, chưa final ADA/MCU wire schema hoặc toàn bộ resource budgets.

## Build và chạy thử

Cần standalone Asio headers và compiler C++17. Nếu Asio chưa ở /usr/include, chỉ đường dẫn include bằng ASIO_INCLUDE; build không tự tải dependency.

```sh
make -j2 build-remotediag ASIO_INCLUDE=/path/to/asio/include
make test-remotediag ASIO_INCLUDE=/path/to/asio/include
```

Test tự khởi động ba process Driver/RemoteDiag/client. Chạy thủ công ở ba terminal sau build mặc định:

```sh
build/remotediag/binderSocket/driver 9000
build/remotediag/remotediag-service 9000
build/remotediag/remotediag-client 9000
```

Client hiện là review fixture, không phải ADA app hoàn chỉnh. [Integration runner](../../../tools/check_remotediag_ipc.py) giữ fixture source và generate client.cpp vào build directory bị Git ignore; production source vẫn sáu file. Entry point service nằm trong RemoteDiagMgr.cpp dưới macro TCU_REMOTEDIAG_SERVICE_MAIN để giữ scope file; có thể tách composition root khi chốt template.

Root Makefile tái sử dụng upstream targets libs/driver và link framework objects từ build directory ngoài submodule. Đây là packaging tạm vì upstream chưa export library target; không sửa submodule hoặc copy framework source. BINDER_BUILD/REMOTEDIAG_BUILD cho phép chọn output directories; mặc định tất cả ở build/remotediag. API headers vẫn ở interface/, manager headers phẳng trong service/include/.

## Evidence và giới hạn

Linux x86_64/GCC14.2, Asio1.30.2, binderSocket pin085a152. Integration đã PASS: typed calls cho cả ba API, request4095bytes, missing fields, oversized client inputs, malformed/truncated/version/trailing payloads, unknown operation và service tiếp tục xử lý sau lỗi. Native logs xác nhận RPC chạy trên service executor, peer-disconnect được xử lý trên MainLooper khác thread; SIGTERM kết thúc service sau join Looper.

Lệnh thực tế dùng ASIO_INCLUDE=/tmp/tcu-binder-review-deps.52Xyhy/asio/asio/include và BINDER_BUILD=/tmp/tcu-binder-review-085a152 để tái sử dụng framework objects đã build. Parent objects/executables ở build/remotediag, scratch output /tmp/tcu-remotediag-draft-build.log. Raw artifacts không tracked; commands và code fixture cho phép chạy lại. Hai lần harness đầu bị lỗi kỳ vọng logging (INFO thiếu Debug records, rồi giá trị env debug phải viết DEBUG); đã sửa fixture và chạy lại PASS.

SWE.1 nguồn: [RemoteDiag](../../../docs/swe1/remote-diagnostic-requirements.md), [MCU ICD](../../../docs/swe1/mcu-interface-contract.md), [DP register](../../../docs/proposals/diagnostic/open-points.md). User hiện cho phép implement draft IPC; chưa đóng DP-005/006/007/009/010/011/012/013/014 hoặc mở lại DP-015. Chưa backend calls/PN/CAN/ISO-TP, response chunks/partial results, timers/P2/P2*, active-context scheduling hoặc authenticated service ACL. Framework caller endpoint dùng để trace, chưa là authorization. Native typed Proxy vẫn dùng timeout default5s của framework; không coi đó là UDS timer.

Đây là chạy thử native binding trên host, chưa product diagnostic tests/BBB, concurrency/resource evidence hoặc stop deadline5s trong mọi fault case. Không dùng việc IPC PASS để đánh toàn bộ SWE-RD requirements hoặc IPC-001..006 đã hoàn tất.
