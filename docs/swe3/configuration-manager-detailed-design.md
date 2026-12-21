# ConfigMgr — Detailed design và C++ declaration skeleton

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

**Document:** SDD-CFG-001. **Version:** 0.4 working draft. **Ngày cập nhật:** 2026-12-14, Asia/Saigon.
**Authority:** user yêu cầu define toàn bộ khung ConfigMgr và để business function triển khai sau; CFG-AQ-011 trong [Q&A](../proposals/configuration/swe2-discussion.md). Assistant soạn/self-review; chưa independent review hoặc baseline implementation.

## 1. Mục tiêu và cách đọc

Tài liệu trả lời mỗi class làm gì, gọi class nào, dữ liệu do ai giữ và function chạy ở đâu. Header C++ là nguồn chuẩn của signatures; mục bên dưới mô tả intent/flow để sau này implement từng function. Không lặp lại toàn bộ SWE.1 hoặc đưa pseudo-code nghiệp vụ thành implementation đã có.

Phạm vi: sáu component của [SWE.2](../swe2/configuration-manager-architecture.md), public interfaces/Proxy, server Stub/provider, storage worker và adaptation ports cần nối chúng. CFG-I1 vẫn là increment thử trước; các method cho toàn ConfigMgr có declarations trước để thấy toàn bộ khung. Chưa code các actual apps, CLI/owner/Lifecycle fixtures hoặc core SocketDesignService.

Skeleton chỉ có DTOs, abstract contracts, constructors/destructors/method declarations và compile checks. Không tạo executable service, không trả success/READY/APPLIED giả. Không dùng pImpl rỗng làm business implementation. Khi instantiate/gọi các concrete classes, cần thêm function definitions trước khi link chương trình.

Source layout user làm rõ ngày 2026-12-14: module ConfigMgr ở `sourceCode/services/configuration`, public headers trực tiếp trong `interface/`, private headers trong `service/include/`, `.cpp` trong `service/src/`. Không còn các folder include/tcu/config hoặc tcu/config/service; include directives dùng tên header ngắn, namespace C++ và API signatures giữ nguyên. Source IPC đã checkout nhánh dev tại `sourceCode/binderSocket` theo [layout guide](../../sourceCode/README.md). Đây là relocation/dependency checkout, không là native binding integration hoặc triển khai business bodies. Template chung được refine khi làm service đầu tiên, business/detail design từng service giữ riêng.

Đường đọc ngắn: tài liệu này cho units/data/ownership/flows; [function contracts](configuration-function-contracts.md) cho pre/postconditions/error/execution của từng function group; [review, traceability và evidence](../verification/configuration-swe3-review.md) cho phạm vi kiểm tra và phần chưa chạy. User yêu cầu hoàn thiện và push package SWE.3 ngày 2026-12-07; các diagrams cần thiết được lưu source sau vòng review direction trên chat, không coi chúng là runtime evidence.

## 2. Public API và server entry points

- [IConfigMgr](../../sourceCode/services/configuration/interface/IConfigMgr.hpp) là contract phía caller: 8 methods đã thống nhất. Caller dùng [ConfigMgrProxy](../../sourceCode/services/configuration/interface/ConfigMgrProxy.hpp) qua interface này.
- [IConfigListenMgr](../../sourceCode/services/configuration/interface/IConfigListenMgr.hpp) có callback void onConfigChanged(notification), được consumer implement. Public Observe nhận shared listener **cục bộ**; Proxy/binding giữ local registry và chỉ gửi binding ID qua IPC.
- IConfigProvider trong [Contracts.hpp](../../sourceCode/services/configuration/service/include/Contracts.hpp) là server-side shape của cùng 8 operations, mỗi method nhận TrustedCallContext. ConfigMgr implement provider này, không lấy principal/peer authority do public request tự khai.
- [ConfigMgrStub](../../sourceCode/services/configuration/service/include/ConfigMgrStub.hpp) verify opaque ingress evidence bằng IServerContextVerifier, decode/dispatch rồi encode kết quả. Observe wire payload chỉ mang binding ID; route peer_session phải lấy từ verified context.

