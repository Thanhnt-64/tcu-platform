# Handoff — core-service SWE.1 drafts

Cập nhật 2026-12-05, Asia/Saigon. User yêu cầu agents tự soạn draft cho các service còn lại; **application SWE.1 để sau**. Một business service vẫn là một process riêng; simulated adapters nằm dưới, ứng dụng tách trên platform.

## Đọc đầu phiên

1. [Status](status.md), [batch review](../verification/core-service-drafts.md) và [SWE.1 reading index](../swe1/README.md).
2. Bốn draft mới: [HealthMgr](../swe1/health-manager-requirements.md), [Connectivity](../swe1/connectivity-manager-requirements.md), [VehicleData](../swe1/vehicle-data-requirements.md), [Positioning/GNSS](../swe1/positioning-manager-requirements.md). Mỗi package có companion contract/profile và hai PlantUML sources.
3. [Platform peer review](../verification/core-platform-services-review.md), [data peer review](../verification/core-data-services-review.md) và deferred IDs ở cuối từng SRS. Peer-agent review chỉ xác nhận scoped document consistency; các product procedures vẫn NOT RUN.
4. [SYS.3/catalog](../sys3/service-catalog.md) và [SYS.2](../sys2/README.md) khi cần parent requirement hoặc ownership.

## Trạng thái và giới hạn

Reading index có 11 service SRS drafts, gồm các diagnostic services/adaptation đã bổ sung qua refinement. Đây không là số SoftwareItems chính thức, số service đã code hoặc baseline acceptance. Telemetry, Cloud MQTT, NTRIP và SOME/IP app SRS chưa viết theo ưu tiên của user; không lấy correction sink hoặc GGA input API để gọi NTRIP app đã xong.

Agents được ủy quyền chọn engineering defaults có ghi nguồn. Các profile/mapping/caps mới là Proposed, có thể đổi qua versioned change/impact review khi thiết kế chi tiết. Không tự sửa quality/source authority đã thống nhất hoặc biến draft thành user acceptance.

Các ownership cần giữ: Power là canonical ignition; VehicleData chỉ project có current confidence/history riêng; Health giữ owner-reported facts khác derived liveness; Connectivity sở hữu scoped Linux route effect; Positioning giữ GNSS và receiver sink, future NTRIP giữ caster/GGA/stream workflow.

## Bước tiếp theo sau bàn giao draft

- Review findings và gate liên quan trước affected implementation; không yêu cầu chốt mọi app mới được bắt đầu một core increment.
- Lập verification strategy/matrix toàn dự án từ requirement/case trace đã có, pin SoftwareItem/system-element allocation để phân biệt SWE.5 với SYS.4. [ASPICE mapping](aspice-mapping.md) giải thích verification cần chuẩn bị sớm, thực thi khi có implementation/test object.
- Chọn một increment nhỏ để sang SWE.2 architecture/interfaces và SWE.3 unit design. Một ứng viên là IPC binding + ConfigMgr với một owner fixture; đây chỉ là đề xuất bước sau, chưa giao task code hoặc chốt class/thread model.
- Các proof cần có gồm exact schema/auth/deadline/byte lifetime/reconnect, finite resources, failure/stop behavior và môi trường Ubuntu/BBB. Dùng planned cases làm đầu vào test design; không đánh Pass vì tài liệu hoặc PlantUML đã hợp lệ.

## Các gate cũ vẫn hiệu lực

Đọc [ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md): user chọn reuse SocketDesignService; source đã review là codex/reorganize-project-layers@d057cda. Driver là middleware infrastructure process. IPC-001..006 còn auth/deadline/quota/recovery/deployment/version/evidence work; chưa import dependency trong task tài liệu này.

Config CP gates gồm atomic durable config+receipt, whole-owner target/actual/fencing, restart-required không bị HOT patch bỏ qua và actual owner adoption. Desired persisted không là live APPLIED; restart/disconnect phải reconcile current confidence. [Config review](../verification/configuration-manager-review.md) là document evidence.

Lifecycle LP gates giữ supervisor latch/enforcer/manifest/identity/resources; admission<=1s riêng rồi stop5s từ acceptance, không claim5s từ request. Shared [Lifecycle–Power contract](../swe1/lifecycle-power-contract.md) không reset Power parking budgets hoặc active stop deadline. [Power review](../verification/power-manager-review.md) và [Lifecycle review](../verification/lifecycle-manager-review.md) không thay runtime evidence.

Trước diagnostic design/code đọc [diagnostic open points](../proposals/diagnostic/open-points.md), đặc biệt DP-009/013/014; multi-caller/Ethernet DP-015 vẫn defer, không tự bổ sung scope. Chưa có inventory Ubuntu/kernel/SocketCAN/ISO-TP, modem/GNSS/CAN hardware hoặc resource benchmark trên BBB.

## Git

Branch project-setup; master chưa merge. IPC decision 8a9bd7a đã publish. Batch core-service drafts giữ một commit local mới; chỉ push khi user yêu cầu, không rewrite commit đã chia sẻ, không tự tag baseline hoặc merge. Xem [activity log](activity-log.md) để truy vết.
