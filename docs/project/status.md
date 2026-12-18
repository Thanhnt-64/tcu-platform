# Project status

Cập nhật: 2026-12-19, Asia/Saigon.

## Current working state

- Repo Thanhnt-64/tcu-platform, branch `project-setup`; master chưa merge. Published7174bc1 là mốc user đã review và yêu cầu sửa, không phải architecture acceptance.
- **Task hiện tại: IPC/code quality correction / TASK-040.** Bốn service diagnostic dùng native typed business Interface/Proxy/Stub theo mẫu ADA. Một manager hiện hành/service; đã bỏ parallel V1 sources, generic common RPC, nlohmann và SQLite. Source/binding/format đã sửa; direct main review và fresh regression đã hoàn tất trong selected engineering profile. Chờ user review, chưa push correction. [Checkpoint](ipc-correction-progress.md), [current design](../swe3/diagnostic-design.md), [verification](../verification/ipc-correction-verification.md).
- [Build/run hiện hành](../../sourceCode/diagnostic.md): CLI → ADA → RemoteDiag → Diagnostic cho CURRENT_TCU, hoặc → MCU → external ECU simulator. Mỗi service một process. Finalfast17groups, external18groups/19caseIDs và actual420.7s expiry đã PASS trên native binding.239source/generated/binary hashes không đổi suốt vòng cuối. External giữ5historicalPARTIAL về phạm vi đo, được cross-map trong verification; không giả mọi clause đã Verified.
- Kernel backend đã implement; Cloud không AF_CAN/vcan nên actual kernel acceptance vẫn BLOCKED. Userspace SIMCAN và injected syscall tests không thay kernel evidence. [TASK-039](backlog.md) giữ host acceptance.
- ConfigMgr vẫn declaration skeleton, không tự triển khai business ngoài scope user giao. [ConfigMgr SWE.3](../swe3/configuration-manager-detailed-design.md) và `make check-config-declarations` tiếp tục dùng được sau format.
- Code style dùng root `.clang-format`; [SKILL.md](../../SKILL.md) yêu cầu main trực tiếp review kiến trúc/dependencies/call path trước publication; [Hook.md](../../Hook.md) mô tả checks có executable wiring thật. [Dependency inventory](../../sourceCode/DEPENDENCIES.md) công bố native binderSocket/Asio/existing OpenSSL, không tự thêm runtime library.
- SYS.1/2/3 và11 service SWE.1 drafts đã có. User chọn service trước, applications MQTT/NTRIP/SOME-IP để sau. Draft documents và selected engineering profiles chưa đồng nghĩa toàn bộ requirements được baseline/Verified.
- UDS reference ISO14229-1:2013 user supplied. Chưa BBB/whole-SWE/soak/ISO conformance acceptance. DP-015 nhiều independentcaller/Ethernet vẫn deferred; không tự mở rộng business đó.

## Historical milestones

[Activity log](activity-log.md) giữ quá trình từ SYS.1 đến ConfigMgr SWE.3/source layout và diagnostic implementation. [V1 checkpoint](diagnostic-v1-progress.md) và [V2 checkpoint](diagnostic-v2-progress.md) chỉ áp dụng checkout cũ; historical PASS không verify corrected source. Published history không rewrite; mỗi publication một commit mới, không merge master khi chưa được giao.

## Gates and next steps

Hoàn tất TASK-040: main direct architecture/code review, format/structural checks, native build, fresh fast/external/unit/actual-expiry suites; ghi rõ blocked kernel tests. Sau đó một local correction commit để review, publication theo authorization hiện hành. Không báo done chỉ vì hook/tests pass.

IPC integration points IPC-001..006 trong ADR-002: principal/quyền, deadline mapping, byte quotas/lifetime/read timeout, recovery/resync, Driver deployment và supervisor independence, dependency pin/package/BBB evidence. Lựa chọn framework không tự đóng các CP/LP/PP gates bên dưới. Bốn core-service drafts được hoàn thiện trước application work; trạng thái review cuối cùng theo batch review.

Source checkout dev đã có, không cần clone lại framework trước khi chuẩn bị service template. Clone không là native include/link hoặc runtime proof; việc refine SD-CFG/IPC points làm theo service đang triển khai. Namespace/API/declaration-only scope giữ nguyên sau layout migration.

1. Review Config CP gates: real durable commit/provisioning/history, owner-session/fencing/binding, finite resource/latency evidence và per-service adoption trước affected code. [Peer review](../verification/configuration-manager-review.md) chỉ áp dụng tài liệu. Static fixture catalog không phải actual app deployment.
2. Review Lifecycle LP gates: timing1s admission +5s sau acceptance không phải5s end-to-end; supervisor latch/enforcer survival, manifest/DAG, identity/binding và finite budgets phải có evidence trước affected code. [Peer review](../verification/lifecycle-manager-review.md) không thay product verification. Shared contract làm rõ Power PP-002 về semantics, chưa đóng binding/runtime gates.
3. Reading index có 11 service SRS drafts, tính cả ADA/MCU diagnostic allocation; không suy ra 11 SoftwareItems hoặc mọi service đã accepted/implemented. Đang bắt đầu SWE.2 ConfigMgr theo increment; exact fixture/API/acceptance scope tiếp tục chốt qua Q&A, apps vẫn defer.
4. Review PowerMgr profile/open points trong SRS, đặc biệt restart khi OFF có budget0 và deadline/identity binding SWE.2. [Review evidence](../verification/power-manager-review.md) chỉ áp dụng tài liệu; product scenarios NOT RUN.
5. Review [deferred decisions](../proposals/diagnostic/open-points.md), đặc biệt ADA–Remote pending/continuation/timer DP009, functionaloperation policies DP005/006 vàglobalallocationDP013 trước baseline/affectedcode.
6. Multiindependentcaller/Ethernet extension DP015 user tạm defer; không tự chọn multithreading/business scope.
7. Inventory Ubuntu/kernel trênBBB trước MCU capability tests: SocketCAN/ISO-TP/options/TXconfirmation/cancel; benchmark resource targets chưa chứng minh.
8. Sang SWE.2 theo slice sau khi relatedrequirementgates đủ rõ; không bắt đầu bằng class/thread/framework trước contract.
9. Bổ sung verification strategy/matrix toàn dự án và refine SoftwareItem/system-element allocation để xác định SWE.4/5/6, SYS.4/5. Các planned scenarios hiện có là đầu vào, chưa phải executed evidence hoặc một verification strategy hoàn chỉnh.

## Git agreement

Một commit mới mỗi đợt push; chỉ amend/squash phần chưa chia sẻ. RemoteDiag draft đã publish trên project-setup ởd8f17b2 sau user authorization. ADA là increment local tiếp theo, chưa có yêu cầu push. Không rewrite lịch sử đã chia sẻ, merge master hoặc tag baseline. [Activity log](activity-log.md) và Git giữ quyết định/revision.