Đây là refinement C++ của logical API SWE.2: Root không bắt buộc inherit cùng interface client vì context server khác caller. Không thêm một remote service hoặc business API mới. Public signatures không có trusted caller context; static cast hoặc field payload không chứng minh authentication.

RpcCallOptions.timeout là thời gian caller đợi RPC. ChangeRequest.not_after là immutable admission ceiling của operation mới, có boot/clock domain. Hai mốc không thay thế nhau; default/zero options phải được binding validate, không tự suy infinite timeout.

StopContext giữ accepted stop identity/deadline do Lifecycle cấp. DrainBudget chỉ là deadline cho cleanup/adapters, dùng được cả khi startup thất bại hoặc đóng binding; tạo DrainBudget không tạo stop intent hoặc quyền nhận mutation. ResourceLimits chỉ khai báo settings, không chọn số mới; zero/default phải được validate trước start, không mặc định là unlimited.

## 3. Data types và result contracts

Nguồn declarations: [Types.hpp](../../sourceCode/services/configuration/interface/Types.hpp).

| Nhóm | Types chính | Ý nghĩa / invariant phải implement sau |
|---|---|---|
| Giá trị/schema | Value, ParameterDefinition, Catalog, OwnerDefinition, CrossFieldRule | Value phân biệt integer/bool/string/null; validator registry phải có rule tương ứng, không ignore unknown rule ID. Owner tracking là policy triển khai, không quyền tự khai |
| Cấu hình | OwnerSnapshot, CommittedSnapshot, SnapshotPtr, OwnerSnapshotPtr | Full owner target và committed state; shared_ptr<const ...> cung cấp read view bất biến, không sửa object đã publish qua một alias mutable |
| Change | PatchEntry/Patch, ChangeDraft, ChangeRequest | Patch là vector để không mất duplicate keys trước validation. Canonical content/fingerprint chưa implement; expectedRevision thuộc whole store |
| Kết quả | Result<T>, Status, ConfigError, CommitReceipt, ChangeResult | Result là variant<T,ConfigError>; Status dùng Unit, không dùng Result<void>. Propose success chỉ có durable receipt; unknown là explicit error/outcome, không success rỗng |
| Identity/version | OperationRef, TargetRef, OwnerTarget, ClockStamp | Operation key server còn bind principal; RPC correlation không thay operation ID. Pinned targets có owner ID rõ. Không so revision qua store lineage hoặc dùng UTC cho admission/stop |
| Observation | OwnerSession, OwnerObservation, OwnerView, ActivationAttempt | Actual ref/snapshot có thể cũ hơn target; NOT_TRACKED tách khỏi UNKNOWN. Historical report không thành current LIVE sau restart |
| Subscribe/report | ObserveOptions, OwnerHello, SubscriptionToken/Receipt, ConfigNotification, ApplyReport | Session chỉ cấp cho participating owner hợp lệ. Token scope theo caller/session; sequence/generation và source digest phải được kiểm tra |

ParameterType/validators không tự chứng minh hỗ trợ mọi type hoặc full catalog validation. Header chứa shapes cho fields đã có; semantics tiếp tục theo SWE.1. Enum ordinal không là wire ID. RpcTimeout/Disconnected/ProtocolFailure là client/binding errors cần map riêng khỏi business outcomes; timeout của mutation không chứng minh no effect.

Tracker không có dữ liệu actual hợp lệ phải trả absence/UNKNOWN theo tracking policy, không lấy desired values thay actual. Non-sensitive actual payload/redaction cần validate ở decode/output boundary. Types chưa quyết định digest algorithm, encoding, integer constraints hoặc exact byte budgets; chúng còn là CP-002/003/004 work.

### Field invariants cần giữ khi implement

