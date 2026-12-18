# ADA — draft gateway dùng binderSocket

> Current increment: [Diagnostic V1](../../diagnostic-v1.md) dùng các file *V1* và backend MCU thật qua simulator. Phần typed draft dưới đây giữ làm lịch sử/regression; các câu “chưa backend” ở dưới chỉ mô tả draft cũ.


Draft ngày2026-12-16, theo yêu cầu tiếp tục sau RemoteDiag. Tập đầu nhận physical request `22 F1 90` tới logical target `CURRENT_TCU`, validate rồi gọi RemoteDiag thật qua Driver. Vì RemoteDiag chưa nối Diagnostic/MCU, kết quả hợp lệ hiện là NotImplemented, chưa có VIN/UDS positive response.

## Các file cần đọc

| File | Vai trò |
|---|---|
| [IADAMgr.h](interface/IADAMgr.h) và [IADAMgr.cpp](interface/IADAMgr.cpp) | Tester request/result, IADAMgr, typed Proxy/Stub/Api và payload codec |
| [ADAMgr.h](service/include/ADAMgr.h) và [ADAMgr.cpp](service/src/ADAMgr.cpp) | Root: validation, draft target/profile resolution, gọi RemoteDiag, map lỗi và lifecycle |
| [ADAInputMgr.h](service/include/ADAInputMgr.h) và [ADAInputMgr.cpp](service/src/ADAInputMgr.cpp) | External peer/config notices trên MainLooper; không nhận synchronous tester/RemoteDiag response thay RPC |

Giữ format sáu production C++ files như RemoteDiag: interface pair ở interface/, private headers phẳng trong service/include/, sources ở service/src/. Service main tạm dưới macro TCU_ADA_SERVICE_MAIN trong ADAMgr.cpp. Fixture client generate vào ignored build directory; không thêm một tester application vào product scope.

## Luồng và API hiện tại

API tester chỉ có `Execute(Request) -> Result` đồng bộ, một final result. Request gồm request_id, addressing, logical target và raw UDS bytes. Tester không cấp route, CAN channel, partial network hoặc timer fields.

ADAMgr kiểm tra required fields/bounds, nhận biết RDBI22 với DID hai bytes, rồi áp review profile một DID F190/physical/CURRENT_TCU. Unknown target, sai format, SID/DID chưa hỗ trợ, functional hoặc multi-DID ngoài profile đều kết thúc trước downstream dispatch. Functional/multi-DID có thể hợp lệ theo protocol nhưng chưa hỗ trợ trong draft, không bị gọi là ECU NRC.

Với request trong profile, ADAMgr resolve RemoteDiagApi cho lần gọi này, cấp Route::Local và Addressing::Physical rồi gọi Execute đúng một lần. RemoteDiag NotImplemented giữ thành ADA NotImplemented; rejection của execution envelope thành RemoteRejected. Lỗi RPC thành RemoteUnavailable/RemoteTimeout; invalid RemoteDiag reply envelope thành InvalidResponse. Không tự retransmit hoặc tạo response7F giả.

RemoteDiag review contract hiện chỉ trả request ID/error/detail. ADA kiểm tra API reply qua typed codec và request ID matching; chưa có complete UDS/source entries để kiểm positive SID, echoed DID, VIN length, NRC hoặc pending78. Error InvalidResponse trong test là API-envelope validation, không được coi là đã kiểm chứng SWE-ADA-008 đầy đủ.

## Dùng binderSocket và lifecycle

ADAProxy và ADAMgr cùng implement IADAMgr; ADAStub kế thừa ServiceStub, Proxy kế thừa ServiceProxy. ADAApi có id/name/Interface/Proxy/Stub. Entry point dùng runService<ADAApi,ADAMgr>. Service ID0x1101, name tcu.ada, operation1=Execute là draft allocations, không final platform registry.

RPC chạy trên service executor/strand. ADAMgr gọi RemoteDiag bằng typed Proxy đồng bộ, link chỉ interface object của RemoteDiag, không include/link manager implementation của service đó. Mỗi request resolve mới; provider restart không làm request mới dùng địa chỉ cũ. Không retry request đang mất kết quả.

Root sở hữu InputMgr, Looper và thread; weak callback peer-disconnect copy scalar vào Handler message. Run sau publish chờ signal rồi deactivate/quit/drain/join trên owner thread trước framework teardown. Config notice có handler nhưng chưa đăng ký ConfigMgr. Handler queue có limit64pending events; không phải ADA diagnostic request queue.

Native per-Stub strand hiện serialize Execute, native overload có transport Unavailable. Chưa có ADA FIFO/admission contract và domain QUEUE_FULL theo SWE-ADA-005; giữ DP-001/003 mở. Không dùng native queue defaults để tuyên bố scheduler đã xong.

## Build và chạy

Cần C++17 và standalone Asio. Nếu headers chưa ở /usr/include, chỉ đường dẫn bằng ASIO_INCLUDE:

```sh
make -j2 build-ada ASIO_INCLUDE=/path/to/asio/include
make test-ada ASIO_INCLUDE=/path/to/asio/include
make check-ada-declarations ASIO_INCLUDE=/path/to/asio/include
```

Build dùng targets upstream libs/driver, link framework objects ngoài submodule. Sau build mặc định, có thể chạy ở bốn terminal:

