# RemoteDiag

Internal IPC hiện hành không dùng Auth/HMAC/credential/role ACL theo user. [Profile](../../../docs/architecture/internal-ipc-profile.md) giữ native-session ownership và business guards; rebuild clients/services cùng nhau. Các report lịch sử bên dưới chỉ áp dụng revision được ghi.

Một implementation hiện hành: `RemoteDiagMgr`. Contract và bounded binary codecs thuộc [Types.h](interface/Types.h), [IRemoteDiagMgr.h](interface/IRemoteDiagMgr.h) và [IRemoteDiagMgr.cpp](interface/IRemoteDiagMgr.cpp). `RemoteDiagProxy`/`RemoteDiagStub` kế thừa native binderSocket; dispatcher dùng operation IDs 1 Execute, 2 ContinueReceive, 3 Cancel, 4 Close. Không có JSON/generic RPC runtime.

[RemoteDiagMgr.cpp](service/src/RemoteDiagMgr.cpp) chỉ dùng ADA-supplied route/configuration. LOCAL gọi typed DiagnosticApi, giữ suppression/DID length metadata và bus0/source0; không gọi MCU. EXTERNAL gọi typed MCUApi, reconcile mất Begin reply theo stable operation identity, giữ per-branch dispatch outcomes, ghép exact MCU record64-byte header + tối đa256-byte payload thành PDU4095 bytes và ACK sau khi giữ bytes an toàn. Không phân loại UDS payload hoặc replay request.

Một external/local admission slot, tối đa64 context descriptors và retention5 giây, lifetime tối đa30 giây, result tối đa24576 bytes/6 PDUs. Context được buộc vào native caller session; caller deadlines chặn Begin/Read/ACK/control. Cancel có thể dùng request identity khi Execute chưa trả handle. Nếu cancel tới trước Begin commit, admission slot chỉ được thả sau khi late Begin đã reconcile và cleanup. Partial results giữ verified prefix và expected/received length; lỗi transport/platform tách khỏi ECU NRC.

Native disconnect callback đi qua [RemoteDiagInputMgr](service/include/RemoteDiagInputMgr.h)/MainLooper tới active peer ownership. Session mới sau reconnect không được claim context cũ; disconnect giữ grace5 giây rồi cleanup; sweeper cleanup khi owner mất hoặc lifetime/outer deadline hết. [main.cpp](service/src/main.cpp) dùng native runService với 16 workers, cho phép Cancel chạy đồng thời với blocking Execute/Read mà không giữ business mutex qua downstream call.

Scope/profile theo [design](../../../docs/swe3/diagnostic-design.md), [SWE.1](../../../docs/swe1/remote-diagnostic-requirements.md), [MCU ICD](../../../docs/swe1/mcu-interface-contract.md). Tình trạng verification mới ở [checkpoint](../../../docs/project/ipc-correction-progress.md); evidence increment cũ không tự chứng minh correction mới đã pass.
