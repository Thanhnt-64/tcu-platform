# Project status

Cập nhật:2026-11-24,Asia/Saigon.

## Current working state

- Repo Thanhnt-64/tcu-platform, branch project-setup, PR#1; master chưa merge.
- Đã push bộ SYS.1/2/3 draft và revised reusable business platform: một business service/process, app tách riêng, adapter giả lập. User đồng ý hướng SYS.3, không suy diễn mọi implementation đã verified.
- SWE.1 có [ADA](../swe1/ada-requirements.md), [RemoteDiag](../swe1/remote-diagnostic-requirements.md), [Diagnostic local](../swe1/diagnostic-requirements.md) và [MCU](../swe1/mcu-requirements.md); [reading index](../swe1/README.md).
- RemoteDiag standalone artifact được bổ sung sau khi user chỉ ra missing file; trước đó nó chỉ có agreement/proposal, không được tiếp tục gọi là đã có SRS riêng.
- Current diagnostic architecture: CLI→ADA→RemoteDiag→Diagnostic(local server) hoặc MCU→external simulator. ADA resolveconfig/policy/validation; Remote routes/chunkassembly/timers; MCU PN/CAN/ISO-TP/wirematching. No diagnostic MQTT job workflow mặc định.
- MCU package có SRS/ICD/PN/transport,originalJSONvectors,3PlantUML; profilefeasibility/runtime tests chưa chạy.
- UDS reference ISO14229-1:2013 user supplied; PDF/extractedtext outsideGit. ISO14229-2/transportedition conformance evidence còn thiếu, không giả fullISOcompliance.
- [PowerMgr draft](../swe1/power-manager-requirements.md) đã publish trên project-setup ở72ebe20 sau user authorization; không tự chuyển các open points thành accepted baseline. Không có sleep/wake/nguồn thật.
- Current slice: [LifecycleMgr draft](../swe1/lifecycle-manager-requirements.md), [shared Lifecycle–Power contract](../swe1/lifecycle-power-contract.md), [toàn bộ trao đổi ba vai](../proposals/lifecycle/design-discussion.md). Một lifecycle-service process, external supervision/observer là OS/test infrastructure; proposal chưa triển khai, chưa push đợt này.

## Gates and next steps

1. Review Lifecycle LP gates: timing1s admission +5s sau acceptance không phải5s end-to-end; supervisor latch/enforcer survival, manifest/DAG, identity/binding và finite budgets phải có evidence trước affected code. [Peer review](../verification/lifecycle-manager-review.md) không thay product verification. Shared contract làm rõ Power PP-002 về semantics, chưa đóng binding/runtime gates.
2. Slice tiếp theo đề xuất: ConfigMgr, rồi HealthMgr. Còn5core service và4app thiếu SRS riêng: ConfigMgr, HealthMgr, Connectivity, Vehicle Data, Positioning; Telemetry, Cloud MQTT, NTRIP, SOME/IP. Đã có khung SYS.2/SYS.3.
3. Review PowerMgr profile/open points trong SRS, đặc biệt restart khi OFF có budget0 và deadline/identity binding SWE.2. [Review evidence](../verification/power-manager-review.md) chỉ áp dụng tài liệu; product scenarios NOT RUN.
4. Review [deferred decisions](../proposals/diagnostic/open-points.md), đặc biệt ADA–Remote pending/continuation/timer DP009, functionaloperation policies DP005/006 vàglobalallocationDP013 trước baseline/affectedcode.
5. Multiindependentcaller/Ethernet extension DP015 user tạm defer; không tự chọn multithreading/business scope.
6. Inventory Ubuntu/kernel trênBBB trước MCU capability tests: SocketCAN/ISO-TP/options/TXconfirmation/cancel; benchmark resource targets chưa chứng minh.
7. Sang SWE.2 theo slice sau khi relatedrequirementgates đủ rõ; không bắt đầu bằng class/thread/framework trước contract.

## Git agreement

Một commit mới mỗi đợt push; amend/squash chỉ phần local chưa push. Không rewrite lịch sử đã chia sẻ. Push/merge theo user authorization; lần bổ sung RemoteDiag này hoàn tất phạm vi pushRemote+Diag user đã yêu cầu. Chưa merge master, chưa tagrelease/baseline. Xem [activity log](activity-log.md) để đọc lịch sử.
