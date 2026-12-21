# ConfigMgr SWE.2 — Q&A và decision record

Ngày bắt đầu: 2026-12-05, Asia/Saigon. Participants: user và assistant. Status: thảo luận đang mở, chưa architecture baseline hoặc SWE.2 peer review.
Đọc cùng [architecture working draft](../../swe2/configuration-manager-architecture.md), [SWE.1](../../swe1/configuration-manager-requirements.md), [owner contract](../../swe1/configuration-owner-contract.md) và [fixture catalog](../../swe1/configuration-reference-catalog.md).

## Working agreement cho vòng này

User chọn ConfigMgr/SWE.2 trước và yêu cầu hỏi–đáp để học business. Assistant đưa tình huống cụ thể, giải thích current spec, tradeoff và đề xuất; user phản biện hoặc chọn behavior theo nhu cầu. Sau đó cùng chuyển behavior thành architecture/interface/state/verification decisions. Câu trả lời và agreement ghi theo đúng phạm vi, không suy toàn profile được user accept.

Không hỏi hàng loạt database/class/thread choices trước khi hiểu business. Mỗi vòng tập trung một vấn đề chính; thiếu kiến thức được giải thích ngay trong chat. Các điểm khác đủ đầu vào vẫn có thể phân tích độc lập, không tự quyết câu hỏi còn đang chờ user.

## CFG-AQ-001 — Latest desired state khi owner mất kết nối

**Status:** AGREED_BUSINESS_FLOW, user xác nhận ngày2026-12-06 qua mô tả Connectivity đăng ký/nhận event. Phạm vi agreement và phần thiết kế còn mở ghi ở cuối mục; chưa accept toàn profile.

Owner là process sử dụng configuration, ví dụ một timer fixture. ConfigMgr giữ desired đã lưu; owner xác nhận actual runtime. Giả sử quyền, normal-runtime admission, static validation, CAS và storage đều hợp lệ; owner chỉ mất kết nối với ConfigMgr, chưa nhận/activate target trung gian.

Teaching example dùng existing `fixture.telemetry.active_period_ms`; đây là timer fixture, chưa implement Telemetry app. `parked_period_ms=10000` vẫn nằm trong full owner snapshot, nên cả active2000 và5000 đều thỏa rule active<=parked. Exact increment fixture chưa được chốt.

| Mốc | Hành động / fact |
|---|---|
| R0 | Owner trước đó xác nhận active1000ms; sau disconnect, current actual knowledge UNKNOWN và report1000 chỉ historical |
| R1 | CLI đổi active2000ms, durable commit thành công; desired là2000, chưa được gọi APPLIED nếu thiếu current owner evidence |
| R2 | CLI đổi tiếp active5000ms với current expected revision, commit thành công trong lúc owner vẫn unreachable |
| Reconnect | Owner current session được xác thực và reconcile; cần quyết định có phải activate2000 trước5000 hay nhận latest full target5000 |

**Assistant recommendation:** owner nhận latest full target R2 và activate5000; receipt của R1/R2 vẫn được giữ/query theo existing bounded history contract, không yêu cầu thực hiện intermediate2000 chỉ để replay lịch sử. Đây là desired-state model, tách khỏi queue các business commands bắt buộc thực hiện lần lượt.

Current SWE.1 basis: SWE-CFG-009/010/011/016/022/023/033; CONFIG-OWNER-1 §§2–3/9. Khi current LIVE actual khớp R2, R2 có thể APPLIED; operation R1 vẫn giữ immutable commit outcome nhưng applied observation có thể SUPERSEDED theo summary precedence. Trong lúc owner còn UNKNOWN, không tự nhảy summary sang confirmed SUPERSEDED/APPLIED.

**Câu hỏi gửi user:** với case owner chưa nhận/apply các bản trung gian khi offline, bạn có đồng ý nó lấy và áp dụng latest snapshot5000ms khi kết nối lại, còn các lần đổi trước vẫn tra cứu được kết quả lưu theo history contract?

**Tradeoff:** bỏ intermediate activation giúp tránh chạy cấu hình đã bị thay thế; nếu cần mỗi lần đổi gây một tác vụ bắt buộc thì phải mô tả command/job semantics riêng, phân tích impact lên requirements/queues/recovery trước khi đổi model. Nếu target R1 đã được nhận/đang activate, local fencing và concurrent-commit visibility là tình huống khác sẽ bàn tiếp; không claim global atomic switch.