```sh
build/remotediag/binderSocket/driver 9000
build/remotediag/remotediag-service 9000
build/ada/ada-service 9000
build/ada/ada-client 9000 initial
```

Client là integration fixture trong [runner](../../../tools/check_ada_ipc.py), hỗ trợ các chế độ kiểm lỗi bên cạnh initial. `make test-ada` tự quản lý process, kiểm provider mất/restart và inject một malformed-reply provider fixture, không sửa RemoteDiag thật để làm test pass.

## Trace Markdown cho increment này

Source: [ADA SWE.1](../../../docs/swe1/ada-requirements.md), [RemoteDiag SWE.1](../../../docs/swe1/remote-diagnostic-requirements.md), [open points](../../../docs/proposals/diagnostic/open-points.md). Bảng chỉ trace software draft; exact SYS allocation còn DP-013, chưa tự tạo link SYS giả hoặc đánh toàn bộ requirement Verified.

| Requirement | Implementation hiện tại | Verification/evidence | Trạng thái |
|---|---|---|---|
| [SWE-ADA-001](../../../docs/swe1/ada-requirements.md#swe-ada-001) | Request logic và request ID trong Proxy/Stub/Execute | Tester nhận đúng final error/request ID qua bốn process | Partial: error path; chưa full responses[]/caller authorization |
| [SWE-ADA-002](../../../docs/swe1/ada-requirements.md#swe-ada-002) | Validate trong ADAMgr.cpp + bounded codec | Wrong format/SID/DID/addressing và oversized/malformed cases; Remote log đếm đúng một accepted call | Partial: review profile, chưa permission policy |
| [SWE-ADA-003](../../../docs/swe1/ada-requirements.md#swe-ada-003) | CURRENT_TCU -> local; unknown target fail | Unknown target không dispatch, valid target gọi real RemoteDiag | Partial: chưa external/config-driven mapping |
| [SWE-ADA-004](../../../docs/swe1/ada-requirements.md#swe-ada-004) | ADA -> RemoteDiag local route | Native IPC hop PASS | Partial: chưa tới local Diagnostic backend |
| [SWE-ADA-005](../../../docs/swe1/ada-requirements.md#swe-ada-005) | Native strand có serialization; chưa ADA queue | Queue-full/admission/scheduling chưa chạy | Deferred DP-001/003 |
| [SWE-ADA-008](../../../docs/swe1/ada-requirements.md#swe-ada-008), [009](../../../docs/swe1/ada-requirements.md#swe-ada-009), [010](../../../docs/swe1/ada-requirements.md#swe-ada-010) | API envelope/error mapping; chưa UDS response/timer logic | Malformed Remote API reply bị từ chối; UDS/NRC/pending/timeout scenarios chưa chạy | Partial/deferred DP-007/009/010/011/014 |
| [SWE-ADA-011](../../../docs/swe1/ada-requirements.md#swe-ada-011) | Một final typed error result | NotImplemented, RemoteUnavailable, InvalidResponse cases PASS | Partial: chưa raw response/source entries |
| [SWE-ADA-006](../../../docs/swe1/ada-requirements.md#swe-ada-006), [007](../../../docs/swe1/ada-requirements.md#swe-ada-007), [012](../../../docs/swe1/ada-requirements.md#swe-ada-012), [013](../../../docs/swe1/ada-requirements.md#swe-ada-013) | Chưa network/session/functional/TesterPresent behavior | Không có product evidence | Deferred các DP tương ứng |

## Evidence và giới hạn

Host integration đã PASS trên Linux x86_64/GCC14.2/Asio1.30.2, native binderSocket085a152. Chuỗi có Driver, ADA, RemoteDiag và tester fixture là các process riêng. Test kiểm no-dispatch cho request bị reject, malformed payload/unknown operation, missing provider, invalid backend envelope, next request sau restart, thread dispatch và SIGTERM. Provider failure không làm replay main request.

Lệnh thực tế: `make -j2 test-ada ASIO_INCLUDE=/tmp/tcu-binder-review-deps.52Xyhy/asio/asio/include BINDER_BUILD=/tmp/tcu-binder-review-085a152`. Code/test ở working tree từ parent d8f17b2; commit chứa increment và activity log giữ revision bàn giao, không tuyên bố toàn bộ SWE.1 được verify. Scratch build log /tmp/tcu-ada-draft-build.log, generated executables/fixture trong build/ bị Git ignore. Không giữ credentials hoặc PDF ISO trong commit.

Draft wire v1 dùng byte version1, strings/UDS length-prefixed u16 big-endian và enum một byte. Bounds ID/target64bytes, UDS4095bytes, detail160bytes; error codes1..8 trong IADAMgr.h là platform review codes, không ISO NRC. Chưa full ADA–Remote ICD. Native Proxy vẫn có timeout default5s ở mỗi hop; nested timing budgets/return reserve chưa giải quyết theo DP-009, chưa test stall hoặc claim typed outer timeout luôn về trước caller deadline.

Caller endpoint chỉ là Driver metadata để trace, chưa authentication/authorization của tester. Các DP-001..015 liên quan giữ trạng thái trước đó; không thêm OpenAccess/CloseAccess, progress/lifecycle tester APIs, durable jobs hoặc generic multi-caller business. Chưa tới ECU simulator, PN/CAN/ISO-TP, security access, session reuse, TesterPresent hoặc BBB/product verification. ConfigMgr giữ checkpoint cũ.
