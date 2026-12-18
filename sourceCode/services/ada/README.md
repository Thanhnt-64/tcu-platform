# ADA

Implementation hiện hành của diagnostic gateway là `ADAMgr`; các increment trước nằm trong lịch sử Git. Contract ở [Types.h](interface/Types.h) và [IADAMgr.h/.cpp](interface/IADAMgr.h). Proxy/Stub kế thừa native binderSocket, dùng bounded binary payload và authentication helper, không có generic RPC runtime hoặc JSON dependency.

`Execute` (operation 1) nhận tester request với absolute monotonic deadline, logical target/addressing và raw UDS. `GetStats` (operation 2) chỉ dành cho TEST_ADMIN. Một request active và FIFO tám request chờ; duplicate identity, queue-full, queued timeout và peer loss có outcome riêng.

[ADAMgr.cpp](service/src/ADAMgr.cpp) giữ target catalog và selected operation policies của [design](../../../docs/swe3/diagnostic-design.md): local CURRENT_TCU đi RemoteDiag→Diagnostic không acquire PN; external acquire/retry PN, extended-session 1003, functional TesterPresent3E80 khi cần, NRC78 continuation và bounded cleanup. ADA validate source, SID/DID/subfunction/length, giữ raw NRC và verified partial prefixes; không tự replay UDS sau RPC failure.

[ADAInputMgr](service/include/ADAInputMgr.h) nhận native disconnect callback và xử lý peer ownership trên MainLooper. Nó đánh dấu queued/active caller mất kết nối và yêu cầu bounded cancel qua đúng RemoteDiag context/request. Sync service replies chạy trên binder workers. [main.cpp](service/src/main.cpp) chỉ làm native `runService` composition root với 16 workers và business FIFO riêng.

Stop đánh thức queue, cancel active RemoteDiag request và chờ tối đa 5 giây cho active work. Network/context release dùng absolute remaining deadlines. Build và regression hiện hành theo root Makefile; tình trạng correction ở [checkpoint](../../../docs/project/ipc-correction-progress.md). [SWE.1](../../../docs/swe1/ada-requirements.md) và [DP register](../../../docs/proposals/diagnostic/open-points.md) vẫn là nguồn scope; implementation không tự chốt các profile/DP ngoài increment đã được giao.