| Field / group | Meaning / invariant |
|---|---|
| OperationRef.store_id/request_id + trusted principal | Dedupe/query key bind principal/store/request ID; fingerprint bao gồm immutable envelope. RPC request ID không thay key này |
| ChangeDraft.expected_revision/catalog_version | Baseline whole store và deployed schema dùng tạo patch; transaction recheck CAS, validation không reserve baseline |
| ClockStamp.boot_id/clock_id/monotonic_ms | Host monotonic context cho admission/report/stop; unknown/different clock không được so như timestamp cùng domain |
| ChangeRequest.not_after / RpcCallOptions.timeout | Admission ceiling bất biến / caller wait budget. Mất reply hoặc timeout không tự cancel admitted job |
| ParameterDefinition.minimum/maximum/maximum_characters/allowed_values/nullable | Validator kiểm tra theo declared ParameterType; không dùng optional absence như cho phép mọi input khi catalog rule bắt buộc |
| Value / PatchEntry | Monostate là explicit null, không là missing patch field. Vector giữ duplicate key tới validation; bool không được coercion thành integer |
| TargetRef + OwnerTarget.owner | Store lineage/revision/digest kèm owner context; pinned affected targets không bị thay bằng current desired khi query operation cũ |
| OwnerSnapshot.values/source/catalog_version/schema_version | Complete typed owner state và provenance; không lấp defaults vào persisted corruption hoặc thay secret reference bằng plaintext |
| CommittedSnapshot.global_revision/owners | Revision đúng durable transaction, owner revision/digest chỉ đổi khi owner content đổi; restart không tăng revision |
| CommitReceipt.content_fingerprint/pinned_targets/committed_at | Immutable committed result; receipt không là owner apply evidence. No-op representation và history qua boot cần SD-CFG-04 |
| OwnerSession fields / report_sequence | Current manager/owner/peer/reconcile binding; sequence tăng trong session, không wrap hoặc compare instance IDs theo thứ tự từ điển |
| TrackingMode / OwnerObservation.confidence/historical | Tracking policy độc lập current knowledge và retained historical fact; NotTracked không giả Unknown vì offline, historical không tự Live |
| actual_ref/actual_snapshot/attempt | Actual phải resolve/validate được với supported schema/digest; attempt outcome gắn đúng target. NOT_INITIALIZED có thể chưa có actual, không chế desired thành actual |
| SubscriptionToken / ConfigNotification.stream_sequence | Token current manager/peer và sequence theo stream; gap/coalesce dẫn tới latest snapshot/resync theo policy, không replay old manager event |
| LifecycleGate / StopContext / DrainBudget | Authority/gate khác stop intent và cleanup budget; giữ accepted stop ID/deadline. UNKNOWN không tự tạo stop, budget cleanup không cấp quyền mutation |
| StartOptions / StoreOpenOptions / ResourceLimits | Trusted paths/versions và finite settings; zero/default phải validate trước dùng, không mặc định unlimited. Proposed numbers vẫn ở SWE.1, chưa benchmark |
| ConfigError.safe_reason / owner/key/operation | Safe diagnostics đủ query/debug theo quyền; không echo raw credential, whole malformed input hoặc peer claims như trusted identity |

Các result/status có nội dung hợp lệ mới được trả success; null SnapshotPtr, empty manager context hoặc invalid enum không tự đại diện cho một view READY. Field shapes chưa thay codec/canonical encoding; adapter validate byte counts trước decode/queue admission và validate semantic fields sau decode.

## 4. Units và function groups

