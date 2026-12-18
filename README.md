# TCU Learning Platform

Dự án tự học C++ embedded Linux / automotive telematics trên BeagleBone Black.

IPC platform: User đã chọn tái sử dụng [SocketDesignService](https://github.com/Thanhnt-64/SocketDesignService) để giao tiếp giữa các service; [ADR-002](docs/architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md) lưu mốc source đã review, ownership và các integration points còn mở.

## Source code

Đang hoàn thiện [Diagnostic V2](sourceCode/diagnostic-v2.md): local server riêng, kernel backend và các kiểm chứng còn thiếu. [Checkpoint](docs/project/diagnostic-v2-progress.md) giữ tiến độ nếu phiên bị ngắt.

Code ở [sourceCode](sourceCode/README.md), mỗi service có `service/` và `interface/`. [Diagnostic V1](sourceCode/diagnostic-v1.md) triển khai chuỗi CLI → ADA → RemoteDiag → MCU → external ECU simulator, sử dụng binderSocket thật và profile userspace SIMCAN. Kernel CAN backend và local Diagnostic chưa triển khai; kết quả/giới hạn ở [verification](docs/verification/diagnostic-v1-verification.md). [ConfigMgr](sourceCode/services/configuration/README.md) vẫn là declaration skeleton.

Sau khi clone repo, chạy `git submodule update --init --recursive` để lấy đúng IPC commit mà repo TCU pin. Lệnh này không tự nâng dependency lên HEAD mới của `dev`. Format/template triển khai chung sẽ được chuẩn hóa khi thực hiện service đầu tiên; business/detail design vẫn theo từng service.

## Tài liệu theo process

- [SYS.1 — Stakeholder requirements](docs/sys1/stakeholder-requirements.md): bản tổng hợp để review.
- [SYS.2 — System requirements](docs/sys2/README.md): Vehicle Data, Platform và Applications; source inputs vẫn giữ để truy vết.
- [SYS.3 — System architecture](docs/sys3/system-architecture.md) và [service catalog](docs/sys3/service-catalog.md): reusable platform, mỗi business service một process; app tách riêng.
- [Bàn giao hiện tại](docs/project/next-session.md): điểm bắt đầu phiên tiếp theo.
- [SWE.2 — ConfigMgr](docs/swe2/README.md): kiến trúc phần mềm đang được thảo luận qua Q&A với user.
- [SWE.3 — ConfigMgr](docs/swe3/README.md): detailed units/function contracts, data/state/ownership, PlantUML flows, trace/evidence và C++17 declaration skeleton; business function bodies triển khai sau.

Đọc [tóm tắt thảo luận thiết kế](docs/project/design-discussion.md) để học các đánh đổi trước khi đi vào từng requirement.

Đang review [diagnostic redesign proposal](docs/proposals/diagnostic/architecture.md): ADA gateway, RemoteDiag routing, local Diagnostic server và MCU ISO-TP; chưa thay baseline tự động.

RemoteDiag: [standalone SWE.1](docs/swe1/remote-diagnostic-requirements.md), including synchronous timers, MCU API chunk assembly and failure scenarios.

Local Diagnostic: [SWE.1](docs/swe1/diagnostic-requirements.md), [DID/DTC catalog +vectors](docs/swe1/diagnostic-data-catalog.md).

PowerMgr đang được đề xuất qua [trao đổi ba vai](docs/proposals/power/design-discussion.md): [SWE.1](docs/swe1/power-manager-requirements.md), [system addendum](docs/sys2/power-policy-addendum.md), hai PlantUML trong spec. Hold/idle profile chưa user acceptance, chưa thực thi sleep/power-off.

LifecycleMgr: [SWE.1 draft](docs/swe1/lifecycle-manager-requirements.md), [Lifecycle–Power contract](docs/swe1/lifecycle-power-contract.md), [trao đổi ba vai](docs/proposals/lifecycle/design-discussion.md). Supervisor latch, stop evidence và timing clarification còn gates trước implementation/baseline.

ConfigMgr: [SWE.1 draft](docs/swe1/configuration-manager-requirements.md), [owner contract](docs/swe1/configuration-owner-contract.md), [fixture catalog](docs/swe1/configuration-reference-catalog.md), [trao đổi ba vai](docs/proposals/configuration/design-discussion.md). Desired persistence và actual owner activation được theo dõi riêng, không tự restart service.

Core-service draft package: [HealthMgr](docs/swe1/health-manager-requirements.md), [Connectivity](docs/swe1/connectivity-manager-requirements.md), [VehicleData](docs/swe1/vehicle-data-requirements.md), [Positioning/GNSS](docs/swe1/positioning-manager-requirements.md). [Batch review](docs/verification/core-service-drafts.md) ghi planned verification và integration gates. User chọn làm service trước; app SWE.1 để sau.

MCU implementation package: [SRS](docs/swe1/mcu-requirements.md), [API ICD](docs/swe1/mcu-interface-contract.md), [network profile](docs/swe1/mcu-network-profile.md), [transport profile](docs/swe1/mcu-transport-profile.md), [verification](docs/verification/mcu-verification.md). Toàn bộ software specs: [reading index](docs/swe1/README.md).

## Bắt đầu mỗi phiên

1. Đọc [status](docs/project/status.md).
2. Đọc [workflow](docs/project/workflow.md) và chọn task trong [backlog](docs/project/backlog.md).
3. Tra cứu [charter](docs/project/charter.md), [câu hỏi mở](docs/project/questions.md) và [kiến trúc nháp](docs/architecture/overview.md).
4. Review [business scope](docs/requirements/business-scope.md), [use case telemetry](docs/requirements/UC-TEL-001.md) và [quản lý spec](docs/project/spec-management.md).
5. Cuối phiên cập nhật status, task, [activity log](docs/project/activity-log.md) và bằng chứng kiểm tra theo phiên.

Ngày khởi tạo: 2026-11-17, Asia/Saigon. Tên dự án tạm thời.
ConfigMgr giữ skeleton; `make check-config-declarations` và `make check-remotediag-declarations` kiểm tra C++17 syntax. RemoteDiag có `make build-remotediag`/`make test-remotediag`; ADA có `make build-ada`/`make test-ada` và `make check-ada-declarations`. Xem module README để chỉ đường dẫn standalone Asio. Chưa có diagnostic backend nghiệp vụ.
Tài liệu/thiết kế vẫn working drafts; chưa có baseline release hoặc phần mềm sản phẩm chạy được.
Git lưu lịch sử; origin đã cấu hình tới https://github.com/Thanhnt-64/tcu-platform.git. Tài liệu P0 được chuẩn bị trên nhánh `project-setup` để review vào `master`; chưa phát hành release.