**Architecture implications đang phân tích:** desired store khác owner-state projection; operation history không là owner apply FIFO; reconnect cần current-snapshot/session protocol; notification phải có snapshot-to-successor fence/resync để không bỏ latest state.

**User response / decision — 2026-12-06:** user mô tả Connectivity đăng ký event cấu hình sau init-service; ConfigMgr notify giá trị mới nhất tại lúc đăng ký, rồi notify các thay đổi tiếp theo. Logic xử lý event là business của Connectivity. Ghi nhận đây là agreement cho latest-state initial/subsequent delivery và phân chia trách nhiệm, không phải hàng đợi bắt owner chạy lần lượt các cấu hình đã bị thay thế.

CLI thay chính sách ưu tiên wifi-first/cellular-first; Connectivity tự đánh giá path và điều khiển route theo policy. ConfigMgr vẫn kiểm tra quyền/schema và lưu thay đổi; owner xác nhận actual theo CONFIG-OWNER-1 hiện có. Nhận notification chưa chứng minh APPLIED.

**SWE.2 refinement do assistant đề xuất:** bước đăng ký phải có initial snapshot và successor stream liền mạch. Update phát sinh đúng lúc đăng ký phải thuộc snapshot ban đầu hoặc cập nhật tiếp theo; nếu không xác nhận được continuity thì gap/close và đồng bộ lại. Đây là yêu cầu về semantics cần binding hiện thực, chưa chọn lock/thread/IDL. Local init đủ để gọi IPC rồi đăng ký; phần business phụ thuộc cấu hình chỉ bắt đầu khi owner có cấu hình hợp lệ theo SRS riêng.

CP-001 numerical/whole-owner tradeoffs, CP-003 identity/schema/queue/fence binding và CP-006 real-owner adoption vẫn mở theo phần việc tương ứng. Chưa chọn fixture, storage hoặc đóng mọi gate từ agreement này.

## Các vòng dự kiến tiếp theo

### CFG-AQ-002 — Báo applied phải chỉ đúng bản cấu hình

**Status:** OWNER_BOUNDARY_CLARIFIED, user phản hồi ngày2026-12-06; common confirmation interface và owner-specific adoption tiếp tục refine. **Nguồn concern:** config_next_concern agent, read-only review theo yêu cầu user.

Connectivity nhận và áp dụng bản11 ưu tiên4G nhưng report tới chậm. CLI đã lưu bản12 ưu tiên Wi-Fi; owner chưa xác nhận áp dụng bản12. Khi report bản11 hợp lệ từ current owner session tới, ConfigMgr giữ desired bản12/Wi-Fi, actual fact bản11/4G; không đánh dấu bản12 APPLIED từ report đó và không bỏ actual fact chỉ vì desired mới hơn.

SWE-CFG-017/021/022/033 và CONFIG-OWNER-1 đã quy định hướng này. SWE.2 còn thiết kế ReportApplied và projection actual: target_ref, owner/manager/reconcile context, sequence và actual values/ref; một cờ success hoặc revision không rõ lineage/session là chưa đủ. Old-session/sequence-lùi phải bị xử lý khác với current-session report hợp lệ cho target cũ. Lỗi reachability của4G không tự chứng minh cấu hình policy chưa active.

**User clarification:** observer/notify là một chiều, không mặc định success/return. Tùy service/config, các cấu hình cần theo dõi áp dụng có thể dùng một API/RPC xác nhận riêng; business khi nào áp dụng hoặc confirm nằm trong spec owner. ConfigMgr vẫn được lưu/notify change mới khi chưa có confirm cũ. User chấp nhận trường hợp owner đã apply nhưng confirm chưa tới: owner tự đọc latest config và xử lý apply lại theo business của mình.

ConfigMgr không suy “chưa confirm = chắc chắn chưa apply”. Owner có thể bỏ qua bản đã trùng runtime hoặc thực hiện lại an toàn theo contract riêng; không suy mọi side effect đều lặp được. Contract chung chỉ cần mô tả notification và cách tiếp nhận/đối chiếu confirmation khi owner tham gia. Cần rà ảnh hưởng lên SWE-CFG-017/021/022/033 và CONFIG-OWNER-1 khi chốt scope owner cần report, tránh mặc định mọi parameter đều bắt buộc confirm. Chưa chọn report mode/schema hoặc đóng CP-006.