| Unit / source | Functions chính | Trách nhiệm |
|---|---|---|
| [ConfigMgr](../../sourceCode/services/configuration/service/include/ConfigMgr.hpp) | Start, ProvisionFreshStore, HandleMainEvent, BeginStop, FinishStop, 8 provider methods, ComposeView/ComposeViewForSnapshot | Composition root, lifecycle handler và API coordination; phân quyền trước gọi manager, không dồn business vào main handler |
| [ConfigInputMgr](../../sourceCode/services/configuration/service/include/ConfigInputMgr.hpp) | Start, OnMainEvent, StopAndDrain | Nhận subscribed external callbacks rồi post typed event tới MainLooper; không tiếp nhận RPC của Config |
| [ConfigValidateMgr](../../sourceCode/services/configuration/service/include/ConfigValidateMgr.hpp) | LoadCatalog, GetCatalog, ValidateChange, BuildCandidate; type/range/cross-field/owner checks | Trusted static catalog và candidate validation; không persist hoặc tự apply tại owner |
| [ConfigStoreMgr](../../sourceCode/services/configuration/service/include/ConfigStoreMgr.hpp) | InstallRecoveredState, ReadCommitted, ProposeChange, GetOperation, AttachObserverAndCapture, BeginDrain | Committed snapshot, operation ledger/reservations, mutation orchestration và publication ordering |
| [ConfigSubMgr](../../sourceCode/services/configuration/service/include/ConfigSubMgr.hpp) | Reserve, InstallInitial, CancelReservation, OnCommitted, OnOwnerFactsChanged, Unobserve, peer/drain methods | Subscription lifecycle, pending initial snapshot/latest updates và bounded delivery; notify không là owner apply ACK |
| [ConfigApplyStatusMgr](../../sourceCode/services/configuration/service/include/ConfigApplyStatusMgr.hpp) | OpenSession, RetireSession, AcceptReport, ReadOwnerViews, ProjectChange, disconnect/invalidation | Participating owner session/sequence/actual projection và pinned operation summary |
| [StorageWorker/SqliteConfigStorage](../../sourceCode/services/configuration/service/include/StorageWorker.hpp) | OpenAndRecover, Provision, Submit, ExecuteCommit, ReadReceipt, CloseAfterDrain; backend transaction functions | Worker đưa storage jobs lên StorageLooper; backend owns DB connection và atomic config/receipt transaction, chưa SQLite implementation |
| AdmissionGate / Contracts.hpp | Update, Admit, CloseForNewMutations | Helper dùng chung root/writer để đồng bộ admission với observed gate. Không thêm business component/process |
| [Proxy/Binding contracts](../../sourceCode/services/configuration/interface/Binding.hpp) | 8 API wrappers; encode/decode request/reply/notification; local listener registry | Ánh xạ typed API lên framework, không tạo protocol/router/connection engine mới |
| [ConfigMgrStub](../../sourceCode/services/configuration/service/include/ConfigMgrStub.hpp) | Invoke, Dispatch, Verify | Server entry point/metadata verification, decode và typed provider dispatch |
| [Socket adapters](../../sourceCode/services/configuration/service/include/SocketBindings.hpp) | Client Call/listener methods; server Register/CloseAdmissionAndDrain/Unregister; Send/Drain; Subscribe/UnsubscribeAndDrain | Required adapters trên shared framework Endpoint; declarations chưa kế thừa/import generic framework IService hoặc sửa dispatch |
| SocketLooperExecutor / ConfigTimerBinding | Post, CloseAdmissionAndDrain; Schedule, Cancel, StopAndDrain | Adapter dùng lại Looper/Handler library; post typed work và timer events, không viết thêm queue/thread framework |

Private helper names là intended responsibility, không phải thuật toán đã kiểm chứng. Concrete method bodies để sau theo user yêu cầu. Không Singleton; root được composition host tạo một instance và truyền dependencies.

## 5. Ownership và trạng thái nội bộ dự kiến

Concrete manager dùng unique_ptr<Impl> để giữ private layout trong lần skeleton này. Impl mới chỉ forward-declared; bảng dưới định nghĩa state nó sẽ giữ khi implement, không là fields đã có function bodies.

