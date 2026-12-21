# ADA

Internal IPC hiện hành không dùng Auth/HMAC/credential/role ACL theo user. [Profile](../../../docs/architecture/internal-ipc-profile.md) giữ native-session ownership và business guards; rebuild clients/services cùng nhau. Các report lịch sử bên dưới chỉ áp dụng revision được ghi.

Implementation hiện hành của diagnostic gateway là `ADAMgr`; các increment trước nằm trong lịch sử Git. Contract ở [Types.h](interface/Types.h) và [IADAMgr.h/.cpp](interface/IADAMgr.h). Proxy/Stub kế thừa native binderSocket, dùng bounded plain binary payload và native caller-session context, không có generic RPC runtime hoặc JSON dependency.

`Execute` (operation 1) nhận tester request với absolute monotonic deadline, logical target/addressing và raw UDS. `GetStats` (operation 2) dùng được từ mọi internal caller, cùng với Execute. Một request active và FIFO tám request chờ; duplicate identity, queue-full, queued timeout và peer loss có outcome riêng.

[ADAMgr.cpp](service/src/ADAMgr.cpp) giữ target catalog và selected operation policies của [design](../../../docs/swe3/diagnostic-design.md): local CURRENT_TCU đi RemoteDiag→Diagnostic không acquire PN; external acquire/retry PN, extended-session 1003, functional TesterPresent3E80 khi cần, NRC78 continuation và bounded cleanup. ADA validate source, SID/DID/subfunction/length, giữ raw NRC và verified partial prefixes; không tự replay UDS sau RPC failure.

Trong `ADAMgr::Execute`, hai lệnh `IPC_LOG_INFO` của binderSocket ghi lúc request rời hàng đợi và khi xử lý xong. Chạy `python3 tools/run_diagnostic.py --target CURRENT_TCU --uds 22F190` rồi tìm `request_id` của CLI trong `logs/tcu.ada-*.jsonl` dưới thư mục Artifacts mà launcher in ra.

[ADAInputMgr](service/include/ADAInputMgr.h) nhận native disconnect callback và xử lý peer ownership trên MainLooper. Nó đánh dấu queued/active caller mất kết nối và yêu cầu bounded cancel qua đúng RemoteDiag context/request. Sync service replies chạy trên binder workers. [main.cpp](service/src/main.cpp) chỉ làm native `runService` composition root với 16 workers và business FIFO riêng.

Stop đánh thức queue, cancel active RemoteDiag request và chờ tối đa 5 giây cho active work. Network/context release dùng absolute remaining deadlines. Build và regression hiện hành theo root Makefile; tình trạng correction ở [checkpoint](../../../docs/project/ipc-correction-progress.md). [SWE.1](../../../docs/swe1/ada-requirements.md) và [DP register](../../../docs/proposals/diagnostic/open-points.md) vẫn là nguồn scope; implementation không tự chốt các profile/DP ngoài increment đã được giao.
