# Handoff — Diagnostic V2

**Task đang chạy: user yêu cầu V2 hoàn thiện sau V1.** Đọc [checkpoint V2](diagnostic-v2-progress.md) trước; V1 f22c1ca đã publish, không gộp/reset về d8f17b2 theo hướng dẫn lịch sử phía dưới. V2 implementation/test đã hoàn tất:17fast+1longPASS, kernelhostruntimeBLOCKED; xem verification/currentcheckpoint trước mọi hànhđộng. Agents đã kếtthúc, khôngrerunhoặcrewritepublishedhistory khi sourcekhôngđổi.


Ưu tiên mới nhất: **Diagnostic V1 đã code, chạy thông luồng và hoàn thiện bàn giao trong SIMCAN-USERSPACE-V1**. Đọc [checkpoint V1](diagnostic-v1-progress.md) trước mọi công việc; file giữ mục tiêu/authorization, latest state, exact commands, gaps và bước tiếp tục khi credit reset. [Run guide](../../sourceCode/diagnostic-v1.md), [design](../swe3/diagnostic-v1-design.md), [independent evidence](../verification/diagnostic-v1-verification.md). Full suite18PASSgroups/19IDs,5PARTIAL, kernel BLOCKED; local Diagnostic và kernel backend chưa implement. Check Git remote trước publish/resume. Các checkpoint draft dưới đây là lịch sử.


Ưu tiên user ngày2026-12-16: tiếp ADA draft. [Module README](../../sourceCode/services/ada/README.md) có luồng, sáu file C++, build/run, trace Markdown và evidence. Tester API Execute nhận logical request, validate physical CURRENT_TCU22F190 rồi gọi RemoteDiag bằng typed Proxy trên service executor. InputMgr chỉ external events trên MainLooper. Unknown target/invalid/unsupported profile không dispatch; request hợp lệ nhận NotImplemented vì RemoteDiag chưa nối Diagnostic/MCU.

TASK-034 host integration đã PASS: Driver, ADA, RemoteDiag và tester là process riêng; kiểm rejected requests không forward, missing provider, malformed backend reply, fresh resolve sau restart, callbacks và SIGTERM. `make build-ada`/`make test-ada` và `make check-ada-declarations` cần ASIO_INCLUDE nếu standalone Asio không ở /usr/include. Client fixture generate vào ignored build/; service main giữ trong ADAMgr.cpp dưới macro như RemoteDiag.

Profile/error wire schema là draft, không final ICD hoặc full SWE.2/3. Một final error result chưa là full responses[] contract. UDS SID/DID/NRC/78 response validation, actual PN/session/TesterPresent, ADA queue, auth và nested deadlines còn gate trong DP; typed wrappers hiện vẫn dùng5s defaults mỗi hop, chưa chứng minh outer timeout result sẽ về trước caller. Bảng trace chỉ Partial/Deferred đúng phạm vi, không lấy IPC PASS thay product requirement verification. Tiếp theo review code/profile rồi chọn backend increment.

RemoteDiag draft đã publish ởd8f17b2 và giữ sáu file/ba API như checkpoint trước. ConfigMgr vẫn giữ spec/skeleton, chưa tiếp business. Trao đổi về SSH/TLS/SecureTelemetryApp và ALM Markdown trước đó là learning suggestions, chưa tự thêm app hoặc một ALM registry toàn dự án.

## Checkpoint ConfigMgr trước khi đổi ưu tiên

Cập nhật 2026-12-15, Asia/Saigon (tiếp phiên 2026-12-14). Package ConfigMgr SWE.2/SWE.3 spec/skeleton trước là2cb8bb5; source-root migration CFG-AQ-013 đã publish ởa33a3d6. [Layout hiện tại](../../sourceCode/README.md): ConfigMgr ở sourceCode/services/configuration/{service,interface}, IPC tại sourceCode/binderSocket, pin dev@085a152 sau yêu cầu cập nhật mới. Common implementation template làm khi bắt đầu service/app cụ thể đầu tiên; business/detail design theo từng service, native integration/business bodies vẫn để sau.

Header refinement CFG-AQ-014: public *.hpp nằm trực tiếp interface/, private *.hpp ở service/include/, .cpp ở service/src/; không còn include/tcu/config hoặc tcu/config/service directories. Namespace C++ giữ nguyên, includes dùng filename qua target include dirs. TASK-030 compile/link/source checks PASS. Theo CFG-AQ-015, user yêu cầu push refinement cùng pin IPC mới trong đúng một commit project-setup; exact publication result theo Git history/remote.

[Review template v0](../verification/bindersocket-service-template-review.md) đã có: shared interface, Process/Binder và bootstrap gọn là hướng tốt. Existing upstream suite PASS trên Linux x86_64. BTR-01..06 là đề xuất cần thảo luận, chưa user acceptance hoặc final template; ưu tiên lifecycle/readiness/stop, caller context/timeout rồi dispatch/callback ownership trước ConfigMgr native binding. Chưa sửa upstream hoặc triển khai thêm business bodies.