| Owner | State/tài nguyên dự kiến | Lifetime / ranh giới |
|---|---|---|
| Host composition | Shared IPC Endpoint, Looper instances/threads/executors, authorization/context verifier và external adapters | Outlive ConfigMgr/bindings; join từ host/safe context, không join thread đang chạy chính handler |
| ConfigMgr::Impl | Owned Validate/Sub/Tracker/Store/Worker/AdmissionGate và timer binding; shared InputMgr; borrowed ConfigDependencies refs | Start dựng graph trước subscribe; stop drain trước hủy. Storage backend unique ownership chuyển từ dependencies sang worker |
| Validate::Impl | Immutable deployed catalog và validator registry | Publish sau catalog validation; không runtime schema registration |
| Store::Impl | Committed snapshot, per-principal operation ledger, pending candidates/receipts và publication-order authority | Readers không sửa snapshot; recovery/commit install authoritative state; không xóa in-flight/unexpired receipts để nhận request mới |
| Sub::Impl | Registry token/peer/route/scope, initial-pending state, latest/coalesced payload và in-flight callbacks | Reserve chưa là subscription ready. Store capture/attach và pending buffer bảo vệ initial-to-successor boundary; failure cancel reservation |
| Tracker::Impl | Current manager/owner/reconcile sessions, increasing sequences và actual/history projections | Retire session khi registration thất bại/disconnect/replacement; chỉ valid owner evidence làm LIVE |
| Worker/backend::Impl | Backend connection, queued jobs, completion promises và resource accounting | Open/use/close trên StorageLooper. Capture job inputs bằng value/owned snapshots, không giữ reference tới RPC stack sau khi RPC hết |
| Proxy/client binding | Local listener registry, remote route/token mapping, shared process Endpoint | Registry cài trước Observe RPC. Retire/drain bảo vệ callback đang chạy; không gửi shared_ptr/raw pointer qua wire |
| Input/event source | Weak sink registration; handler chuyển MainEvent tới root | Root giữ strong InputMgr; unregister/drain và timer stop trước root destruction, lambda không gọi root sau hủy |

ConfigSubMgr.view_source là callback read-only của root ComposeView, không gọi khi giữ registry/publication lock. Constructor không chạy callback trong lúc graph chưa dựng xong. Socket adapters sharing Endpoint không tạo mỗi Proxy một connection riêng.

## 6. Execution và các luồng gọi

API methods chạy trên RPC service executor theo dispatch policy sẽ tích hợp. Handler của root chạy MainLooper. Worker/backend chạy StorageLooper. ConfigInputMgr.OnMainEvent là callback entry từ external event source, nó post copy tới main handler; tên method không có nghĩa callback đã ở MainLooper.

PlantUML views: [unit/class và ownership](diagrams/configuration-units.puml), [mutation/receipt](diagrams/configuration-mutation.puml), [subscribe/report](diagrams/configuration-observe-report.puml). [Startup](../swe2/diagrams/configuration-startup.puml), [stop](../swe2/diagrams/configuration-stop.puml) và [deployment](../swe2/diagrams/configuration-deployment.puml) thuộc SWE.2 và được dùng lại, tránh copy source vào hai phase.

Shared mutable state cần khóa/publication policy nhất quán giữa các executor. Declaration chưa implement mutex type, lock order hoặc strand change. GetConfig/Observe phải có coherent desired/actual view boundary; không chỉ ghép hai reads độc lập rồi gọi đó là atomic view. ComposeView và publication design được refine trước khi implement những functions này. Không giữ lock khi chờ storage, gọi listener, gửi RPC hoặc resolve view callback.

### Read/catalog và validation

1. Consumer gọi Proxy; binding encode/request qua existing Endpoint/Driver.
2. Stub Verify context, decode operation/payload phù hợp, gọi provider với TrustedCallContext.
3. Root authorize theo scope/action. GetCatalog gọi ValidateMgr; GetConfig gọi ComposeView; ValidateChange lấy committed baseline rồi validator.
4. Encode reply theo method; ValidateChange không reserve revision hoặc mutation state. Các malformed request/unsupported schema/errors không biến thành default success.

### ProposeChange và query

1. Root authorize write scope rồi gọi Store.ProposeChange với immutable request/context.
2. Store lookup retained/in-flight identity trước fresh admission/CAS, so immutable fingerprint; exact retry query/join, identity khác content bị reject.
3. ValidateMgr.BuildCandidate kiểm tra full merged snapshot. Store reserve operation/result capacity rồi gửi owned CommitWork xuống worker.
4. Worker.AdmissionGate.Admit kiểm tra gate/clock/deadline theo cùng admission authority; backend recheck CAS và atomic config+receipt transaction. Client timeout không tự revoke admission ticket.
5. Backend trả StorageCommitOutcome: receipt chỉ khi durability đã xác nhận; DefinitiveNoCommit chỉ khi có evidence; UncertainCommit chặn mutation mới tới recovery. Helper ticket không thay việc recheck CAS trong DB transaction.
6. Store PublishCommitted dùng candidate/durable outcome đúng revision, phối hợp Sub publication boundary; caller nhận receipt và notification được phát ngoài lock. RPC worker có thể đợi future trong budget, MainLooper/I/O/StorageLooper không bị chặn để chờ chính mình.
7. GetChangeResult lấy retained/in-flight/durable history theo quyền rồi Tracker.ProjectChange cho pinned owner targets. Receipt absence/expiry không chứng minh no effect.

