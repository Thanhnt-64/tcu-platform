# SYS.2 — System requirements package

Trạng thái: agent-authored working draft cho dự án học tập; chưa user baseline, chưa kiểm chứng trên BBB. User đã ủy quyền agents phân tích và chọn các chi tiết còn thiếu; điều đó không biến mọi default mới thành user-approved.

## Thứ tự đọc

1. [Vehicle Data](vehicle-data.md): catalog, quality, current state và consumer continuity.
2. [Platform](platform-requirements.md): lifecycle, real Linux connectivity failover, config, health, time, security/resources.
3. [Applications](application-requirements.md): cloud, diagnostic, positioning/NTRIP và SOME/IP độc lập.
4. [Traceability và verification](../verification/sys2-sys3-review.md): coverage, inspection evidence và các kiểm chứng còn phải chạy.

Current implementation reading path: [SYS→SWE allocation](../sys3/implementation-allocation.md) → [SWE.1 index](../swe1/README.md) → design/code → [verification strategy](../verification/strategy.md) và executed reports. Diagnostic `a6c1095`, core `9d6f645` có scoped software evidence; không tự hoàn tất system acceptance. Historical review/case catalogs ghi NOT RUN tại thời điểm authoring; current report ghi phần đã chạy, deferred và BLOCKED.

Diagnostic addenda hiện hành: [RemoteDiag](remote-diagnostic-addendum.md), [local Diagnostic](local-diagnostic-addendum.md), [MCU](mcu-communication-addendum.md). Chúng refine old diagnostic allocation theo user clarification; không triển khai external-executor/durable-job ownership cũ bằng cách bỏ qua ADA/MCU.

PowerMgr refinement: [power-policy addendum](power-policy-addendum.md) cung cấp parents cho SWE.1 và đánh dấu hold/idle là agent proposal chờ user review, không thay scope đã chốt một cách ngầm định.

Lifecycle refinement: [lifecycle-control addendum](lifecycle-control-addendum.md) làm rõ control authority, bounded stop, process-exit evidence và proposed timing markers. Admission1s cộng stop5s từ acceptance không được gọi là target5s từ request đã đạt; clarification chờ review trước baseline.

Configuration refinement: [configuration-control addendum](configuration-control-addendum.md) làm rõ atomic desired persistence, owner activation/confidence, whole-owner restart policy, idempotency và corrupt-store behavior. Một store commit không phải global activation transaction; fixture catalog chưa buộc actual apps adoption.

## Quy ước

SYS.1 mô tả nhu cầu/constraint; SYS.2 đặc tả hành vi và acceptance targets; [SYS.3](../sys3/system-architecture.md) phân bổ lên phần tử hệ thống/interface. Phân rã process và library chi tiết được ghi rõ candidate SWE.2, không gọi tất cả là SYS.3 đã chốt.

Default do agent chọn là reference profile để triển khai và đo; thay đổi qua impact review. PASS tài liệu không phải PASS sản phẩm. Mục tiêu timing/resource là tiêu chí cần đo trên BBB, không phải kết quả đã chứng minh. Endpoint/certificate cụ thể được cấp qua cấu hình khi deployment, không hardcode credential hoặc public caster availability.
