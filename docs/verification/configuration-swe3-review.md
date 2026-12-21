# ConfigMgr SWE.3 — Review, traceability và evidence

**Ngày:** 2026-12-07, Asia/Saigon. **Scope:** SDD-CFG-001 v0.2, function contracts, 15C++17 declaration headers, Make target và linked PlantUML sources. User đã yêu cầu hoàn thiện spec rồi push một commit lên project-setup; không merge master hoặc phát hành runtime service.

**Review authority:** assistant author/self-review. User đã review direction qua Q&A và yêu cầu skeleton trước; chưa independent peer review hoặc user acceptance từng signature/low-level algorithm. Publish source/spec không tự baseline full requirements, đóng CP/IPC gates hoặc chứng minh ASPICE compliance.

## 1. Nội dung bàn giao

- [SDD-CFG-001](../swe3/configuration-manager-detailed-design.md): units, field invariants, ownership, execution, flows, private state transitions và SD-CFG-01..08 deferred register.
- [Function contracts](../swe3/configuration-function-contracts.md): pre/postconditions/effect/errors/execution của toàn bộ function groups, constructors/destructors/copy policy riêng.
- [SWE.2](../swe2/configuration-manager-architecture.md): component allocation36IDs, lifecycle/deployment working draft và CFG-I1 proposed scope/AC.
- [Declaration skeleton](../../sourceCode/services/configuration/service/README.md): APIs/DTOs/Proxy/provider/Stub/sáu managers/storage/runtime adapters; nontrivial function bodies chưa viết.
- Diagram sources linked từ SWE.2/SWE.3: unit ownership, mutation, observe/report, startup, stop và deployment. Diagrams mô tả design direction, không runtime traces.

## 2. Requirement-to-unit trace

Bảng giữ nguyên 36 SWE-CFG requirement IDs và VCFG references lấy từ SRS hiện có. Column units là draft detailed allocation; owner/supervisor responsibilities vẫn nằm ngoài Config. Status của mọi planned runtime verification: **NOT RUN**.

<details>
<summary>36 requirements, units/function groups và existing verification inputs</summary>

