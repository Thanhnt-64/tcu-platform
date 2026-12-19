# Diagnostic — deferred decisions register

Updated 2026-11-22. User yêu cầu theo dõi các điểm để sau, không âm thầm biến proposal thành agreement. Owner mặc định Assistant + reviewer agents; User review những đánh đổi nghiệp vụ cần thiết. Không phải tất cả điểm mở đều chặn thảo luận, nhưng mỗi điểm có mốc bắt buộc xử lý trước implementation tương ứng.

## Cách sử dụng

- Trước task thiết kế/code, kiểm tra các DP liên quan; chưa đóng thì task chưa Ready cho phần behavior đó.
- Đóng điểm cần ghi quyết định/lý do, spec/requirement liên quan, scenario kiểm chứng và reviewer; chỉ có code chưa đủ đóng.
- Có thể defer khỏi increment với scope/exclusion rõ ràng; không đánh Done chỉ để qua gate.
- Ngày xử lý theo milestone/dependency, chưa cam kết deadline lịch khi capacity chưa có.

| ID / state | Cần làm rõ | Owner | Gate bắt buộc / artifact cần có |
|---|---|---|---|
| DP-001 Open | ADA request queue: FIFO/ưu tiên, độ dài, admission/overload, cancel, tránh starvation; tuần tự mặc định theo user, scope toàn ADA hay từng ECU cần phân tích | Assistant/ADA reviewer | Trước implement ADA scheduler; queue contract + saturation/cancel tests |
| DP-002 Open | Reuse extended session cho request kế tiếp cùng ECU; khi nào cần10 03 lại, idle retention/release; session cache không là bằng chứng ECU vẫn ở extended | Assistant/session reviewer | Trước session orchestration; state model + expiry/recovery scenarios |
| DP-003 Open | Quản lý nhiều ECU/session, tester identity, per-ECU exclusion và functional/physical overlap; không tự lấy proposal16 concurrent thành agreed behavior | Assistant/ADA+Remote reviewers | Trước concurrent dispatch; arbitration/lease contract + conflict tests |
| DP-004 Open | TesterPresent theo session: lịch ADA, RemoteDiag timer execution, traffic refresh, chức năng bypass functional3E80, pending ở server khác; S3/chu kỳ cần reference phù hợp | Assistant/protocol reviewer | Trước keepalive; ISO14229-1:2013 clauses + timing reference/profile + scheduling tests |
| DP-005 Open | Functional response policy từng operation: first valid positive, collect-until-timer, pending, negative/invalid responses; không policy chung chờ hết tất cả | Assistant/operation reviewer | Trước implement từng functional operation; operation policy table + multi-response tests |
| DP-006 Open | Functional preparation từng operation/group: network/session không đủ có tiếp tục subset không; all-or-fail chưa được chọn | Assistant/ADA reviewer | Trước functional preparation; partial-preparation behavior + no-false-success tests |
| DP-007 Open | Sau first-positive/timeout/cancel: late response drain/guard, MCU receive-context lifetime, chống ghép response cũ sang request mới; UDS wire không có requestID tổng quát | Assistant/Remote+MCU reviewers | Trước release/reuse channel; close/drain semantics + late same-SID tests |
| DP-008 Specified: MCU-SIM-1 | MCU partial network shared acquisition/refcount, token lifecycle, retry hữu hạn và backoff/count/deadline, mất caller, network-ready vs command-accepted | Assistant/MCU reviewer | Trước network preparation; acquire/release/fault/retry contract. User chốt có retry, con số chưa chốt |
| DP-009 Partly specified | Timer types/mốc start, unit và owner: hai sync API budgets ADA–Remote và Remote–MCU khác nhau; queue wait/network/session prep/P2/P2*/transport cần xác định inclusion và nesting. Không tự coi API timeout là P2 | Assistant/protocol+Remote reviewers | Trước timer implementation; timer ownership table, source references và boundary tests |
| DP-010 Open | Error names/semantics và final result (requestID/error/responses with source+raw+validationError) đã đồng ý; còn numeric codes/schema và operation-specific overall-error rules. User không yêu cầu lifecycle/progress/stage API; không tự thêm chúng. Không bịa ISO NRC cho lỗi local | Assistant/API reviewer | Trước CLI failure handling; error spec và examples cho network/session/timeout/invalid-response |
| DP-011 Open | ISO14229-2, applicable CAN implementation và ISO15765-2 edition; response suppression/timing/service matrices cần xác minh | Assistant/protocol reviewer | Trước claim timing/conformance hoặc test expected result theo chuẩn; reference matrix. Part1 đã được user cung cấp |
| DP-012 Profile specified / kernel tests pending | ECU→CAN channel→partial-network→address/profile table; actual Linux kernel ISO-TP/broadcast/TX confirmation và frame fixtures | Assistant/MCU reviewer; User cung cấp OS khi cần | Trước MCU integration; config schema/golden CAN vectors + kernel feasibility evidence |
| DP-013 Partly reconciled / review pending | [SYS.3 allocation/impact matrix](../../sys3/implementation-allocation.md) và current catalog/diagrams đã đổi ADA/Remote bridge/localserver/MCU. Old cloud-job durability/ACK/restart requirements được defer khỏi synchronous CLI increment, không xóa ID. Future durable workflow owner/baseline disposition vẫn cần review | Assistant/integrator +User future scope review | Trước affected durable workflow code hoặc diagnostic baseline; không tự gán RemoteDiag store hoặc cloud transport owns business |
| DP-014 Specified: MCU-SIM-1 | MCU sync result có complete UDS records/partial collection/transport error như thế nào; Remote hết timebudget mà MCU call chưa trả thì cơ chế deadline/cancel/result-safe ra sao; không gọi fragment là valid PDU | Assistant/Remote+MCU reviewers | Trước MCU API implementation; sync return schema + subset/incomplete-PDU/late-return tests |

