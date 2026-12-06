# Handoff — ConfigMgr SWE.2 Q&A

Cập nhật 2026-12-06, Asia/Saigon. Bốn core-service drafts đã publish ở8cae10b. User chọn bắt đầu **SWE.2 ConfigMgr qua Q&A** để học business/architecture; [working draft](../swe2/configuration-manager-architecture.md), [Q&A record](../proposals/configuration/swe2-discussion.md). CFG-AQ-001 đang chờ user phản biện latest desired khi owner offline; không tự ghi accepted. Application SWE.1 vẫn để sau, một business service/process và IPC reuse direction giữ nguyên.

## Đọc đầu phiên

User đã chọn cách viết dễ hiểu ngày2026-12-06. Đọc [quy ước spec](../swe1/reading-guide.md), [review biên tập](../verification/spec-readability-review.md), rồi đọc các requirement bằng heading/anchor thay cho bảng nén cũ. CFG-AQ-001 vẫn chưa có câu trả lời; đồng ý format không đồng nghĩa đồng ý latest-only policy hoặc toàn bộ profile.

1. [Status](status.md), [SWE.2 working draft](../swe2/configuration-manager-architecture.md) và [Q&A record](../proposals/configuration/swe2-discussion.md); tiếp tục câu hỏi đang mở thay vì tự ghi agreement.
2. [ConfigMgr SRS](../swe1/configuration-manager-requirements.md), [owner contract](../swe1/configuration-owner-contract.md), [fixture catalog](../swe1/configuration-reference-catalog.md) và [review](../verification/configuration-manager-review.md).
3. [ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md), [SYS.3/catalog](../sys3/service-catalog.md) và [SYS.2](../sys2/README.md) cho dependency/ownership/parent requirements.
4. [SWE.1 reading index](../swe1/README.md) và [core-service batch review](../verification/core-service-drafts.md) khi cần các service khác. Peer-agent reviews là document evidence; product procedures vẫn NOT RUN.

## Trạng thái và giới hạn

Reading index có 11 service SRS drafts, gồm các diagnostic services/adaptation đã bổ sung qua refinement. Đây không là số SoftwareItems chính thức, số service đã code hoặc baseline acceptance. Telemetry, Cloud MQTT, NTRIP và SOME/IP app SRS chưa viết theo ưu tiên của user; không lấy correction sink hoặc GGA input API để gọi NTRIP app đã xong.

Agents được ủy quyền chọn engineering defaults có ghi nguồn. Các profile/mapping/caps mới là Proposed, có thể đổi qua versioned change/impact review khi thiết kế chi tiết. Không tự sửa quality/source authority đã thống nhất hoặc biến draft thành user acceptance.

Các ownership cần giữ: Power là canonical ignition; VehicleData chỉ project có current confidence/history riêng; Health giữ owner-reported facts khác derived liveness; Connectivity sở hữu scoped Linux route effect; Positioning giữ GNSS và receiver sink, future NTRIP giữ caster/GGA/stream workflow.

## Current SWE.2 và các bước tiếp theo

- Review findings và gate liên quan trước affected implementation; không yêu cầu chốt mọi app mới được bắt đầu một core increment.
- Lập verification strategy/matrix toàn dự án từ requirement/case trace đã có, pin SoftwareItem/system-element allocation để phân biệt SWE.5 với SYS.4. [ASPICE mapping](aspice-mapping.md) giải thích verification cần chuẩn bị sớm, thực thi khi có implementation/test object.
- Current slice đã chọn ConfigMgr/SWE.2; thảo luận từng scenario rồi chuyển sang component/interfaces, runtime/deployment và verification criteria. Vertical slice CLI/IPC/ConfigMgr/owner fixture là working proposal, exact fixture/API/acceptance còn thảo luận; chưa giao code hoặc chốt class/thread model.
- Các proof cần có gồm exact schema/auth/deadline/byte lifetime/reconnect, finite resources, failure/stop behavior và môi trường Ubuntu/BBB. Dùng planned cases làm đầu vào test design; không đánh Pass vì tài liệu hoặc PlantUML đã hợp lệ.

## Các gate cũ vẫn hiệu lực

Đọc [ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md): user chọn reuse SocketDesignService; source đã review là codex/reorganize-project-layers@d057cda. Driver là middleware infrastructure process. IPC-001..006 còn auth/deadline/quota/recovery/deployment/version/evidence work; chưa import dependency trong task tài liệu này.

Config CP gates gồm atomic durable config+receipt, whole-owner target/actual/fencing, restart-required không bị HOT patch bỏ qua và actual owner adoption. Desired persisted không là live APPLIED; restart/disconnect phải reconcile current confidence. [Config review](../verification/configuration-manager-review.md) là document evidence.

Lifecycle LP gates giữ supervisor latch/enforcer/manifest/identity/resources; admission<=1s riêng rồi stop5s từ acceptance, không claim5s từ request. Shared [Lifecycle–Power contract](../swe1/lifecycle-power-contract.md) không reset Power parking budgets hoặc active stop deadline. [Power review](../verification/power-manager-review.md) và [Lifecycle review](../verification/lifecycle-manager-review.md) không thay runtime evidence.

Trước diagnostic design/code đọc [diagnostic open points](../proposals/diagnostic/open-points.md), đặc biệt DP-009/013/014; multi-caller/Ethernet DP-015 vẫn defer, không tự bổ sung scope. Chưa có inventory Ubuntu/kernel/SocketCAN/ISO-TP, modem/GNSS/CAN hardware hoặc resource benchmark trên BBB.

## Git

Branch project-setup; master chưa merge. IPC decision8a9bd7a và core-service drafts8cae10b đã publish/verify. SWE.2 kickoff edits đang local; chỉ push khi user yêu cầu, không rewrite commit đã chia sẻ, không tự tag baseline hoặc merge. Xem [activity log](activity-log.md) để truy vết.