Chi tiết version/session/sequence của API confirm vẫn là thiết kế chung cần bảo vệ report cũ; không đưa logic network apply, job pins, restart hoặc cơ chế retry business của owner vào ConfigMgr.

### CFG-AQ-003 — Lưu cấu hình, revision và receipt cùng một lần

**Status:** EXISTING_REQUIREMENT_TO_DESIGN. **Nguồn:** config_next_concern agent theo yêu cầu user tiếp tục; chưa chọn backend. User xác nhận đã hiểu việc phục hồi bản cũ và không coi đây là câu hỏi nghiệp vụ cần quyết định thêm; assistant tiếp tục thiết kế theo các yêu cầu atomicity/recovery đã có.

Case: kho ởR10 ưu tiên Wi-Fi. RequestA123 đổi sang4G. ConfigMgr cần lưu giá trị mới, revisionR11 và receipt A123→R11. Nếu process bị kill giữa lúc ghi, restart phải phục hồi toàn bộ bản cũ hoặc toàn bộ commit mới theo supported crash model; không được ghép value mới với revision cũ hoặc thiếu receipt. Commit đã xong nhưng reply mất thì query A123 trả immutable outcome đã lưu.

SWE-CFG-008/009/010/014 đã yêu cầu CAS/atomic durable commit/outcome reconciliation. Concern SWE.2 là chọn storage backend và transaction/recovery boundary để hiện thực. Agent đề xuất SQLite transaction gồm config, revision và receipt; CAS kiểm trong cùng serialized write transaction. SQLite là thư viện embedded trong ConfigMgr, không cần thêm database server process. JSON/file vẫn là alternative nếu có journal/atomic install/recovery tương đương; không chỉ ghi nối tiếp các file.

SQLite chưa được user chọn. Chưa chốt WAL/synchronous settings, provisioning marker hoặc bảo đảm mọi dạng mất điện. Cần process-kill/restart và filesystem/durability evidence khi có implementation; missing/corrupt initialized store vẫn NOT_READY theo SRS, không tự reset defaults.

### CFG-AQ-004 — Phân chia component, API và callback event

**Status:** DIRECTION_AGREED, user đề xuất component và làm rõ interface ngày 2026-12-06; allocation chi tiết vẫn là SWE.2 draft.

User đề xuất ConfigMgr chứa ConfigInputMgr, ConfigStoreMgr, ConfigValidateMgr, ConfigSubMgr và Apply Status Tracker. ConfigMgr có handler riêng cho timer, watchdog và internal event. Các component thuộc cùng process Config-service; không phải các service/process mới.

- ConfigInputMgr tiếp nhận callback event mà ConfigMgr đăng ký từ service bên ngoài. Không gộp API RPC do Config cung cấp vào component này.
- ConfigStoreMgr điều phối đọc/thay đổi desired config, thứ tự mutation và kết quả request. Storage execution có thể tách khỏi nơi điều phối.
- ConfigValidateMgr giữ catalog/owner/type/range/default và các quy tắc kiểm tra khai báo được; không nhận business áp dụng của owner.
- ConfigSubMgr quản lý các bên đăng ký nhận cấu hình từ Config và việc cung cấp initial/latest notifications.
- Apply Status Tracker tiếp nhận/theo dõi confirm cho những owner/config có yêu cầu; không biến observer notify thành request bắt buộc có success response.

IConfigMgr là contract API; Proxy phía caller vận chuyển RPC, Stub phía Config giải mã rồi gọi implementation. Abstract interface không tự là Proxy hoặc một process. User xác nhận **IConfigListenMgr khai báo callback onConfigChanged(...)**; service nhận cấu hình implement listener. API đăng ký/hủy đăng ký được khai báo riêng khỏi callback, exact interface grouping còn thiết kế. Cơ chế vận chuyển callback dùng binding của SocketDesignService, không mặc định là remote Binder object.

### CFG-AQ-005 — RPC executor, hai Looper và dependency sửa Stub