### Observe, callback và unregister

1. Client RegisterLocalListener trước khi gửi Observe. Wire request chỉ có listener binding ID, scope và optional OwnerHello.
2. Stub lấy peer route từ verified context; Root authorize. Owner participating cần Tracker.OpenSession với catalog/current store; generic observer không bị buộc report.
3. Sub.Reserve tạo token/initial-pending registration. Store.AttachObserverAndCapture tham gia cùng publication-order authority với commit; Root.ComposeViewForSnapshot dựng initial view cho captured target và Sub.InstallInitial trước khi cho subsequent updates dispatch. Trong lúc đó pending latest buffer nhận commit mới, không gọi ra ngoài khi giữ fence.
4. Registration reply và initial callback có thể race; Proxy dùng local registry/context để xử lý. Sub gửi qua transport rồi client decode gọi onConfigChanged, không coi transport write là owner apply.
5. Nếu bước registration/session fail: CancelReservation/RetireSession và retire local binding theo outcome/lifetime policy. Nếu RPC reply mất cần bounded cleanup/resync, không giả server chắc chắn chưa đăng ký.
6. Unobserve kiểm tra caller/session token; stop new scheduling và retire client listener theo defined drain policy. Callback đã bắt đầu không tự biến mất; generation checks/drop late events và lifetime phải implement/test khi nối transport.

### Report và platform events

1. Root.ReportApplied authorize owner report, Tracker kiểm tra current session/lineage/sequence/digest và cập nhật actual/attempt fact.
2. Root báo Sub.OnOwnerFactsChanged; read/observe dùng actual fact riêng khỏi desired. Late old-target report hợp lệ không làm target mới APPLIED.
3. Event source gọi Input.OnMainEvent; Input post tới MainLooper rồi root.HandleMainEvent dispatch lifecycle/timer/peer/storage event.
4. Gate update áp dụng qua AdmissionGate; UNKNOWN chỉ chặn mutation. Peer disconnect retire subscription/current owner confidence, không xóa store/receipt.

### Start và stop

Giữ [SWE.2 §7](../swe2/configuration-manager-architecture.md) làm working draft. Start dựng object graph/runtime bindings, load catalog/recover store trước mở mutation; explicit ProvisionFreshStore khác normal ProposeChange. Main handler BeginStop đóng admission và khởi động bounded drain. FinishStop/host thread làm completion/join ở context phù hợp, không block MainLooper. Input/timers/callback/Stub in-flight đều phải drain trước destruction; deadline của Lifecycle không được reset. Abrupt kill dùng crash recovery, không giả graceful function được chạy.

## 7. Design patterns và phần còn để implement

Working choices: composition root + dependency injection; Proxy/Stub/Adapter cho IPC; Observer cho config callbacks; worker/executor isolation cho storage; pImpl giữ layout riêng; immutable snapshots và variant result/data types. Không thêm Singleton hoặc pattern chỉ để đủ danh sách học.

Các adapter là ports của framework đã chọn. SocketLooperExecutor cần native Handler bridge để dispatch work đã đăng ký với finite count/byte/lifetime; framework Looper hiện có không tự cung cấp typed Post này. Stub Invocations Serialized/Concurrent là integration options cần sửa/test ở SocketDesignService; declaration enum không làm source hiện tại tự concurrent. Numeric operation IDs/schema/transport error mapping, authentication verifier, digest, SQLite durability/quota, snapshot-view fence và callback drain vẫn là work chưa implement.

Thứ tự triển khai sau skeleton: public types/codec và binding proof; catalog/read/validation; store/admission/transaction/query; subscription/session/tracker; root/input/stop integration và fixtures. Có thể implement/test từng phần nhỏ. CFG-I1-A/B/C/D và AC ở SWE.2 tiếp tục là đầu vào, không đánh Pass vì có signatures.

