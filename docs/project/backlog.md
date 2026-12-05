# Backlog

| ID | Task / acceptance criteria | Owner | Ưu tiên | State | Dependency / evidence |
|---|---|---|---|---|---|
| TASK-001 | Tạo bộ P0 draft có link và status nhất quán | Assistant | P0 | Done | Các file trong commit khởi tạo; self-check, chưa user review |
| TASK-002 | Review charter/workflow, ghi accepted hoặc sửa và câu hỏi còn mở | User + Assistant | P0 | In review | User đã đồng ý cách làm và lưu spec; charter/phạm vi/kiến trúc chưa accepted toàn bộ |
| TASK-003 | Draft use case Vehicle → Cloud gồm normal/offline/recovery, acceptance criteria review được | Assistant + User | P1 | In review | docs/requirements/UC-TEL-001.md và business-scope.md; acceptance còn TBD trước implementation |
| TASK-004 | Ghi hardware/OS inventory và kế hoạch kiểm chứng từng interface | User + Assistant | P1 | Blocked | Q-001, Q-002 |
| TASK-005 | Chốt quality scenarios và resource budgets cho increment đầu | User + Assistant | P1 | Todo | TASK-003, TASK-004 |
| TASK-006 | Phân tích ownership/process và contracts theo use case | Assistant + User | P1 | Todo | TASK-003, TASK-005 |
| TASK-008 | Tổng hợp stakeholder agreement, phân loại SYS.1/2/3 và review open points | Assistant + User | P0 | In review | docs/sys1/stakeholder-requirements.md; chưa baseline/push |
| TASK-009 | Hoàn thiện draft SYS.2/3, cross-review và verification plan | Assistant + delegated agents | P0 | In review | 117 requirements, 6 SYS.3 diagrams; chưa user baseline hoặc product tests |
| TASK-010 | Sửa SYS.3 reusable platform, service catalog/diagrams và handoff SWE.1 | Assistant + agents | P0 | In review | Một business service/process; 9 platform+4 app candidates, direction user accepted; APIs proposed |
| TASK-011 | Theo dõi diagnostic deferred decisions và gate trước code | Assistant + agents | P0 | In progress | docs/proposals/diagnostic/open-points.md DP-001..013; đóng theo từng owner/implementation slice |
| TASK-012 | Hoàn thiện local Diagnostic engineering draft/catalog và cross-review | Assistant + agents | P1 | Done |26SWE-DIAG+20SWE-DATA, SYS-LD parent allocation,2agent reviews, structural/vector inspection; artifacts for user review, no product tests |
| TASK-013 | Complete professional MCU-SIM-1 spec/ICD/profiles/examples and peer review | Assistant + agents | P1 | Done |74SWErequirements,3PlantUML,typedAPI/header64,PN/transportlimits/tests; engineering artifacts for user review, product testsNOTRUN |
| TASK-014 | Correct missing standalone RemoteDiag SWE.1 and publish requested package | Assistant | P0 | Done |24SWE-RD+7SYS-RDparents,peer review/structural checks; user-requested handoff, policy gates remain; no product tests |
| TASK-015 | Thiết kế PowerMgr bằng ba vai công khai; lưu SRS, traceability, PlantUML và peer review | Customer/Architect/Developer agents + root moderator | P1 | In review | [Discussion](../proposals/power/design-discussion.md), [SRS](../swe1/power-manager-requirements.md); hold/idle defaults chờ user review, product tests NOT RUN |
| TASK-016 | LifecycleMgr SWE.1, shared Power contract và stop/crash peer review bằng ba vai công khai | Customer/Architect/Developer agents + root moderator | P1 | In review | [SRS](../swe1/lifecycle-manager-requirements.md), [contract](../swe1/lifecycle-power-contract.md), [discussion](../proposals/lifecycle/design-discussion.md); LP gates trước code/baseline, product tests NOT RUN |
| TASK-017 | ConfigMgr SWE.1, owner activation contract, fixture catalog và crash/retry peer review ba vai | Customer/Architect/Developer agents + root moderator | P1 | In review | [SRS](../swe1/configuration-manager-requirements.md), [contract](../swe1/configuration-owner-contract.md), [catalog](../swe1/configuration-reference-catalog.md), [discussion](../proposals/configuration/design-discussion.md); CP gates và product tests NOT RUN |
| TASK-018 | Ghi user decision tái sử dụng SocketDesignService làm IPC và đồng bộ architecture/handoff | Assistant | P1 | Done | [ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md), user direction accepted2026-12-05; self-check tài liệu, không code integration/runtime tests |
| TASK-019 | Thiết kế integration/bindings trên SocketDesignService và giải quyết IPC-001..006 trước affected code | Assistant + User | P1 | Todo | ADR-002; auth/deadline/byte quota/recovery/Driver deployment/dependency pin và BBB verification còn mở |
| TASK-007 | Thiết lập remote nếu user cung cấp repo/đích và yêu cầu đồng bộ | User + Assistant | P2 | Done | Đã push project-setup và tạo Draft PR #1; master chỉ có commit bootstrap rỗng, chưa merge |

P0/P1/P2 ở cột ưu tiên nghĩa là cao/tiếp theo/để sau. Acceptance completion chưa được suy ra từ tiến độ viết code.