## Additional open points from Remote/local server review

- DP-015 Deferred: extra caller/transport concurrency postponed by user; no multithreading/parallel service requirement selected. Revisit before adding a second independent caller/backend, not a blocker for ADA-only first slice.
- DP-016 Specified/reviewed for LOCAL-DIAG-1: catalog, dynamic bounds/lifetime and default/no-security policy fixed in ../../swe1/diagnostic-requirements.md +diagnostic-data-catalog.md. User delegated definitions; agent cross-review done, not product test Pass. Reopen on profile change.
- DP-017 Specified/reviewed for LOCAL-DIAG-1: three DTCs,mask09/format01, stored captures, persistence/admin injection defined in diagnostic-data-catalog.md. No full monitor/aging. Agent cross-review done; implementation and fault tests NOT RUN.
- DP-014 clarification: RemoteDiag also assembles MCU API chunks into a complete diagnostic response; timeout can return partial bytes+timeout metadata. This is distinct from MCU ISO-TP reassembly, and partial bytes never enter successful complete-PDU validation. Chunk identity/order/length/deadline details before MCU API implementation.

## Đã thống nhất — không hỏi lại nếu không có impact mới

- Local TCU path: CLI→ADA validate→RemoteDiag→Diagnostic→RemoteDiag→ADA validate→CLI; không cần CAN/partial network.
- Network preparation lỗi: retry hữu hạn rồi fail về tester; request chính chưa gửi. Retry này không phải retry request UDS có side effect.
- Extended-session preparation lỗi: fail kèm nguyên nhân, không gửi request chính; ECU NRC nếu có được giữ riêng.
- Main request timeout: fail RESPONSE_TIMEOUT, không tự retransmit; kết quả ECU thực thi có thể chưa xác định.
- Response format/SID/DID lỗi: fail validation, không coi thành công.
- Tester gửi request; không áp bắt buộc OpenAccess/CloseAccess từ proposal cũ. ADA tự quản lý request/session theo policy sẽ định nghĩa.
- Functional completion/preparation tùy operation; all-or-fail và collect-all không được coi là mặc định đã chốt.

2026-11-22: User chốt synchronous ADA→RemoteDiag→MCU API; MCU sở hữu response matching/source, RemoteDiag chờ timebudget và forward kết quả. Chi tiết partial-result semantics/nested timeouts tiếp tục DP-009/014, không tự đánh closed.

## MCU completion update — 2026-11-22

User delegated full MCU draft. [MCU SRS](../../swe1/mcu-requirements.md), [ICD](../../swe1/mcu-interface-contract.md), [PN](../../swe1/mcu-network-profile.md), [transport](../../swe1/mcu-transport-profile.md) now supply bounded API/deadline/token/chunk/guard choices and [verification](../../verification/mcu-verification.md). DP008/014 and profile definition portion ofDP012 are specified/reviewed for MCU-SIM-1; tests not run. DP009 onlyMCUcallbounds/deadlines resolved here, not allADA/RemoteUDSpolicy. DP007 guard assumptions documented, arbitrarylatewireambiguitynotclaimedsolved. DP011 missingstandardsconformanceevidence andDP015 multicallerremainexplicit. LocalSYS-LD andnewSYS-MCU parentaddenda are traceable;DP013 otherglobaldiagnosticallocation remains separate.

## Diagnostic V1 implementation increment — 2026-12-18

User đã giao implement MCU/RemoteDiag/ADA và independent tester. [V1 design](../../swe3/diagnostic-v1-design.md) §3 ghi selected engineering policy từng DP001..015; [verification](../../verification/diagnostic-v1-verification.md) giữ case/evidence. Những lựa chọn này áp cho SIMCAN-USERSPACE-V1 để implementation/test có contract rõ, không tự close DP ở baseline toàn hệ thống. Kernel backend và local Diagnostic vẫn chưa implement; no session reuse/multicaller/functional extended preparation. Không suy “code có” thành user acceptance hoặc standard conformance.

## Current implementation/document reconciliation — 2026-12-19

Publisheda6c1095 có local server/kernel backend và concrete native bindings theo [current design](../../swe3/diagnostic-design.md)/[fresh verification](../../verification/ipc-correction-verification.md). V1 no-backend statements trên là historical scope. DP-013 global catalog/diagrams được reconcile trong [SYS.3](../../sys3/system-architecture.md); future durable owner/requirement review chưa closed. Kernel actualwire vàUbuntuBBB acceptance còn BLOCKED, DP-011/015 vàselected policy limits không tự closed từ code hoặc doc sync.