## 8. Truy vết và kiểm tra

| Detailed units | SWE.2 / SWE.1 basis |
|---|---|
| Public API/Proxy/Stub/provider/codec/context ports | SWE.2 §§3–4/8; SWE-CFG-001/006/007/021/028/032; ADR-002 IPC-001..004 |
| Validate/catalog/value/patch types | SWE-CFG-002..005/016/028/035 |
| Store/worker/backend/admission/result types | SWE-CFG-007..015/026/027/029/031/032/034 |
| Sub/session/tracker/observations | SWE-CFG-016..025/033; CFG-AQ-001/002/004/005 |
| Root/input/execution/timers/lifetime | SWE-CFG-001/023/026/027/030/031/032/036; SWE.2 §§5/7 |

36-ID allocation đầy đủ vẫn ở SWE.2 §6; bảng này là grouping units, không tạo requirement mới hoặc thay responsibility owner/supervisor. Owner tracking field/session grouping là draft binding solution theo user clarification; affected SWE.1/CONFIG-OWNER-1 wording cần đồng bộ theo CP-006 trước business implementation.

Chạy `make check-config-declarations` từ repo root: compile mỗi public/internal header độc lập và aggregate translation unit bằng C++17, warnings-as-errors, syntax-only. Không link/instantiate concrete classes, không cần import Asio/SQLite cho declaration check. Đây là structural compilation evidence, không unit behavior tests, concurrency/deadlock/lifetime proof hoặc framework compatibility test. Functional SWE.4/SWE.5/CFG-I1 acceptance đều NOT RUN.

Evidence 2026-12-07: GCC14.2.0/Linux x86_64, target trên PASS15self-contained headers + aggregate translation unit với -Wall/-Wextra/-Wpedantic/-Werror. Static đối chiếu đủ8client/provider operations và trusted context phía provider; documentation checker PASS706local links/559requirement IDs/29existingPlantUMLenvelopes, whitespace check exit0. Không có new PlantUML source trong repo hoặc executable/main. Đây là assistant self-review, chưa user review từng signature hoặc independent review.

Đoạn evidence trên là checkpoint trước khi user yêu cầu bổ sung/publish full spec. Evidence của package function contracts/diagrams hiện tại ở [review record](../verification/configuration-swe3-review.md); không lấy số cũ làm kết quả kiểm tra mới.

## 9. State transitions và synchronization contract

Tên state dưới là mô tả private design, chưa thêm public enum hoặc method body. Header OperationPhase/ApplyPhase/TrackingMode vẫn là source cho data shape; không tạo state machine public khác chỉ để ghi tình trạng lifecycle.

| Owner/state plane | Chuyển trạng thái được phép | Điều kiện và effect |
|---|---|---|
| Root capability | Starting → catalog/read ready → mutation eligible | Store recovery và current gate là hai điều kiện riêng. Lifecycle đọc Config trước RUNNING không mở mutation |
| Root gate | RUNNING → UNKNOWN hoặc STOPPING | Đóng fresh admission. UNKNOWN có thể resync current NO_STOP; accepted STOPPING không mở lại vì old RUNNING, restart coordinator hoặc ignition đổi |
| Root teardown | StopDraining → final closure → closed | Giữ executors/refs sống tới supported drain boundary; outside observer xác nhận exit, cleanup ACK không là process exit |
| Store operation | New candidate → Queued → InFlight → Committed/Rejected/OutcomeUnknown | Candidate chưa desired; admission marker và CAS/commit khác nhau; terminal outcome mỗi operation không thay vì transport retry |
| Unknown persistence | OutcomeUnknown → authoritative recovery/query outcome | Chặn fresh mutation tới khi store authority được xác nhận; không tự chuyển về Rejected hoặc xóa receipt để chạy lại |
| Subscription | Reserved → initial pending → active → retiring → retired | Capture/attach cùng order authority với commit; pending latest giữ update trước InstallInitial; callback dispatch ngoài locks |
| Participating owner | New session/current Unknown → valid report Live → disconnect Unknown | Historical giữ riêng; session handshake không là actual confirmation. Valid old-target report chỉ cập nhật fact đó |
| Non-participating owner | NotTracked | Không auto Live/APPLIED và không bắt buộc ReportApplied; owner-specific behavior không bị đổi thành common confirmation requirement |
| Storage job/future | Reserved → posted → executing → one completion | Post reject/exception/drain đều release accounting và complete promise đúng một lần theo supported outcome; caller bỏ đợi không undo job |