## Đọc đầu phiên

User đã chọn cách viết dễ hiểu ngày2026-12-06. Đọc [quy ước spec](../swe1/reading-guide.md), [review biên tập](../verification/spec-readability-review.md), rồi đọc các requirement bằng heading/anchor thay cho bảng nén cũ. CFG-AQ-001 agreement chỉ có phạm vi notification/owner responsibility; không accept toàn bộ profile hoặc tự đóng CP/IPC gates.

1. [Status](status.md), [ADA module](../../sourceCode/services/ada/README.md), [ADA SWE.1](../swe1/ada-requirements.md) và [diagnostic open points](../proposals/diagnostic/open-points.md) cho task hiện tại.
2. Khi quay lại ConfigMgr: [SWE.3 design](../swe3/configuration-manager-detailed-design.md), [SWE.2](../swe2/configuration-manager-architecture.md) và [Q&A](../proposals/configuration/swe2-discussion.md); scope CFG-AQ-011 là declarations/flows, business để sau.
3. [ConfigMgr SRS](../swe1/configuration-manager-requirements.md), [owner contract](../swe1/configuration-owner-contract.md), [fixture catalog](../swe1/configuration-reference-catalog.md) và [review](../verification/configuration-manager-review.md).
4. [ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md), [SYS.3/catalog](../sys3/service-catalog.md) và [SYS.2](../sys2/README.md) cho dependency/ownership/parent requirements.
5. [SWE.1 reading index](../swe1/README.md) và [core-service batch review](../verification/core-service-drafts.md) khi cần các service khác. Peer-agent reviews là document evidence; product procedures vẫn NOT RUN.

## Trạng thái và giới hạn

Reading index có 11 service SRS drafts, gồm các diagnostic services/adaptation đã bổ sung qua refinement. Đây không là số SoftwareItems chính thức, số service đã code hoặc baseline acceptance. Telemetry, Cloud MQTT, NTRIP và SOME/IP app SRS chưa viết theo ưu tiên của user; không lấy correction sink hoặc GGA input API để gọi NTRIP app đã xong.

Agents được ủy quyền chọn engineering defaults có ghi nguồn. Các profile/mapping/caps mới là Proposed, có thể đổi qua versioned change/impact review khi thiết kế chi tiết. Không tự sửa quality/source authority đã thống nhất hoặc biến draft thành user acceptance.

Các ownership cần giữ: Power là canonical ignition; VehicleData chỉ project có current confidence/history riêng; Health giữ owner-reported facts khác derived liveness; Connectivity sở hữu scoped Linux route effect; Positioning giữ GNSS và receiver sink, future NTRIP giữ caster/GGA/stream workflow.

## Checkpoint SWE.2 ConfigMgr — tạm dừng