| Requirement | Detailed units / function groups | Existing planned inputs |
|---|---|---|
| [SWE-CFG-001](../swe1/configuration-manager-requirements.md#swe-cfg-001) | ConfigMgr.Start; deployment/process boundary | VCFG-01/27 — NOT RUN |
| [SWE-CFG-002](../swe1/configuration-manager-requirements.md#swe-cfg-002) | ConfigValidateMgr.LoadCatalog/GetCatalog | VCFG-01/02 — NOT RUN |
| [SWE-CFG-003](../swe1/configuration-manager-requirements.md#swe-cfg-003) | ValidateTypesAndRanges/ValidateCrossFields; BuildCandidate | VCFG-02/03 — NOT RUN |
| [SWE-CFG-004](../swe1/configuration-manager-requirements.md#swe-cfg-004) | ConfigMgr.ValidateChange; ConfigValidateMgr.ValidateChange | VCFG-03/30 — NOT RUN |
| [SWE-CFG-005](../swe1/configuration-manager-requirements.md#swe-cfg-005) | ValidateOwnerRules; external owner validation contract | VCFG-04 — NOT RUN |
| [SWE-CFG-006](../swe1/configuration-manager-requirements.md#swe-cfg-006) | IServerContextVerifier.Verify; IAuthorizationPolicy.Authorize; provider entry | VCFG-05 — NOT RUN |
| [SWE-CFG-007](../swe1/configuration-manager-requirements.md#swe-cfg-007) | BuildCandidate; LookupRetainedOrInFlight; verified immutable envelope | VCFG-06/07 — NOT RUN |
| [SWE-CFG-008](../swe1/configuration-manager-requirements.md#swe-cfg-008) | AdmissionGate.Admit; IConfigStorageBackend.Commit CAS | VCFG-08 — NOT RUN |
| [SWE-CFG-009](../swe1/configuration-manager-requirements.md#swe-cfg-009) | StorageWorker.ExecuteCommit; backend.Commit atomic receipt | VCFG-09/10 — NOT RUN |
| [SWE-CFG-010](../swe1/configuration-manager-requirements.md#swe-cfg-010) | ConfigStoreMgr.PublishCommitted/ReadCommitted | VCFG-03/09/11 — NOT RUN |
| [SWE-CFG-011](../swe1/configuration-manager-requirements.md#swe-cfg-011) | InstallRecoveredState; PublishCommitted owner revision accounting | VCFG-12/13 — NOT RUN |
| [SWE-CFG-012](../swe1/configuration-manager-requirements.md#swe-cfg-012) | LookupRetainedOrInFlight; GetOperation; worker.ReadReceipt | VCFG-14/15 — NOT RUN |
| [SWE-CFG-013](../swe1/configuration-manager-requirements.md#swe-cfg-013) | AdmissionGate.Admit; clock/deadline validation | VCFG-16 — NOT RUN |
| [SWE-CFG-014](../swe1/configuration-manager-requirements.md#swe-cfg-014) | StorageCommitOutcome; GetOperation; recovery/query | VCFG-10/14/17 — NOT RUN |
| [SWE-CFG-015](../swe1/configuration-manager-requirements.md#swe-cfg-015) | Store.GetOperation; backend.ReadReceipt; retention/expiry policy SD-CFG-04 | VCFG-17/18 — NOT RUN |
| [SWE-CFG-016](../swe1/configuration-manager-requirements.md#swe-cfg-016) | AttachObserverAndCapture; InstallInitial; ComposeViewForSnapshot; owner compares target/actual | VCFG-19/20 — NOT RUN |
| [SWE-CFG-017](../swe1/configuration-manager-requirements.md#swe-cfg-017) | External owner activation policy; Tracker.AcceptReport/ReadOwnerViews | VCFG-19/20/21 — NOT RUN |
| [SWE-CFG-018](../swe1/configuration-manager-requirements.md#swe-cfg-018) | ConfigMgr boundary; external owner/supervisor restart | VCFG-21/29 — NOT RUN |
| [SWE-CFG-019](../swe1/configuration-manager-requirements.md#swe-cfg-019) | External owner initialization; Tracker.OpenSession/AcceptReport | VCFG-22 — NOT RUN |
| [SWE-CFG-020](../swe1/configuration-manager-requirements.md#swe-cfg-020) | External owner activation fence; Sub.DispatchLatest; Tracker.AcceptReport | VCFG-23 — NOT RUN |
| [SWE-CFG-021](../swe1/configuration-manager-requirements.md#swe-cfg-021) | Tracker.ValidateSessionAndSequence; provider.ReportApplied | VCFG-24/25 — NOT RUN |
| [SWE-CFG-022](../swe1/configuration-manager-requirements.md#swe-cfg-022) | Tracker.AcceptReport/ProjectChange | VCFG-24 — NOT RUN |
| [SWE-CFG-023](../swe1/configuration-manager-requirements.md#swe-cfg-023) | HandlePeerDisconnected; Tracker.InvalidateAllSessions; Sub.OnPeerDisconnected | VCFG-13/25/26 — NOT RUN |
| [SWE-CFG-024](../swe1/configuration-manager-requirements.md#swe-cfg-024) | Tracker.ProjectChange; Root.ComposeView; pinned operation receipt | VCFG-27 — NOT RUN |
| [SWE-CFG-025](../swe1/configuration-manager-requirements.md#swe-cfg-025) | Tracker.AcceptReport; external owner effect/failure report | VCFG-28/29 — NOT RUN |
| [SWE-CFG-026](../swe1/configuration-manager-requirements.md#swe-cfg-026) | ConfigMgr.ProvisionFreshStore; Worker/backend.Provision | VCFG-31 — NOT RUN |
| [SWE-CFG-027](../swe1/configuration-manager-requirements.md#swe-cfg-027) | Worker.OpenAndRecover; backend.Recover; HandleStorageStateChanged | VCFG-11/32 — NOT RUN |
| [SWE-CFG-028](../swe1/configuration-manager-requirements.md#swe-cfg-028) | ValidateTypesAndRanges; codec/output policy; external owner secret resolution | VCFG-05/29 — NOT RUN |
| [SWE-CFG-029](../swe1/configuration-manager-requirements.md#swe-cfg-029) | ProposeChange as new operation; normal validation/CAS | VCFG-33 — NOT RUN |
| [SWE-CFG-030](../swe1/configuration-manager-requirements.md#swe-cfg-030) | External owner job/Power/Lifecycle pins; ConfigMgr stop/config boundary | VCFG-34 — NOT RUN |
| [SWE-CFG-031](../swe1/configuration-manager-requirements.md#swe-cfg-031) | HandleLifecycleGate; AdmissionGate.CloseForNewMutations/Admit | VCFG-35 — NOT RUN |
| [SWE-CFG-032](../swe1/configuration-manager-requirements.md#swe-cfg-032) | ResourceLimits; Post/Submit/Reserve; bounded ledger/queues | VCFG-18/36 — NOT RUN |
| [SWE-CFG-033](../swe1/configuration-manager-requirements.md#swe-cfg-033) | ComposeView/ComposeViewForSnapshot; ReadOwnerViews; Sub delivery | VCFG-01/25/36 — NOT RUN |
| [SWE-CFG-034](../swe1/configuration-manager-requirements.md#swe-cfg-034) | Stub.Dispatch unsupported operations; startup/catalog compatibility | VCFG-32/37 — NOT RUN |
| [SWE-CFG-035](../swe1/configuration-manager-requirements.md#swe-cfg-035) | External real-owner adoption; catalog/session/validation integration | VCFG-38 — NOT RUN |
| [SWE-CFG-036](../swe1/configuration-manager-requirements.md#swe-cfg-036) | Evidence/verification work; headers/contracts are not runtime proof | VCFG-09/10/13/30 — NOT RUN |

</details>

Header/function contracts và bảng trace không chứng minh semantic coverage đầy đủ. Các vectors/cases gốc vẫn là expected outcomes; khi implement cần executable procedures và evidence đúng revision, actual environment, inputs và supported failure model.

## 3. Self-review findings và disposition

| ID | Finding / quyết định đối chiếu | Disposition |
|---|---|---|
| SDCFG-REV-01 | Initial callback có thể race registration reply và commit xảy ra giữa capture/install | Contract có local registry trước RPC, reserved/pending registration và cùng publication boundary; SD-CFG-05/06 vẫn OPEN cho implementation/test |
| SDCFG-REV-02 | Source SocketDesignService tham chiếu hiện serialized trên mỗi Stub; enum Concurrent không làm framework tự hỗ trợ | Declaration-only adapter, giữ TASK-019/SD-CFG-03; chưa sửa/import framework, không fake integration Pass |
| SDCFG-REV-03 | Trusted context, owner report identity và callback pointer không được nhận trực tiếp từ public payload | Public/client và provider signatures tách, Stub Verify port, wire binding ID và verified peer route; auth mapping vẫn SD-CFG-02 |
| SDCFG-REV-04 | Timeout, stop intent và cleanup budget dễ bị dùng lẫn; closing callbacks có thể gây deadlock/dangling reference | ClockStamp/not_after/RpcCallOptions/StopContext/DrainBudget riêng; contracts cấm wait/join self hoặc free active target, implementation/evidence vẫn SD-CFG-07 |
| SDCFG-REV-05 | Full state/result types có thể khiến declaration compile bị hiểu nhầm thành working service | Make target syntax-only, không main/executable/body; status functional tests NOT RUN; kết quả compile chỉ chứng minh declaration consistency |

Các findings đã được mô tả và disposition ở mức document; chưa có runtime resolution hoặc independent reviewer sign-off. Không biến deferred work thành Pass vì đã ghi note.

## 4. Verification evidence của package

Trước publish chạy lại: `make check-config-declarations`, `python3 tools/check_specs.py`, PlantUML1.2025.2 `-checkonly` trên bảy source mới và `git diff --cached --check`. Static audit kiểm tra 36-ID allocation, API/provider alignment, function names so với contract, metadata links và source whitespace.

Environment declaration check: GCC14.2.0, Linux x86_64. Kiểm tra include từng header riêng và aggregate C++17 translation unit với -Wall/-Wextra/-Wpedantic/-Werror. Không link/instantiate concrete classes; chưa Asio/SQLite/native framework compatibility hoặc BBB build/run.

| Check | Result / giới hạn |
|---|---|
| `make check-config-declarations` | PASS15headers riêng và aggregate translation unit, GCC14.2.0/C++17/warnings-as-errors; syntax-only, không link |
| Function-name audit | PASS29classes/interfaces và135named class-method declarations có contract theo tên/group; constructors/destructors/copy policy ở §1. Name coverage không là semantic proof |
| Requirement/unit trace | PASS36/36IDs, không duplicate, VCFG refs lấy từ existing SRS; mọi runtime input vẫn NOT RUN |
| PlantUML engine | PASS7new source files, PlantUML1.2025.2 `-checkonly` exit0; không runtime/render evidence |
| Structural docs/whitespace | PASS769local links/559requirement IDs/36PlantUML source envelopes; tracked/new-source whitespace và `git diff --cached --check` exit0 |

Runtime SWE.4/SWE.5/SWE.6, authentication, disk/power-loss durability, thread safety/lifetime/deadline và CFG-I1 acceptance: **NOT RUN**. Commit chứa source/spec/evidence cho scope declaration-only; exact pushed SHA được xác nhận từ remote sau publication, không tự nhúng SHA của commit vào chính nó.

## 5. Bước triển khai tiếp theo

Giữ scope skeleton-first của user. Review từng unit/function rồi implement theo CFG-I1 package; resolution SD-CFG-01..08 theo phần sắp code. Mỗi behavior mới có unit/integration inputs phù hợp, không đợi toàn bộ platform. Lỗi implementation sửa code; thay design thì sửa SDD/headers/tests liên quan; đổi observable requirement thì đối chiếu SWE.1 và rationale.

## 6. Source layout migration — 2026-12-14

User chọn sourceCode/services/<name>/{service,interface} và chỉ rõ IPC repo branch dev. ConfigMgr chuyển nguyên từ hai source roots cũ sang module mới; các link source trong spec và Make include/source paths được cập nhật. Một comment ở SocketBindings.hpp làm rõ native header/link integration còn để sau; method signatures/body không đổi. Namespace tcu/config giữ nguyên.

IPC được clone bằng submodule sourceCode/binderSocket tại ff7498ae8e0a16435867829db87bae4a4802264d. D057cda là historical source review, không phải checkout hiện tại. User báo đã test tương đối ổn định; task migration kiểm tra pin/checkout sạch và cấu trúc source, không chạy lại suite upstream hoặc claim ConfigMgr đã integrate native code. Source upstream không sửa.

Validation migration: compile15declaration headers và aggregate TU, repo/spec/source links, C++ before/after comparison (16files, chỉ một comment khác) và .gitmodules/gitlink/native checkout identity. Spec checker chỉ scan docs của parent/service modules, không áp quy ước requirement IDs/diagrams của TCU lên independently versioned dependency. Exact kết quả của phiên ghi ở activity log cùng ngày; runtime/BBB/SQL/IPC integration tests vẫn NOT RUN.

Kết quả 2026-12-14: GCC14.2.0 declaration compile PASS, structural checker PASS783local links/559requirement IDs/36PlantUMLenvelopes. Root interfaces/services cũ đã được dọn sau khi rỗng;16C++files giữ nguyên code sau khi bỏ line comments, trong đó15files byte-identical. Gitlink mode160000 và native dev HEAD cùng ff7498a, upstream working tree clean. Không rerun suite upstream hoặc sửa library để làm pass migration checks.

## 7. Header layout refinement theo screenshot — 2026-12-14

Baseline source-root migration a33a3d6 đã publish. User làm rõ cần public headers trực tiếp interface/ và private headers trực tiếp service/include/, không lặp namespace bằng nhiều tầng directory; service/src giữ nguyên. Chuyển15headers, sửa quoted include directives sang filename, Make include roots/wildcards và spec links; namespace/class/method/data declarations không đổi.

Self-check PASS:15headers riêng + aggregate TU bằng C++17/warnings-as-errors;783local links/559requirement IDs/36PlantUMLenvelopes. Normalized comparison với a33a3d6 xác nhận16C++files chỉ khác include paths; tree có đúng5public/10private headers và không còn directory layers bị user gạch bỏ. binderSocket checkout vẫn sạch/pinff7498a. Không business implementation, native IPC integration, runtime hoặc hardware test trong task này.

### Cập nhật dependency sau header refinement — 2026-12-14

Theo yêu cầu tiếp theo của user, pin hiện tại nâng từff7498a lên085a152, source upstream giữ nguyên. [Review service template v0](bindersocket-service-template-review.md) ghi source findings và existing upstream suite PASS trên Linux x86_64; đây là evidence riêng cho dependency, chưa là ConfigMgr integration hoặc chứng minh skeleton đã tương thích native API. Header layout/public signatures/business declarations giữ nguyên sau refinement; publication gom cùng pin/review trong một parent commit theo CFG-AQ-015.
