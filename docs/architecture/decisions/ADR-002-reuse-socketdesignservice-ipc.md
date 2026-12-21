# ADR-002 — Tái sử dụng SocketDesignService cho IPC của platform

Ngày: 2026-12-05, Asia/Saigon. **Accepted by User: lựa chọn tái sử dụng framework IPC**. Thiết kế binding/deployment, các thay đổi cần tích hợp và runtime verification chưa hoàn tất; không coi quyết định này là toàn bộ platform đã baseline hoặc source đã đạt mọi yêu cầu TCU.

## Context và nguồn

User yêu cầu: “note vào là sẽ dùng cái kia là 1 phần của platform, tái sử dụng thay cho cơ chế IPC để giao tiếp giữa các service”. Quyết định tiếp nối review chỉ đọc repo; giai đoạn review trước không sửa source hoặc tích hợp code.

- Repo nguồn: [Thanhnt-64/SocketDesignService](https://github.com/Thanhnt-64/SocketDesignService).
- Nhánh đã review: `codex/reorganize-project-layers`.
- Mốc source đã review: [`d057cda99ac0face8a1079d4ea95a1c60db43b82`](https://github.com/Thanhnt-64/SocketDesignService/tree/d057cda99ac0face8a1079d4ea95a1c60db43b82). Đây là mốc tham chiếu cố định, không tuyên bố là HEAD mới nhất hoặc một release đã được chứng nhận cho TCU.
- `master@03fbb26` là prototype cũ đã đối chiếu trong review, không phải mốc tái sử dụng đã đề xuất.
- Source checkout hiện tại theo user ngày 2026-12-14: [dev@085a1526794403d66db5eba5a31c753cc67534bb](https://github.com/Thanhnt-64/SocketDesignService/tree/085a1526794403d66db5eba5a31c753cc67534bb), Git submodule ở `sourceCode/binderSocket`; pin đầu tiên cùng ngày là ff7498a. Mốc d057cda bên trên là historical review reference, không phải commit đang checkout.

## Decision và ownership

1. Dùng SocketDesignService làm **phần middleware/core IPC của platform**, phục vụ giao tiếp giữa các business service/process; tái sử dụng protocol, transport, RPC, Proxy/Stub và runtime phù hợp. Định hướng này thay trạng thái “framework IPC chưa chọn”, thay vì xây thêm một core IPC độc lập từ đầu.
2. Giữ business API và semantics trong SRS của từng owner; service adapters/bindings ánh xạ chúng lên framework. Driver giữ registry/routing/session/correlation; UDS/session/PN, power policy, configuration persistence/activation và nghiệp vụ ứng dụng vẫn thuộc các service tương ứng.
3. Topology brokered của source tham chiếu có **Driver router là process middleware infrastructure riêng**. Đây không phải Linux kernel driver hoặc MCU service, không gộp business services vào Driver. Protocol/RPC/runtime libraries không tự thành một daemon cho mỗi lớp; process count phải tách business và infrastructure.
4. C++17/standalone Asio, TCP và Protocol V1 của source là implementation tham chiếu để tích hợp. Exact schema/IDL, service-specific codec, dependency packaging và các điều chỉnh transport/profile được thiết kế ở SWE.2; không tự chuyển sang CommonAPI, D-Bus hoặc một IPC khác như lựa chọn mặc định. Thay hướng đã chốt cần decision/impact review có truy vết.
5. Giữ các yêu cầu hiện có về payload, identity, deadlines, quality, latest-state resync và tài nguyên. Framework defaults không tự thay SYS.2/SWE.1; RPC request ID không thay durable operation ID của ConfigMgr hoặc response matching CAN/ISO-TP của MCU.

## Integration points cần xử lý trước affected code/acceptance

| ID | Nội dung còn mở / owner |
|---|---|
| IPC-001 | Architect/Developer: authenticated principal và quyền register/call/report; endpoint/session ID hoặc source do Driver đóng dấu chưa là OS/user/service authorization |
| IPC-002 | Service owners/Developer: ánh xạ client deadline, Driver route timeout và server admission/execution budgets; timeout không chứng minh no effect, không tự retry mutation; tránh synchronous-call cycles trên executor cần để hoàn tất call |
| IPC-003 | Developer: quota theo byte cho Stub/Looper/service queues, overflow và Handler lifetime/drain; frame-read timeout/progress policy; đo tổng RSS/CPU trên BBB thay vì dùng nguyên defaults |
| IPC-004 | Service owners: session/instance generation, register/resolve/subscribe lại, snapshot/revision/resync và late-response handling sau Driver/provider failure; không phục hồi historical state như current proof |
| IPC-005 | Integrator: khai báo Driver trong deployment; readiness/startup/stop ordering, recovery policy và CLI fallback. Lifecycle stop latch/enforcer/exit observer phải hoạt động độc lập khi IPC/Driver mất; không hứa graceful cleanup trong abrupt power loss |
| IPC-006 | Integrator/verification: pin dependency version thực tế và packaging, map framework tests sang requirements TCU, chạy trên Ubuntu/BBB và giữ build/environment/result evidence. Review source/README về tests không thay test integration của dự án này |

Các điểm này liên quan CP-003/004/006 của [ConfigMgr](../../swe1/configuration-manager-requirements.md), LP-002/003/004/006 của [LifecycleMgr](../../swe1/lifecycle-manager-requirements.md) và PP-003/004 của [PowerMgr](../../swe1/power-manager-requirements.md); quyết định reuse không đóng chúng.

### Refinement 2026-12-06 — Stub dispatch cho ConfigMgr

Trong [CFG-AQ-004/005](../../proposals/configuration/swe2-discussion.md), user chốt callback IConfigListenMgr/onConfigChanged và hướng RPC gọi implementation trên service executor, không bắt buộc dồn vào MainLooper. User đồng ý cần điều chỉnh dispatch của SocketDesignService. Source d057cda hiện post invocation lên một strand mỗi Stub rồi invoke đồng bộ; nó chưa cung cấp concurrent invocation trên cùng Stub hoặc deferred-reply contract.

Theo IPC-002/003 và TASK-019, cần thiết kế chính sách dispatch cho phép service khai báo concurrency phù hợp, giữ ordering/serialization cần thiết và finite resources/completion/lifetime. Không suy user đã chọn bỏ strand toàn framework hoặc mọi service đều thread-safe. ConfigMgr vẫn tuần tự hóa CAS + durable config/receipt transaction; callback/event và RPC phải có state access contract nhất quán. Exact policy, executor sizing, sync waiting/deadline/drain và evidence thuộc SWE.2/integration tiếp theo. Đây là dependency cần làm, chưa sửa source IPC, import dependency, chạy tests hoặc đóng gate.

### Refinement 2026-12-14 — Source layout và dev checkout

User chọn source root `sourceCode`, các service ở `sourceCode/services/<name>/{service,interface}` và chỉ rõ IPC repo branch `dev`. Đã clone đúng nhánh vào `sourceCode/binderSocket`, pin bằng Git submodule để parent repo giữ exact revision, không copy source rồi mất upstream history. Submodule là engineering packaging choice; user requirement là vị trí source/nhánh và reuse nền IPC đã test.

User báo IPC đã test tương đối ổn định; đây là user-reported evidence. Assistant kiểm tra revision/checkout sạch và đọc Stub tại ff7498a: vẫn có per-Stub strand và synchronous invoke. Layout migration không sửa IPC core, không coi checkout là ConfigMgr/native binding integration Pass, không đóng IPC-001..006. Thay đổi policy cần thiết sẽ được xử lý khi làm binding cho service tương ứng.

Template build/bootstrap/IPC/lifecycle chung sẽ được chuẩn hóa khi triển khai service/app cụ thể đầu tiên; các service sau theo format đó. Managers/units và business/detail design vẫn riêng từng service. [Source layout guide](../../../sourceCode/README.md) ghi cách init dependency đã pin; không tự update remote trong build/check.

## Alternatives, consequences và review boundary

CommonAPI/Franca, D-Bus hoặc tự viết IPC mới vẫn là kiến thức/tham khảo, không còn là các lựa chọn mặc định ngang nhau cho increment này. [ADR-001](ADR-001-reusable-business-platform.md) vẫn giữ direction business service/process và product layering; ADR-002 chỉ refine lựa chọn IPC còn mở trước đó.

Tái sử dụng giảm phần core phải viết lại, đồng thời đưa dependency Driver và chi phí IPC vào startup/stop/failure/resource design. [SYS.3](../../sys3/system-architecture.md) và [catalog](../../sys3/service-catalog.md) ghi nhận decision; diagram/deployment/binding chi tiết cập nhật theo integration slice, không dùng diagram cũ làm bằng chứng đã tích hợp.

Reviewer/authority ở mốc 2026-12-05: User xác nhận hướng reuse; assistant ghi nhận/self-check tài liệu, lúc đó chưa import/vendor source hoặc thêm submodule. Refinement 2026-12-14 bổ sung dev checkout/layout theo user; core IPC source và ConfigMgr business bodies không bị sửa, chưa chạy lại suite upstream hoặc test integration TCU trong task migration.

### Cập nhật dependency và review template cùng ngày

User yêu cầu pull upstream dev mới và push cùng header-layout refinement. Pin nâng từ ff7498a qua 21d1bdf,6810e87 tới 085a152; source upstream giữ nguyên. Cập nhật tiếp phiên sang2026-12-15 Asia/Saigon. [Review template v0](../../verification/bindersocket-service-template-review.md) ghi điểm nên giữ và BTR-01..06: lifecycle/readiness/stop, caller context/timeout, dispatch, callback ownership, errors/resources và reusable build target. Bản mới đã chuyển Looper/Handler/listener ownership về service, callback sau publish nhận Implementation&; các nhận xét chỉ áp dụng6810e87 được cập nhật lại. Đây là đề xuất để thảo luận, chưa là quyết định chuẩn hóa template hoặc thay business contracts của ConfigMgr.

Assistant đã đọc source và chạy existing upstream `make -j2 test` PASS trên Linux x86_64/GCC14.2 với standalone Asio1.30.2 trong /tmp. Evidence này bổ sung cho user-reported tests, không thay ConfigMgr integration/BBB tests hoặc đóng IPC-001..006. Per-Stub strand vẫn còn tại pin mới; nhiều business workers chưa tự cung cấp concurrent invocation trên cùng Stub.
