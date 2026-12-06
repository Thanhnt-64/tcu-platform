# ConfigMgr — Software architecture working draft

**Document:** SAD-CFG-001. **Version:** 0.1 working draft. **Ngày:** 2026-12-05, Asia/Saigon.
**Status:** Draft / Q&A in progress; chưa chốt architecture, user baseline hoặc implementation.
**Participants:** user và assistant; chưa có peer review riêng cho SWE.2 này.

## 1. Scope, authority và nguồn

User đã chọn bắt đầu SWE.2 từ ConfigMgr và cùng thảo luận để học business/architecture. Giữ business service/process riêng trên Ubuntu, apps tách trên platform và simulated adapters/fixtures; không đổi phần cứng.

Đầu vào: [36 SWE-CFG requirements](../swe1/configuration-manager-requirements.md), [CONFIG-OWNER-1](../swe1/configuration-owner-contract.md), [CFG-SIM-1](../swe1/configuration-reference-catalog.md), [Config peer review](../verification/configuration-manager-review.md), [SYS.3 catalog](../sys3/service-catalog.md) và [ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md).

SWE.1 profile còn Proposed. Accepted IPC direction là reuse SocketDesignService; exact binding/auth/schema/queues/recovery còn IPC-001..006. Mốc source tham chiếu là d057cda99ac0face8a1079d4ea95a1c60db43b82, chưa import hoặc tuyên bố đã chạy.

Assistant trước đó đề xuất vertical slice CLI → IPC Driver → ConfigMgr → owner fixture; user đã chọn ConfigMgr làm điểm bắt đầu. Exact fixture key, supported API set, bootstrap/deployment và increment acceptance criteria tiếp tục chốt qua Q&A. Fixture chỉ phục vụ kiểm chứng, không tự thành một business service mới hoặc app implementation.

Một writable key không có nghĩa cắt bỏ các field khác của full owner snapshot. Nếu dùng fixture timer trong catalog hiện có, snapshot vẫn giữ đủ active/parked periods và cross-field validation; việc chọn fixture này hiện là teaching proposal.

## 2. Business basis cần hiểu trước khi phân rã

Theo draft SWE.1: ConfigMgr giữ catalog, durable desired state và operation receipts; owner giữ actual runtime/activation. Persisted config không chứng minh applied config; mất owner session làm actual confidence UNKNOWN và last-known chỉ còn historical.

Configuration cung cấp desired latest state; notification có thể coalesce, reconnect lấy full current state. Cần phân biệt việc giữ request outcome/history với việc buộc owner thực hiện mọi intermediate target. Round CFG-AQ-001 trong [Q&A record](../proposals/configuration/swe2-discussion.md) đang xin user phản biện mô hình này trên case owner offline.

## 3. Architectural work agenda

Các nhóm dưới là concerns cần giải quyết, chưa là component decomposition hoặc số thread/process mới được chốt.

| Concern | Đầu vào / quyết định cần có | Artifact tiếp theo |
|---|---|---|
| Responsibility/data ownership | Desired, actual, operation identity, full-owner unit và latest-state semantics | Context/component views và allocation |
| CLI/owner/IPC interaction | Authenticated principal, request vs RPC identity, deadlines, reconnect, Observe snapshot/successor fence | Provided/required interfaces và dynamic sequences |
| Serialized mutation/recovery | CAS, admission, config+receipt atomic durability, no-op, uncertainty, retained retry | Writer/storage interface và crash-boundary model |
| Owner reconcile/activation | Instance/session/sequence, HOT/RESTART_REQUIRED, local target fence, actual confidence | Owner integration and activation sequences |
| Startup/deployment/stop | Pre-start R0 authority, same-store recovery, Lifecycle admission, Driver outage và bounded shutdown | Deployment/startup/stop views |
| Concurrency/resources | Component execution model, blocking I/O isolation, count/byte/lifetime bounds và backpressure | Runtime model và resource allocation |
| Verification/change impact | Allocate scoped SWE IDs tới components/interfaces, integration criteria và requirements delta | Traceability, review record và test-design inputs |

Class details, exact storage technology và binary schema chưa được chọn. Alternatives/constraints sẽ được phân tích ở vòng tương ứng; không dùng những ô agenda này như architecture đã hoàn thành.

## 4. Initial requirement/decision links

| Discussion topic | Existing SWE.1 basis | Open design decisions / gates |
|---|---|---|
| CFG-AQ-001: owner offline qua nhiều changes | SWE-CFG-009/010/011/016/022/023/033; CONFIG-OWNER-1 §§2–3/9 | CP-001/003/006: user understanding/profile review và exact reconcile/Observe protocol |
| Whole-owner activation/restart tradeoff | SWE-CFG-016..025/030; VCFG-19..29/34 | CP-001/006: review full-snapshot consequences, actual owner adoption |
| Mutation/retry/storage/bootstrap | SWE-CFG-007..015/026/027/029/034 | CP-002/003/005: durable format/recovery, authenticated provisioning, identity và unsupported operations |
| Runtime/deployment/evidence | SWE-CFG-001..006/028/031/032/035/036 | CP-003/004/006 và IPC-001..006: auth, lifecycle fixture, queue budget, dependency/build/runtime evidence |

Đây là links từ câu hỏi thiết kế về requirements, chưa là complete requirement-to-component allocation hoặc verification coverage. Relevant gates được giải quyết theo affected slice; prototype evidence có thể là đầu vào cho design/feasibility decision, chưa là product acceptance.

## 5. Working status và bước tiếp theo

CFG-AQ-001 đang chờ user phản biện/câu trả lời; assistant chưa ghi user accepted latest-only policy, fixture hoặc numerical limits. Sau mỗi vòng sẽ ghi rationale, affected requirements và architecture implications; nếu sửa business requirement, cập nhật artifact gốc trước khi claim design conformant.

Sau khi scope/business basis đủ rõ, dựng component view và normal/offline/recovery sequences bằng PlantUML; tiếp đó refine interfaces, execution/storage/deployment và integration strategy. Không cần chờ app SWE.1 để tiếp tục ConfigMgr, nhưng không claim app/shared requirements đã được kiểm chứng.
