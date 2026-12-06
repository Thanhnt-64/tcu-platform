# Project status

Cập nhật:2026-12-06,Asia/Saigon.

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
- IPC decision đã publish ở 8a9bd7a. Theo yêu cầu mới của user ngày 2026-12-05, đã soạn và scoped peer-agent review bốn SWE.1 core-service drafts: [HealthMgr](../swe1/health-manager-requirements.md), [Connectivity](../swe1/connectivity-manager-requirements.md), [VehicleData](../swe1/vehicle-data-requirements.md), [Positioning/GNSS](../swe1/positioning-manager-requirements.md). [Batch review](../verification/core-service-drafts.md) ghi authors, review findings/resolutions, traceability và evidence:136 SWE requirements/111 planned procedures, chưa product tests. Engineering defaults do agents đề xuất, chưa user baseline.
- **Service trước, app sau:** Telemetry, Cloud MQTT, NTRIP và SOME/IP chưa có SWE.1 riêng và được user chủ động defer. API/fixture cho core consumer không được tính là đã hoàn thiện các app hoặc toàn bộ shared SYS-POS requirements.
- Bốn core-service drafts đã push ở8cae10b và verify remote theo yêu cầu user. Current work: user chọn **ConfigMgr SWE.2 qua Q&A** để học business/architecture; [working draft](../swe2/configuration-manager-architecture.md) và [discussion](../proposals/configuration/swe2-discussion.md). CFG-AQ-001 về latest desired state khi owner offline đang chờ phản biện; chưa chọn storage/threads hoặc bắt đầu implementation.

## Gates and next steps

User yêu cầu biên tập toàn bộ service specs dễ đọc theo mẫu đã review, bỏ mục ví dụ và cách kiểm chứng trong từng yêu cầu. Đã hoàn tất395SWE definitions/22artifacts theo [quy ước](../swe1/reading-guide.md), với [hồ sơ tự đối chiếu](../verification/spec-readability-review.md). Checker PASS618links/559IDs/29PlantUMLenvelopes; đây là editorial self-review, chưa tự chốt business profile, independent peer review mới hoặc trả lời câu hỏi SWE.2 còn mở. Bước tiếp theo là user review cách đọc mới rồi tiếp tục ConfigMgr SWE.2.

IPC integration points IPC-001..006 trong ADR-002: principal/quyền, deadline mapping, byte quotas/lifetime/read timeout, recovery/resync, Driver deployment và supervisor independence, dependency pin/package/BBB evidence. Lựa chọn framework không tự đóng các CP/LP/PP gates bên dưới. Bốn core-service drafts được hoàn thiện trước application work; trạng thái review cuối cùng theo batch review.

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

Một commit mới mỗi đợt push; amend/squash chỉ phần local chưa push. Không rewrite lịch sử đã chia sẻ. IPC decision8a9bd7a và core-service package8cae10b đã publish. Bộ biên tập service specs và các SWE.2 kickoff notes trước đó được giữ local trong cùng đợt bàn giao, chưa push. Push/merge theo user authorization. Chưa merge master, chưa tag release/baseline. Xem [activity log](activity-log.md) để đọc lịch sử.
