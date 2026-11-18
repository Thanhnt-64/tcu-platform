# SYS.3 — Architecture inputs

Status: Historical inputs, superseded bởi [kiến trúc platform hiện hành](system-architecture.md) và [service catalog](service-catalog.md). Chưa baseline SYS.3.

Nguồn: [overview](../architecture/overview.md), [discussion record](../requirements/discussion-record.md), [SYS.1](../sys1/stakeholder-requirements.md).

- Hướng ba tầng Hardware-facing → Platform/Core → Application đã thống nhất; external I/O được giả lập.
- Proposal process count cũ không còn hiện hành: user yêu cầu mỗi platform business service một process và app tách riêng. Xem system-architecture/service-catalog cho allocation mới.
- Lifecycle Coordinator quản lý system mode/điều phối; systemd quản lý process. Chưa quyết định process riêng.
- Connectivity quản lý policy/route, không proxy tất cả packet; app sở hữu MQTT/NTRIP session.
- System Management là nhóm capability. Configuration/Health có thể service; logging/journald, time Linux, storage library và test harness là phương án, chưa chốt.
- CAN mapping/DBC, socket ownership, transport boundary, IPC schema và security allocation còn mở.
- Mọi diagram dùng PlantUML source .puml; diagrams hiện tại vẫn Proposed.

Không dùng candidate architecture làm lý do thay đổi stakeholder requirement mà không review impact. Thiết kế chi tiết sau phân tích SYS.2 và feasibility.

Clarification 2026-11-18: CAN và SOME/IP độc lập, không yêu cầu hợp nhất signal. Ignition/config event là hướng đề xuất, phản ứng từng business phân tích sau. Không bắt buộc source power hold-up, reset side effects trong ECU simulator hoặc common queue policy.
