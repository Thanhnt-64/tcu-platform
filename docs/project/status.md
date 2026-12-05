# Project status

Cập nhật:2026-12-05,Asia/Saigon.

## Current working state

- Repo Thanhnt-64/tcu-platform, branch project-setup, PR#1; master chưa merge.
- Đã push bộ SYS.1/2/3 draft và revised reusable business platform: một business service/process, app tách riêng, adapter giả lập. User đồng ý hướng SYS.3, không suy diễn mọi implementation đã verified.
- SWE.1 có [ADA](../swe1/ada-requirements.md), [RemoteDiag](../swe1/remote-diagnostic-requirements.md), [Diagnostic local](../swe1/diagnostic-requirements.md) và [MCU](../swe1/mcu-requirements.md); [reading index](../swe1/README.md).
- RemoteDiag standalone artifact được bổ sung sau khi user chỉ ra missing file; trước đó nó chỉ có agreement/proposal, không được tiếp tục gọi là đã có SRS riêng.
- Current diagnostic architecture: CLI→ADA→RemoteDiag→Diagnostic(local server) hoặc MCU→external simulator. ADA resolveconfig/policy/validation; Remote routes/chunkassembly/timers; MCU PN/CAN/ISO-TP/wirematching. No diagnostic MQTT job workflow mặc định.
- MCU package có SRS/ICD/PN/transport,originalJSONvectors,3PlantUML; profilefeasibility/runtime tests chưa chạy.
- UDS reference ISO14229-1:2013 user supplied; PDF/extractedtext outsideGit. ISO14229-2/transportedition conformance evidence còn thiếu, không giả fullISOcompliance.
- [PowerMgr draft](../swe1/power-manager-requirements.md) đã publish trên project-setup ở72ebe20 sau user authorization; không tự chuyển các open points thành accepted baseline. Không có sleep/wake/nguồn thật.
- [LifecycleMgr draft](../swe1/lifecycle-manager-requirements.md) và [shared Lifecycle–Power contract](../swe1/lifecycle-power-contract.md) đã push/verify ởaa4f5a9 theo user authorization ngày2026-11-24. LP gates/timing clarification chưa tự thành baseline.
- [ConfigMgr draft](../swe1/configuration-manager-requirements.md), [owner contract](../swe1/configuration-owner-contract.md), [fixture catalog](../swe1/configuration-reference-catalog.md) đã publish ở18b1ecf; package vẫn Proposed, chưa triển khai/product verification.
- Current decision 2026-12-05: **User chọn tái sử dụng SocketDesignService làm core IPC giữa các service**, [ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md). Mốc đã review là nhánh codex/reorganize-project-layers tại d057cda; Driver là middleware infrastructure process. Hướng reuse đã accepted, binding/integration/verification còn mở; chưa import hoặc sửa code IPC trong task ghi chú này.

## Gates and next steps

IPC integration points IPC-001..006 trong ADR-002: principal/quyền, deadline mapping, byte quotas/lifetime/read timeout, recovery/resync, Driver deployment và supervisor independence, dependency pin/package/BBB evidence. Lựa chọn framework không tự đóng các CP/LP/PP gates bên dưới. SWE.1 slice tiếp theo vẫn là HealthMgr.

1. Review Config CP gates: real durable commit/provisioning/history, owner-session/fencing/binding, finite resource/latency evidence và per-service adoption trước affected code. [Peer review](../verification/configuration-manager-review.md) chỉ áp dụng tài liệu. Static fixture catalog không phải actual app deployment.
2. Review Lifecycle LP gates: timing1s admission +5s sau acceptance không phải5s end-to-end; supervisor latch/enforcer survival, manifest/DAG, identity/binding và finite budgets phải có evidence trước affected code. [Peer review](../verification/lifecycle-manager-review.md) không thay product verification. Shared contract làm rõ Power PP-002 về semantics, chưa đóng binding/runtime gates.
3. Slice tiếp theo đề xuất HealthMgr. Còn4core service và4app thiếu SRS riêng: HealthMgr, Connectivity, Vehicle Data, Positioning; Telemetry, Cloud MQTT, NTRIP, SOME/IP. Đã có khung SYS.2/SYS.3.
4. Review PowerMgr profile/open points trong SRS, đặc biệt restart khi OFF có budget0 và deadline/identity binding SWE.2. [Review evidence](../verification/power-manager-review.md) chỉ áp dụng tài liệu; product scenarios NOT RUN.
5. Review [deferred decisions](../proposals/diagnostic/open-points.md), đặc biệt ADA–Remote pending/continuation/timer DP009, functionaloperation policies DP005/006 vàglobalallocationDP013 trước baseline/affectedcode.
6. Multiindependentcaller/Ethernet extension DP015 user tạm defer; không tự chọn multithreading/business scope.
7. Inventory Ubuntu/kernel trênBBB trước MCU capability tests: SocketCAN/ISO-TP/options/TXconfirmation/cancel; benchmark resource targets chưa chứng minh.
8. Sang SWE.2 theo slice sau khi relatedrequirementgates đủ rõ; không bắt đầu bằng class/thread/framework trước contract.

## Git agreement

Một commit mới mỗi đợt push; amend/squash chỉ phần local chưa push. Không rewrite lịch sử đã chia sẻ. Push/merge theo user authorization; lần bổ sung RemoteDiag này hoàn tất phạm vi pushRemote+Diag user đã yêu cầu. Chưa merge master, chưa tagrelease/baseline. Xem [activity log](activity-log.md) để đọc lịch sử.