Working synchronization direction: store có một publication-order authority cho committed snapshot và attach/capture; Sub có registry lock/retained callback ownership; Tracker có session/fact lock; worker/backend serialized trên StorageLooper. Root ComposeView phải đọc qua coherent projection boundary đã thiết kế, không giữ chéo Store/Sub/Tracker locks rồi gọi callback. Không định nghĩa một global lock bảo đảm atomic activation xuyên processes.

Exact mutex type/order, snapshot publication và sync wait placement chưa implement. Chúng được ghi vào SD-CFG-05/06/07; phần code trực tiếp liên quan phải chọn và test cơ chế cụ thể, không coi bảng direction là đã chứng minh thread safety.

## 10. Deferred design register

Các mục này làm rõ phần còn lại thay vì bỏ trống dưới chữ draft. Owner là Assistant + Developer/integrator khi triển khai function tương ứng; không tạo yêu cầu user phải tự chọn mutex/schema/SQL trước. Nếu phát hiện scope/business thay đổi thì thảo luận lại cùng requirements theo workflow hiện có.

| ID | Chi tiết cần refine | Artifact bị ảnh hưởng / khi cần giải quyết |
|---|---|---|
| SD-CFG-01 | Numeric operation IDs, canonical encoding/versioning, scalar/byte limits, malformed payload mapping | ConfigCodec/Stub/client binding trước wire implementation; CP-003/IPC-002/003. Enum ordinal hiện không là wire ID |
| SD-CFG-02 | Verified principal/peer source, permission mapping, OwnerHello/reconcile/session handshake và trusted test identity mode | Context verifier/authorization/ReportApplied/Observe trước exposure; IPC-001/CP-003/006. Endpoint ID/loopback không là auth proof |
| SD-CFG-03 | Native Handler bridge, count/byte accounting, framework Stub Serialized/Concurrent policy và executor sizing | Socket bindings/Looper adapter trước framework integration; TASK-019/IPC-002/003/006. Không bỏ strand toàn framework mặc định |
| SD-CFG-04 | SQLite transaction/schema/journal/synchronous, digest/canonical data, provisioning authority/marker, no-op receipt, retention qua boot, expiry dedupe và store quota | Backend/Store/Worker trước persistence bodies; CP-002/004/005. Không fake durable success hoặc dùng expired identity để blind replay |
| SD-CFG-05 | Coherent desired/actual projection boundary, lock ordering, exact candidate-to-committed publication và owner-revision accounting | ComposeView/Store/Tracker/worker completion trước concurrent implementations; giữ whole-store CAS và pinned target identity |
| SD-CFG-06 | Initial-to-successor barrier, pending coalescing, callback reply race, unsubscribe semantics và registration timeout cleanup | Sub/Proxy/listener transport trước observer implementation; VCFG-25/36. Callback đã bắt đầu không bị hủy bằng lời hứa suông |
| SD-CFG-07 | Future completion/drain, no-progress cycles, timer/weak sink lifetime, root/host teardown và original stop deadline | Runtime/Input/Worker/Stub/FinishStop trước asynchronous implementation; CP-003/IPC-003/005. Không join chính executor hoặc free target còn callback |
| SD-CFG-08 | Owner tracking adoption/wording delta, real-key validation/job/restart/effect contract và fixture scope | CONFIG-OWNER-1/affected SWE.1/real owner integration; CP-006. Fixture không chứng minh actual apps đã adopt |

Status của cả tám mục: **OPEN / refinement planned**. Được publish working spec không đóng các mục này hoặc toàn SWE.3 unit construction. Điều kiện release/complete runtime vẫn theo executable evidence; current delivery chỉ là detailed contracts và declaration skeleton theo scope user chọn.