- Review findings và gate liên quan trước affected implementation; không yêu cầu chốt mọi app mới được bắt đầu một core increment.
- Lập verification strategy/matrix toàn dự án từ requirement/case trace đã có, pin SoftwareItem/system-element allocation để phân biệt SWE.5 với SYS.4. [ASPICE mapping](aspice-mapping.md) giải thích verification cần chuẩn bị sớm, thực thi khi có implementation/test object.
- Current slice đã chọn ConfigMgr/SWE.2; thảo luận từng scenario rồi chuyển sang component/interfaces, runtime/deployment và verification criteria. Vertical slice CLI/IPC/ConfigMgr/owner fixture là working proposal, exact fixture/API/acceptance còn thảo luận; chưa giao code hoặc chốt class/thread model.
- CFG-AQ-004/005 đã có direction: sáu component theo user; InputMgr chỉ nhận subscribed external events; IConfigListenMgr là callback onConfigChanged phía consumer; RPC được tiếp tục trên Asio service executor. MainLooper cho handlers và StorageLooper/thread riêng dùng cùng Looper library. Chưa chọn Singleton; state đa executor cần đồng bộ. User đồng ý dependency sửa Stub dispatch của SocketDesignService: source d057cda còn strand mỗi Stub và synchronous invoke. TASK-019/IPC-002/003 chưa implement; không bỏ strand toàn cục theo suy đoán. Bước tiếp là operation/interface/threading contracts, state/notification ordering, stop/drain và concurrency verification criteria; diagram tiếp tục review trong chat trước khi lưu.
- CFG-AQ-006: user giao assistant list API theo SWE.1 và giữ ba nhóm kỹ thuật ở mức draft, refine khi implement. Architecture working draft §4 có 7 API của SWE.1, UnobserveConfigChange do assistant đề xuất và IConfigListenMgr/onConfigChanged; §5 có ba technical drafts. Direction API/component/main sequences đã được review tại CFG-AQ-007; exact signatures/framework change/numerical budgets chưa chốt hoặc implement. Không mở lại hàng loạt mutex/thread Q&A trước.
- CFG-AQ-007/008: user đã review direction API/component và ba main sequences trên chat. Allocation đủ36SWE-CFGIDs (§6) và startup/stop (§7) giữ owner/supervisor/verification responsibilities bên ngoài Config. Data read readiness độc lập mutation gate; stop dùng deadline hiện có, UNKNOWN không tự tạo stop intent.
- CFG-AQ-009/010 là checkpoint mới: user ngày2026-12-07 nhận startup/stop làm working draft để refine khi implement. Assistant đề xuất CFG-I1 (§8): một Ubuntu host,4process nền Driver/Config/owner-fixture/Lifecycle-fixture, CLI/runner theo scenario; timer fixture giữ full telemetry snapshot và có confirm, các real apps để sau.4work packages/10AC còn planned/NOT RUN, SQLite là working proposal, auth/budgets/dispatch/storage evidence chưa có. Review deployment/increment scope rồi chuyển SWE.3 package đầu (TASK-027) và implement; diagram proposals vẫn review chat trước khi lưu.
- CFG-AQ-011 hiện là scope mới nhất: user giao define toàn bộ ConfigMgr trước, vào code chỉ class/function declarations và luồng, business để sau. SWE.3 document + C++17 headers/aggregate check đã có; root implement IConfigProvider với trusted context, client dùng IConfigMgr/Proxy, listener chỉ local qua binding ID. Nontrivial function bodies chưa viết; concrete classes chưa link/instantiate. Review units/signatures tiếp theo, chỉ chọn business implementation khi bước đó được giao; không tự điền toàn bộ logic để làm skeleton runnable. Framework/SQLite chưa import và dispatch chưa sửa.
- CFG-AQ-012 là publication scope mới nhất: hoàn thiện và push full SWE.3 package, vẫn declaration-only. Function contracts đã cover29classes/135named method declarations,15headers; có field/state invariants,36-ID unit trace, SD-CFG-01..08 và7diagram sources. Diagram direction đã review ở chat, sources hiện lưu cùng package. Header compile/PlantUML syntax pass; mọi functional/concurrency/IPC/SQL/BBB proof vẫn NOT RUN. Bước tiếp theo review method contracts rồi chọn function business, không coi package publish là mọi SWE.3 unit construction đã xong.
- CFG-AQ-013 là source-root decision: không dùng hai root interfaces/services nữa; module ConfigMgr giữ đủ15headers + aggregate TU ở sourceCode/services/configuration/{interface,service}. CFG-AQ-014 làm phẳng include tree, giữ C++ namespace/API. Git submodule binderSocket ban đầu dev@ff7498a, nâng lên dev@085a152 theo CFG-AQ-015; giữ upstream code nguyên trạng. `git submodule update --init --recursive` lấy đúng parent pin, không tự update remote HEAD.
- TASK-029 relocation/checkout đã self-check PASS compile15headers+TU, doc links và source-equivalence (15files byte-identical, một comment-only edit); upstream checkout sạch, gitlink dev pin đúng. User yêu cầu publish đúng một commit mới; dùng Git history/remote để xác định exact layout revision. Template chuẩn/binding/native runtime integration là bước triển khai service tiếp theo.
- Các proof cần có gồm exact schema/auth/deadline/byte lifetime/reconnect, finite resources, failure/stop behavior và môi trường Ubuntu/BBB. Dùng planned cases làm đầu vào test design; không đánh Pass vì tài liệu hoặc PlantUML đã hợp lệ.

## Các gate cũ vẫn hiệu lực

Đọc [ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md): user chọn reuse SocketDesignService; d057cda là historical review, current source checkout là dev@085a152 ở sourceCode/binderSocket. Driver là middleware infrastructure process. IPC-001..006 còn auth/deadline/quota/recovery/deployment/runtime evidence; source đã có nhưng ConfigMgr chưa native include/link integration.

Config CP gates gồm atomic durable config+receipt, whole-owner target/actual/fencing, restart-required không bị HOT patch bỏ qua và actual owner adoption. Desired persisted không là live APPLIED; restart/disconnect phải reconcile current confidence. [Config review](../verification/configuration-manager-review.md) là document evidence.

Lifecycle LP gates giữ supervisor latch/enforcer/manifest/identity/resources; admission<=1s riêng rồi stop5s từ acceptance, không claim5s từ request. Shared [Lifecycle–Power contract](../swe1/lifecycle-power-contract.md) không reset Power parking budgets hoặc active stop deadline. [Power review](../verification/power-manager-review.md) và [Lifecycle review](../verification/lifecycle-manager-review.md) không thay runtime evidence.

Trước diagnostic design/code đọc [diagnostic open points](../proposals/diagnostic/open-points.md), đặc biệt DP-009/013/014; multi-caller/Ethernet DP-015 vẫn defer, không tự bổ sung scope. Chưa có inventory Ubuntu/kernel/SocketCAN/ISO-TP, modem/GNSS/CAN hardware hoặc resource benchmark trên BBB.

## Git

Branch project-setup; master chưa merge. RemoteDiag d8f17b2 đã push và remote đã xác nhận. ADA draft là increment local sau đó, chưa được yêu cầu push. Mỗi đợt publish một commit mới; không rewrite shared history hoặc tạo baseline/tag khi chưa review.