**Status:** DIRECTION_AGREED, user xác nhận ngày 2026-12-06 rằng cần điều chỉnh dispatch của SocketDesignService. Exact dispatch policy/API, locking và budgets chưa chốt hoặc implement.

User chọn tái sử dụng thư viện Looper: các handler có thể dùng chung MainLooper; tác vụ storage chặn lâu chạy trên một StorageLooper/thread riêng, không xây thêm cơ chế queue riêng trùng chức năng. Đây là worker nội bộ, không thêm business component/process. Backend SQLite vẫn là proposal của CFG-AQ-003.

User sửa đề xuất assistant đưa mọi RPC qua InputMgr/MainLooper: API được tiếp tục xử lý trên RPC executor. Chỉ công việc cần handler mới post sang Looper; mutable state được truy cập từ nhiều executor phải có quy tắc đồng bộ nhất quán. Một instance ConfigMgr đủ cho process; Singleton pattern không thay thread safety và chưa được chọn làm yêu cầu.

Nguồn đã đọc tại [Stub.cpp@d057cda](https://github.com/Thanhnt-64/SocketDesignService/blob/d057cda99ac0face8a1079d4ea95a1c60db43b82/framework/rpc/src/Stub.cpp): asyncInvoke post lên Asio strand của Stub rồi gọi IService::invoke đồng bộ. Cùng Stub chưa chạy nhiều invocation song song; strand không tự đồng bộ với MainLooper/StorageLooper và không bảo đảm thread cố định trên executor nhiều thread. Không gọi đây là Binder thread hoặc cho rằng Asio executor đã là Looper.

**Dependency đã ghi nhận — TASK-019, IPC-002/003:** điều chỉnh chính sách dispatch để service có thể cho phép invocation chạy song song theo contract đã review. Chưa chọn việc bỏ strand toàn framework, default policy, số worker hoặc phân nhóm operation. Phải giữ identity/context, correlation, exception/completion handling, admission/resource bounds, lifetime/drain và timeout semantics. Framework thay đổi có review/tests/version pin riêng; chưa sửa source hoặc import dependency trong vòng này.

**Phương án assistant đề xuất cho bước thiết kế tiếp:** đọc catalog/snapshot an toàn và validation chạy trên RPC executor; mutation được tuần tự hóa tại storage transaction, bao gồm kiểm tra revision và commit config/metadata/receipt. Sau commit mới công bố committed snapshot và phát notification theo thứ tự được thiết kế. Không giữ mutex khi chờ storage, gọi RPC hoặc gọi listener. Initial snapshot/subscription/commit handoff cần cùng ranh giới thứ tự; chỉ thêm mutex rời rạc chưa chứng minh không hụt update.

Với invoke đồng bộ hiện tại, invocation đợi storage có thể chiếm worker và chặn strand hiện có. Thiết kế dispatch phải làm rõ nơi chờ, deadline/admission, khả năng phục vụ API đọc, và tránh vòng đợi giữa executor/Looper. Không block MainLooper hoặc I/O executor cần cho completion, không trả PERSISTED trước durable commit. Deferred reply chưa là tính năng có sẵn của contract invoke đã review.

**Việc kỹ thuật còn phải hoàn thiện trong SWE.2:** interface/operation allocation và callback lifetime; state ownership/critical sections và subscription ordering; startup/drain/stop với in-flight RPC/storage; finite queues/payload/deadline/backpressure; requirement allocation và integration criteria. Chưa thấy câu hỏi nghiệp vụ mới cần user quyết định tại checkpoint này; đây không phải kết luận SWE.2 đã hoàn thành hoặc mọi CP/IPC gate đã đóng. Những thay đổi scope/business phát hiện trong thiết kế sẽ được đưa lại thảo luận.

### CFG-AQ-006 — Giao assistant liệt kê API, giữ technical design ở mức draft

**Status:** USER_AUTHORIZED_DRAFTING, ngày 2026-12-06. User hiểu API inventory dựa trên business SWE.1 và giao assistant thực hiện, không yêu cầu user tự đủ scope liệt kê. Ba nhóm concurrency/subscription/timeout-shutdown được draft trước, refine khi implement để học qua kết quả thực tế; đây không phải acceptance từng API hoặc bỏ yêu cầu thread safety/recovery.

Assistant đã thêm inventory ngay trong [architecture working draft §§4–5](../../swe2/configuration-manager-architecture.md), không tạo thêm spec độc lập: IConfigMgr giữ 7 semantic APIs của SWE.1, đề xuất UnobserveConfigChange để hủy subscription, IConfigListenMgr giữ callback onConfigChanged phía consumer. Bảng có mục đích/input/result/component và execution/trace sơ bộ; chưa chốt C++ signature, codec hoặc numerical budgets.

Ba technical drafts ghi phương án ban đầu cùng các tình huống cần kiểm chứng; việc lựa chọn dispatch/locks/callback drain được làm rõ theo increment và cập nhật spec khi implementation cho thấy cần đổi. SocketDesignService dispatch vẫn là dependency TASK-019/IPC-002/003, chưa implement trong vòng soạn tài liệu này. Observer không bắt buộc confirm; scope report của owner/config vẫn theo CFG-AQ-002 và cần đồng bộ affected SWE.1/owner contract. Không thêm process hoặc diagram file; diagram proposals tiếp tục review ở chat trước khi lưu.

### CFG-AQ-007 — Review API/component và ba main sequences trên chat

**Status:** DIRECTION_REVIEWED_BY_USER, ngày 2026-12-06. User trả lời “okee đó, tiếp đi” sau API list, component view, rồi sau ba sequences registration/initial notification, ProposeChange/persist/notify và ReportApplied. Ghi nhận hướng phân chia và luồng nghiệp vụ đã được review, không tự nâng thành exact class/locking/dispatch/storage acceptance hoặc SWE.2 baseline.

Các source PlantUML được trình bày trong chat; chưa lưu vào repo theo cách làm review diagram trước. Luồng IPC/RPC được gộp theo contract, không giả current Stub đã có concurrent dispatch. Notify không là apply confirmation; partial/uncertain commit không được trả PERSISTED. Callback ordering và waits tiếp tục draft theo CFG-AQ-005/006.

### CFG-AQ-008 — Allocation và startup/stop draft

**Status:** ASSISTANT_DRAFT_FOR_REVIEW, ngày 2026-12-06. User yêu cầu tiếp tục sau main sequences. Assistant phân bổ đủ 36 SWE-CFG IDs và ghi startup/stop trong [architecture working draft §§6–7](../../swe2/configuration-manager-architecture.md); user chưa review các nội dung mới tại thời điểm soạn.

Allocation ghi component chính và phần phối hợp, giữ owner activation/fencing/secret resolution/job pins, supervisor restart/exit và verification evidence ngoài Config. Không nhận mọi behavior SWE.1 thành business nội bộ của Config hoặc coi đủ ID là implementation coverage.

Startup tách catalog/data readiness khỏi normal mutation admission: read committed R0/recovery không đợi Lifecycle RUNNING; explicit fresh provisioning có authority riêng, không suy từ missing file. InputMgr resync current gate trước mở mutation; tracker restart không phục hồi historical actual thành LIVE. Stop đóng new mutation, xử lý already-admitted work trong remaining deadline hiện có, UNKNOWN không tự tạo stop intent; final drain/IPC/storage/thread lifetime tiếp tục draft để refine khi implement. Không thêm timeout/process/enum public hoặc sửa nguồn IPC.

### CFG-AQ-009 — Giữ startup/stop làm working draft để triển khai thử

**Status:** ACCEPTED_AS_WORKING_DRAFT_BY_USER, ngày 2026-12-07. User: “oke, lấy tạm draft đi, sau lỗi thì fix bug rồi sửa lại spec đoạn này là được. Tiếp đi”. Phạm vi là dùng startup/stop draft làm hướng làm việc và refine khi implementation phát hiện vấn đề; không tuyên bố mọi profile đã baseline, không yêu cầu hoàn hảo từng mutex/lifetime detail trước khi học qua code.

Khi phát hiện implementation khác behavior đã thống nhất thì sửa bug; đổi phương án thiết kế thì cập nhật SWE.2/SWE.3 và tests, đổi business behavior thì đối chiếu SWE.1/rationale. Assistant tiếp tục các việc kỹ thuật trong scope, không thêm permission gate cho fix thường lệ hoặc đổi expected result để che lỗi.

### CFG-AQ-010 — Deployment tối thiểu và CFG-I1 proposal

**Status:** ASSISTANT_PROPOSAL_FOR_REVIEW, ngày 2026-12-07. Assistant soạn [architecture §8](../../swe2/configuration-manager-architecture.md): một Ubuntu host, 4process nền Driver/Config/owner-fixture/Lifecycle-fixture, CLI và runner chạy theo scenario. Không gộp business services hoặc biến fixture thành app/service sản phẩm.

Đề xuất giữ deployed CFG-SIM-1 catalog, dùng full telemetry timer snapshot để quan sát effect, cho participating owner fixture confirm riêng. SQLite embedded là working backend proposal do assistant chọn để chuẩn bị increment, chưa user chọn riêng hoặc có durability proof. Lifecycle fixture chưa là real LifecycleMgr/supervisor; catalog chưa có real Lifecycle keys, test chỉ chứng minh Config read readiness không phụ thuộc RUNNING. Source IPC hiện vẫn d057cda reference, integration phải pin SHA thực tế sau dispatch/binding changes.

CFG-I1 có 4work packages và10acceptance criteria planned/NOT RUN, mapping tới existing VCFG cases; chưa thay toàn bộ verification strategy hoặc chứng minh cả 36requirements. Auth identity model/resource/durability settings ghi rõ theo affected increment; injected trusted test context nếu dùng không là production auth evidence. Sau user review proposal, bước tiếp là SWE.3 package đầu rồi implementation; không code/source IPC/diagram file trong vòng tài liệu này.

### CFG-AQ-011 — Define toàn bộ ConfigMgr, skeleton trước business

**Status:** USER_AUTHORIZED_DEFINITION_AND_SKELETON, ngày 2026-12-07. User yêu cầu “define hết”, vào code trước hết chỉ khung class/function và luồng; business cụ thể trong function để sau. Scope hiểu theo cuộc trao đổi là ConfigMgr và required adapters/helpers, không mở implementation các service/app khác.

Assistant tạo [SWE.3 detailed design](../../swe3/configuration-manager-detailed-design.md) cùng public/internal C++17 headers, public Proxy/listener, sáu managers, typed provider/Stub/codec và storage/runtime adapters. Nontrivial functions chỉ declaration, pImpl forward declarations; aggregate syntax-check translation unit không instantiate/link service. Không có stub function trả success giả hoặc business bodies.

Client IConfigMgr giữ 8 operations; root implement IConfigProvider cùng operation shape với explicit TrustedCallContext do verified binding cung cấp. Đây là detailed binding refinement, không thêm public RPC hoặc process. Listener shared_ptr chỉ local, wire dùng binding ID/route scope theo verified peer. Types có immutable snapshot pointers, typed variant result/patch và optional owner tracking; crypto/wire/SQL/dispatch/locking vẫn chưa implement.

Giữ working draft và CFG-I1 direction để tiếp tục; class/header details do assistant đề xuất, chưa user review từng signature hoặc independent review. Framework/SQLite chưa import, core Stub dispatch chưa sửa; target Make chỉ compile declarations. Business implementation tiếp tục theo từng function/increment sau bước skeleton, không tự fill trong vòng này.

### CFG-AQ-012 — Hoàn thiện spec SWE.3 và publish một commit

**Status:** USER_AUTHORIZED_SPEC_COMPLETION_AND_PUSH, ngày 2026-12-07. User yêu cầu “thêm đầy đủ spec swe3 rồi push commit đi”. Authorization bao gồm hoàn thiện bộ spec/header skeleton hiện có và lưu source diagrams cần cho bàn giao; vẫn giữ instruction declaration-only, chưa viết business bodies hoặc sửa core IPC.

Assistant bổ sung SDD-CFG-001v0.2, function contracts cho tất cả function groups, field invariants/state transitions, deferred register SD-CFG-01..08 và review/36-ID unit trace. Diagrams source cho component/units/mutation/observe/startup/stop/deployment được lưu kèm spec; các direction đã thảo luận trên chat, exact low-level policies vẫn draft theo register. Self-review/compile/syntax evidence không là independent/runtime acceptance.

Giữ branch project-setup, gom các thay đổi local từ f7e75b5 thành đúng một commit mới cho đợt publish; không amend lịch sử đã chia sẻ, force-push hoặc merge master. Final push result/remote SHA được kiểm tra sau khi concrete package và checks hoàn tất.

### CFG-AQ-013 — Source layout, binderSocket/dev và template chung sau

**Status:** USER_SELECTED_LAYOUT_AND_SOURCE, ngày 2026-12-14. User thay hai source roots interfaces/services bằng sourceCode/services/configuration/{service,interface}, các service tiếp theo theo cùng module shape. IPC nằm ở sourceCode/binderSocket; user chỉ rõ [SocketDesignService/tree/dev](https://github.com/Thanhnt-64/SocketDesignService/tree/dev), báo đã test tương đối ổn định.

Assistant chuyển nguyên ConfigMgr skeleton, giữ include namespace/API và method declarations. Clone IPC bằng Git submodule, pin actual dev checkout ff7498ae8e0a16435867829db87bae4a4802264d; đây là engineering packaging choice cho yêu cầu clone/source location, không coi user đã chỉ định cơ chế submodule. Parent pin giữ reproducibility, branch dev dùng cho update có chủ đích, không auto-update trong build/check.

Format/template build/bootstrap/IPC/lifecycle chuẩn được refine khi triển khai service/app cụ thể đầu tiên, rồi dùng cho các service sau. Managers/units/detail design theo business mỗi service; không tự tạo thêm template engine, framework hoặc business implementation trong task đổi layout. Core IPC giữ nguyên; đọc Stub ở ff7498a vẫn thấy strand/sync invoke, nên dispatch/adaptation được đánh giá khi làm binding tương ứng. Clone/source smoke checks không thay native runtime/TCU evidence hoặc đóng CP/IPC gates.

User sau đó yêu cầu push migration. Gộp layout/build/docs/submodule pin thành một commit project-setup; không sửa/push source upstream hoặc merge master. Source pin có thể clone lại từ upstream dev, exact parent commit/push result theo Git history.

### CFG-AQ-014 — Làm phẳng header folders theo screenshot

**Status:** USER_SELECTED_HEADER_LAYOUT, ngày 2026-12-14. User chỉ rõ bằng screenshot: bỏ include/tcu/config dưới interface và bỏ tcu/config/service dưới service/include. Kết quả public header trực tiếp interface/*.hpp, private header trực tiếp service/include/*.hpp; .cpp vẫn service/src/.

Assistant chuyển15headers, rút gọn include directives theo filename, update Make/include paths và các spec links. Namespace C++/class/method signatures và business scope giữ nguyên; binderSocket dev checkout không sửa. Include directories gắn với target/module, không export private headers của tất cả service vào một global search path. Task này không thêm function bodies hoặc tự đổi library/template.

### CFG-AQ-015 — Cập nhật binderSocket và review template v0

**Status:** USER_REQUESTED_DEPENDENCY_UPDATE_AND_PUSH, ngày 2026-12-14. User báo upstream dev mới, yêu cầu pull rồi push phần đang làm; ví dụ service template mới được review để đánh giá, đề xuất cải thiện và thảo luận, chưa phải final.

Assistant pull ff-only từff7498a tới085a1526794403d66db5eba5a31c753cc67534bb, không sửa source upstream. [Review record](../../verification/bindersocket-service-template-review.md) ghi hướng shared interface/Process/Binder nên giữ và BTR-01..06 cần làm rõ khi áp dụng vào TCU. Existing upstream suite PASS trên Linux x86_64, không thay ConfigMgr integration/BBB evidence. Push đúng một parent commit project-setup gồm header refinement, pin mới và review notes; không tự final hóa template, đổi business contracts hoặc implement bodies.

## 2026-12-06 — User chọn cách trình bày spec

User yêu cầu giải thích ConfigMgr, vai trò owner contract và một số requirements trước khi tiếp tục thiết kế. Sau khi review mẫu SWE-CFG-008 gồm purpose/example/exact rule/error/verification, user chọn bỏ example và verification trong từng requirement, áp dụng cách viết dễ hiểu cho mọi service specs có cùng vấn đề. [Quy ước](../../swe1/reading-guide.md) và [đối chiếu biên tập](../../verification/spec-readability-review.md) ghi thay đổi. Đây là agreement về cách trình bày, chưa phải câu trả lời CFG-AQ-001, CP-001 hoặc quyết định lưu trữ/IPC binding.
