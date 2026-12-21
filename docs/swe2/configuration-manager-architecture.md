# ConfigMgr — Software architecture working draft

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

**Document:** SAD-CFG-001. **Version:** 0.5 working draft. **Ngày cập nhật:** 2026-12-07, Asia/Saigon.
**Status:** Draft / Q&A in progress; chưa chốt architecture, user baseline hoặc implementation.
**Participants:** user và assistant; chưa có peer review riêng cho SWE.2 này.

## 1. Scope, authority và nguồn

User đã chọn bắt đầu SWE.2 từ ConfigMgr và cùng thảo luận để học business/architecture. Giữ business service/process riêng trên Ubuntu, apps tách trên platform và simulated adapters/fixtures; không đổi phần cứng.

Đầu vào: [36 SWE-CFG requirements](../swe1/configuration-manager-requirements.md), [CONFIG-OWNER-1](../swe1/configuration-owner-contract.md), [CFG-SIM-1](../swe1/configuration-reference-catalog.md), [Config peer review](../verification/configuration-manager-review.md), [SYS.3 catalog](../sys3/service-catalog.md) và [ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md).

SWE.1 profile còn Proposed. Accepted IPC direction là reuse SocketDesignService; exact binding/auth/schema/queues/recovery còn IPC-001..006. Historical review source là d057cda99ac0face8a1079d4ea95a1c60db43b82. Theo user ngày 2026-12-14, actual dependency checkout là dev@085a152 ở sourceCode/binderSocket; [template review](../verification/bindersocket-service-template-review.md) đề xuất adaptation points. ConfigMgr chưa include/link native IPC hoặc chạy integration.

Assistant trước đó đề xuất vertical slice CLI → IPC Driver → ConfigMgr → owner fixture; user đã chọn ConfigMgr làm điểm bắt đầu. Exact fixture key, supported API set, bootstrap/deployment và increment acceptance criteria tiếp tục chốt qua Q&A. Fixture chỉ phục vụ kiểm chứng, không tự thành một business service mới hoặc app implementation.

Một writable key không có nghĩa cắt bỏ các field khác của full owner snapshot. Nếu dùng fixture timer trong catalog hiện có, snapshot vẫn giữ đủ active/parked periods và cross-field validation; việc chọn fixture này hiện là teaching proposal.

## 2. Business basis cần hiểu trước khi phân rã

Theo draft SWE.1: ConfigMgr giữ catalog, durable desired state và operation receipts; owner giữ actual runtime/activation. Persisted config không chứng minh applied config; mất owner session làm actual confidence UNKNOWN và last-known chỉ còn historical.

Configuration cung cấp desired latest state; notification có thể coalesce, reconnect lấy full current state. User đã xác nhận CFG-AQ-001 trong [Q&A record](../proposals/configuration/swe2-discussion.md): owner đăng ký sau local init, nhận cấu hình mới nhất rồi các thay đổi tiếp theo; xử lý event thuộc nghiệp vụ owner. Lịch sử operation không phải owner apply FIFO.

### Luồng đăng ký và cập nhật cấu hình

**Mục đích.** Cho owner nhận cấu hình hiện tại khi khởi động/kết nối lại và tiếp tục nhận thay đổi, đồng thời giữ ConfigMgr độc lập nghiệp vụ của từng owner.

**Hướng đã thống nhất.** Owner khởi tạo phần cục bộ/IPC đủ để đăng ký theo quyền của mình. ConfigMgr cung cấp initial full configuration snapshot trong phạm vi owner được cấp, sau đó thông báo latest updates. Owner tự kiểm tra/áp dụng theo HOT hoặc RESTART_REQUIRED và business riêng. CLI chỉ sửa preference được lưu; Connectivity quyết định network/route thực tế. Theo SWE.1 hiện có, owner report actual/result về ConfigMgr; gửi event hoặc transport ACK chưa là APPLIED.

**Điều kiện thiết kế còn phải hiện thực.** Initial snapshot và việc cài subscription phải có chung ranh giới trạng thái hoặc cơ chế tương đương để không bỏ update ở giữa. Không chứng minh continuity thì phải báo gap/close và resync; không dùng read-rồi-subscribe không có bảo vệ. Reconnect xác thực lại context và nhận latest state, không replay mọi intermediate activation. Exact schema, quyền, byte/time quotas, sequence và Driver recovery vẫn thuộc CP-003/004, IPC-001..005; chưa chọn implementation technique.

**User làm rõ phạm vi confirm.** Notify không tự có success/return. Tùy service/config cần theo dõi áp dụng, owner gọi API/RPC xác nhận riêng; không buộc mọi parameter dùng cùng business confirm. ConfigMgr tiếp tục nhận/lưu/notify bản mới khi chưa có confirm cũ. Owner tự đọc latest config và apply/skip/retry an toàn theo business, kể cả đã áp dụng mà confirm tới chậm. Phần thay đổi semantics/adoption cần rà trên CONFIG-OWNER-1 và các SRS liên quan trước affected code; chưa chọn report-mode/schema. Chưa confirm chỉ là thiếu bằng chứng, không phải bằng chứng chưa apply.

### Atomic storage là yêu cầu đã có, backend tiếp tục thiết kế

CFG-AQ-003 làm rõ transaction cùng chứa desired config, global/owner revision metadata và operation receipt, với CAS ở cùng write boundary. User không coi đây là câu hỏi nghiệp vụ cần quyết định thêm; assistant thiết kế theo existing atomicity/recovery requirements. Agent đề xuất SQLite embedded làm backend cho increment đầu; đây là proposal, chưa user chọn hoặc bổ sung dependency. Journal mode, synchronous/fsync guarantee, fresh provisioning và recovery/compaction vẫn CP-002/004. Không suy một SQLite COMMIT chứng minh mọi filesystem/power-loss failure mode.

## 3. Component và execution direction

Nguồn: CFG-AQ-004/005 trong [Q&A record](../proposals/configuration/swe2-discussion.md). User đề xuất sáu component và xác nhận direction về callback/RPC/executor; tên class cuối cùng, dispatch/locking/budgets và full allocation chưa baseline. Sau yêu cầu hoàn thiện/push spec SWE.3, đã lưu [component source](diagrams/configuration-components.puml), giữ refinement client API/server trusted provider ở C++.

### Trách nhiệm component trong cùng process

| Component | Trách nhiệm và ranh giới |
|---|---|
| ConfigMgr | Root sở hữu các component; cấp implementation API và handler timer/watchdog/internal event, điều phối init/stop; không dồn mọi business vào main handler |
| ConfigInputMgr | Quản lý tiếp nhận callback của external events mà Config đăng ký; không phải RPC entry point cho API của Config |
| ConfigStoreMgr | Điều phối desired config, thứ tự mutation và request results; tách storage execution chặn lâu khỏi xử lý timer/event |
| ConfigValidateMgr | Catalog, owner, type/range/default và quy tắc validation; không thực hiện activation business của owner |
| ConfigSubMgr | Subscription registry, initial/latest snapshot delivery và notifications; không coi notify là owner apply confirmation |
| Apply Status Tracker | Nhận/đối chiếu confirm cho owner/config có yêu cầu; working name ConfigApplyStatusMgr, không tự quyết apply/retry/restart của owner |

IConfigMgr là API contract dùng bởi caller thông qua Proxy; Stub phía Config decode/dispatch và gọi implementation. User xác nhận IConfigListenMgr chứa callback onConfigChanged(...), được implement ở bên nhận cấu hình. Registration/unregistration operations khác callback contract; grouping/schema/transport binding tiếp tục refine. Interfaces/Proxy/Stub thuộc API/IPC boundary, không thêm business service hoặc process.

Refinement SWE.3 ngày 2026-12-07: public IConfigMgr/Proxy không nhận trusted context từ caller; root C++ implement IConfigProvider với cùng 8 operations cộng TrustedCallContext từ verified Stub binding. Logical API responsibility giữ nguyên; không bắt root/client có cùng C++ inheritance khi server cần context khác. Xem [detailed design](../swe3/configuration-manager-detailed-design.md).

### Execution và state ownership

- RPC được xử lý trên Asio service executor của Stub, không bắt buộc qua ConfigInputMgr hoặc MainLooper. Entry API chỉ chuyển công việc sang handler khi cần execution context đó.
- Các handler timer/internal/external event có thể dùng chung MainLooper. Storage worker dùng thư viện Looper với một instance/thread riêng; tên StorageLooper không hàm ý backend/container/process mới. MainLooper không chờ đồng bộ tác vụ storage.
- Catalog có thể bất biến và desired được đọc qua committed snapshot an toàn; việc chọn snapshot publication và lock/critical sections là bước thiết kế tiếp theo. Callback từ handler và API phải cùng tuân theo quy tắc truy cập state.
- Mutation được tuần tự hóa tại storage boundary; kiểm tra revision và commit config/revision/receipt cùng transaction theo SWE.1. Không hứa thứ tự commit bằng thứ tự caller bắt đầu gọi. Notify chỉ theo committed state; đăng ký cùng initial snapshot và successor notifications cần ranh giới thứ tự không hụt update.
- Không giữ state lock khi chờ storage, RPC hoặc gọi callback bên ngoài. Một instance được root tạo và truyền dependency là đủ; chưa chọn Singleton pattern. Singleton không đồng bộ các method.

Các ý về catalog/snapshot/critical sections là engineering proposal để hiện thực direction; không coi exact class layout, storage adapter hoặc mutex type đã được user chọn. Callback lifetime, unsubscribe khi notify đang chạy và shutdown/drain có phương án draft ở §5; làm rõ theo increment trong lúc chuẩn bị và thực hiện implementation, cập nhật spec khi thiết kế thay đổi.

### Dependency: điều chỉnh dispatch của SocketDesignService

User đồng ý cần điều chỉnh chính sách dispatch. Source tham chiếu d057cda dùng một strand cho mỗi Stub và gọi invoke đồng bộ, nên cùng Stub hiện chưa chạy nhiều invocation song song. Asio executor không tự là Looper; strand không bảo vệ state khỏi các executor khác. Hướng thay đổi được ghi cùng [IPC-002/003](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md) và TASK-019; chưa sửa framework hoặc chọn policy mặc định.

Thiết kế framework cần khai báo phạm vi cho phép concurrent invocation, giữ serialized mode khi service cần, và bảo vệ capacity/context/correlation/completion/lifetime. Đây là phương án refine, không chỉ bỏ strand toàn cục. Với API đợi durable storage, cần quy định executor được phép chờ, giới hạn in-flight/budgets và tránh vòng đợi; contract invoke hiện chưa hỗ trợ deferred reply. Thread chờ không được cản I/O/MainLooper/storage progress. Client timeout không chứng minh request chưa có effect.

## 4. Danh sách API dựa trên SWE.1

User giao assistant liệt kê API từ business SWE.1 và cho phép ba nhóm kỹ thuật tiếp tục ở mức draft, refine trong lúc implement; xem CFG-AQ-006 trong [Q&A](../proposals/configuration/swe2-discussion.md). Bảng này là proposal SWE.2 của assistant, chưa là C++ header, wire schema hoặc API đã được user review từng dòng.

### API mà ConfigMgr cung cấp qua IConfigMgr

Caller dùng Proxy; Stub gọi implementation IConfigMgr trên RPC service executor. Component ở cột cuối xử lý nghiệp vụ bên trong ConfigMgr, không mặc định là một endpoint/process riêng. Các input dưới chỉ là dữ liệu nghiệp vụ chính; authenticated principal và caller/session context phải do binding tin cậy cung cấp, không tin identity do payload tự khai.

| API | Người gọi và mục đích | Input chính | Kết quả / thời điểm hoàn tất | Component phụ trách |
|---|---|---|---|---|
| GetCatalog | CLI/owner xem có những parameter nào và quy tắc sử dụng | Phạm vi catalog được phép đọc | Catalog/version, type/range/default/owner/apply policy; không cần owner online | ConfigValidateMgr |
| GetConfig | CLI/owner đọc cấu hình đã lưu và phần actual có thể xác nhận | Phạm vi key/owner được phép đọc | Coherent committed snapshot/revision; target, actual/confidence/reason theo contract hiện có; không trả candidate như desired | ConfigStoreMgr phối hợp Apply Status Tracker |
| ValidateChange | CLI kiểm tra thử trước khi đề nghị lưu | Patch và context phiên bản dùng để kiểm tra | Kết quả validation và lỗi theo field; cần owner check chưa có thì pending/reject rõ ràng; không ghi store hoặc giữ chỗ revision | ConfigValidateMgr phối hợp ConfigStoreMgr để lấy baseline |
| ProposeChange | CLI hoặc caller có quyền đề nghị lưu thay đổi | Immutable request identity/envelope, expectedRevision và patch | Receipt chỉ COMMITTED/PERSISTED sau durable commit; rejection hoặc OUTCOME_UNKNOWN nếu chưa xác định; không đợi owner apply | ConfigStoreMgr điều phối ConfigValidateMgr và storage worker |
| GetChangeResult | Caller tra kết quả của lần thay đổi đã gửi | Operation identity trong quyền truy cập | Immutable commit receipt nếu còn giữ và observations của pinned affected targets; expired/unknown không là bằng chứng chưa commit | ConfigStoreMgr phối hợp Apply Status Tracker |
| ObserveConfigChange | Owner/consumer đăng ký nhận cấu hình | Phạm vi được phép theo dõi, listener binding và context cần thiết | Registration result/subscription token; initial full latest snapshot và các update tiếp theo qua onConfigChanged; không chờ consumer apply | ConfigSubMgr phối hợp ConfigStoreMgr |
| UnobserveConfigChange | Consumer hủy đăng ký nhận cấu hình | Subscription token thuộc caller/session | Kết quả hủy đăng ký; token cùng session không được dùng để hủy listener của caller khác; quy tắc callback đang chạy được refine ở §5 | ConfigSubMgr |
| ReportApplied | Owner có yêu cầu confirm báo actual hoặc kết quả attempt cho một target | Owner/session/sequence, target/actual reference và kết quả theo CONFIG-OWNER-1 | Xác nhận report được nhận hoặc lý do không hợp lệ; không sửa desired, không tự đánh dấu target khác APPLIED | Apply Status Tracker |

Bảy tên API ngoài UnobserveConfigChange đã có trong SWE.1 §3. UnobserveConfigChange là tên thao tác kỹ thuật assistant đề xuất để đóng subscription, không thêm business activation mới. Exact signature, naming convention, status enum, overload và codec được refine ở interface binding/SWE.3.

Observe không phải callback: Observe đăng ký việc nhận thông báo, còn IConfigListenMgr là contract nhận thông báo ở phía consumer. Callback binding không vận chuyển raw C++ pointer giữa hai process; cách ánh xạ listener/token lên IPC event cần thiết kế cùng framework. Initial notification có thể race với RPC registration reply, nên client binding phải cài local event handler trước khi đăng ký và xử lý ordering theo contract sẽ refine, không giả callback chỉ đến sau khi API trả về.

ReportApplied áp dụng theo owner/config có yêu cầu confirm đã được user làm rõ tại CFG-AQ-002. Các câu chữ chung trong SWE.1/CONFIG-OWNER-1 vẫn cần đồng bộ phạm vi này trước affected implementation; bảng API không tự sửa hoặc chấp thuận toàn bộ profile cũ. Với owner không theo dõi confirm, không bịa actual/APPLIED; cách biểu diễn phần không theo dõi là chi tiết schema còn draft, không mặc định nó là owner offline.

### Callback mà consumer cung cấp qua IConfigListenMgr

| Callback | Bên gọi / bên nhận | Dữ liệu và ý nghĩa |
|---|---|---|
| onConfigChanged(notification) | Binding notification của Config gọi listener do consumer implement | Subscription/context, phạm vi và full latest snapshot với store/catalog/target references cần thiết; dùng cho initial delivery và subsequent updates. Không có business success/return xác nhận đã apply; owner cần confirm gọi ReportApplied riêng |

Owner quyết định apply/skip/re-read/retry theo business của mình. Notification phục vụ latest state, có thể coalesce theo supported contract; subscription không phải history queue yêu cầu áp dụng từng bản trung gian.

### Execution sơ bộ và nguồn yêu cầu

| Nhóm API | Execution proposal | Cơ sở SWE.1 |
|---|---|---|
| GetCatalog / ValidateChange | RPC executor đọc catalog bất biến và baseline an toàn; validation có owner dependency không chờ vô hạn | SWE-CFG-002/003/004/005/006 |
| GetConfig | RPC executor đọc committed snapshot và owner facts theo coherent read boundary; không đọc trực tiếp mutable storage connection | SWE-CFG-010/011/016/023/024/033 |
| ProposeChange | RPC executor xử lý đầu vào; storage worker tuần tự hóa durable mutation, CAS và receipt. Exact retry tra/join existing operation trước admission/CAS mới | SWE-CFG-007..015/031/032 |
| GetChangeResult | RPC executor đọc kết quả đang giữ; khi phải đọc lịch sử durable thì gửi storage job. Không tìm thấy receipt chưa đủ kết luận no effect | SWE-CFG-012/014/015/024/033 |
| ObserveConfigChange / UnobserveConfigChange / onConfigChanged | RPC executor tiếp nhận registration; ConfigSubMgr điều phối snapshot/order và phát event qua IPC. Không giữ state lock trong lúc gọi ra ngoài | SWE-CFG-006/016/023/032/033; CFG-AQ-001/004 |
| ReportApplied | RPC executor kiểm tra context rồi cập nhật projection qua cơ chế đồng bộ của tracker | SWE-CFG-006/021/022/023/025/033; CFG-AQ-002 |

Đây là allocation sơ bộ cho API, chưa là complete allocation của 36 SWE requirements. Bảo vệ quyền, quotas và runtime readiness áp dụng theo từng operation; table không có nghĩa mọi request đều được nhận khi service chưa ready. API mutation trong STOPPING bị chặn admission theo SRS, còn read/validation/query vẫn phục vụ trong thời gian service còn có khả năng phục vụ. Report/subscription shutdown handling sẽ refine ở draft §5.

### Những interaction không phải API public mới

- ConfigInputMgr nhận Lifecycle operating-mode/authority events theo binding: root cập nhật admission và điều phối stop. Callback từ IPC framework về session disconnect dùng để xử lý listener cleanup và actual confidence; không gọi nó là một request đọc/sửa cấu hình từ CLI.
- ConfigMgr/root quản lý init, readiness, timer/watchdog, reconnect và stop qua các contract platform cần tích hợp. Tên API Lifecycle/Health và exact event binding không được tự suy từ bảng IConfigMgr này.
- Load/recover store và fresh-install provisioning R0 là startup/deployment operations có authority riêng; không mở một API factory-reset hoặc import tùy ý cho normal caller. Migration/restore/reset unsupported vẫn giữ yêu cầu hiện có.
- Owner thực hiện activation và restart/job business; không thêm ApplyConfig hoặc RestartOwner vào IConfigMgr. Runtime catalog registration không thuộc scope v1.

## 5. Ba nhóm kỹ thuật — phương án draft để triển khai và học

**Status: Draft / chưa product verification.** User đồng ý giữ phương án ban đầu và refine khi va chạm implementation; chưa cần chốt mọi class/mutex/thread detail trước. Khi thay đổi thiết kế, cập nhật lại mục liên quan và ghi evidence; requirement về quyền, durable commit và kết quả chính xác vẫn giữ nguyên.

| Nhóm | Phương án ban đầu do assistant đề xuất | Cần làm rõ/kiểm chứng trong lúc implement |
|---|---|---|
| Concurrency | Cho phép các RPC được review chạy trên service executor; dùng immutable snapshots cho reads, đồng bộ shared manager state, một storage worker cho transaction. MainLooper dành cho handler/event/timer, không là cửa bắt buộc của RPC | Chính sách dispatch thực tế của Stub, phạm vi lock và worker budgets; hai mutation cùng expectedRevision; duplicate operation; read khi write đang chờ storage. Không đổi default framework hoặc bỏ strand toàn cục trước khi có design/test phù hợp |
| Subscription/callback | Registration và committed-state publication có chung ranh giới thứ tự; gửi initial snapshot rồi latest updates, cho phép coalesce/resync. Token gắn caller/session; callback gửi ngoài state lock | Notification tới trước registration reply, commit đúng lúc subscribe, client chậm/disconnect, unsubscribe khi callback đang chạy; lifetime của local listener/handler và drop late events. Không mặc định Unobserve trả về nghĩa mọi callback đã bắt đầu đều bị hủy |
| Timeout/shutdown | Đóng mutation admission khi STOPPING; giữ kết quả committed/unknown đúng thực tế; hoàn tất/drain công việc đã nhận trong budget rồi cleanup. Đợi storage ở execution context không cản I/O/MainLooper/storage progress | Nơi sync invoke chờ, giới hạn in-flight và queue saturation; timeout trước/sau admission/commit; query lại sau mất reply; stop khi storage/callback đang chạy. Không tự rollback operation đã admit chỉ vì RPC timeout hoặc đảm bảo flush vô hạn |

Các tình huống trong bảng là đầu vào test design, chưa procedures đầy đủ hoặc runtime Pass. Callback drain, mutex type, snapshot publication, SQLite settings và numerical budgets tiếp tục draft; khi bắt đầu code, làm rõ phần trực tiếp ảnh hưởng increment trước rồi dùng kết quả chạy thử để refine. Không yêu cầu user tự quyết những chi tiết kỹ thuật này trước khi assistant tiếp tục công việc.

## 6. Phân bổ requirement cho component

**Status: Draft allocation do assistant soạn.** Mỗi SWE-CFG requirement có một allocation chính và bên phối hợp; bảng này giúp kiểm tra việc phân rã không bỏ sót nghiệp vụ. Có dòng thuộc owner/integration/verification ngoài ConfigMgr: không biến owner activation, supervisor restart hoặc evidence thành chức năng của Config.

Ba sequence đăng ký/initial callback, persist/notify và owner confirmation đã được trình bày trên chat; user phản hồi “okee đó, tiếp đi”. Ghi nhận review direction của các luồng này, không suy exact synchronization, storage backend hoặc mọi profile đã baseline. Các PlantUML source của proposal tiếp tục ở chat để review trước khi lưu vào repo.

<details>
<summary>Allocation đủ 36 requirement SWE-CFG: component chính, phối hợp và ranh giới</summary>

| Requirement | Allocation chính | Phối hợp / ranh giới cần giữ |
|---|---|---|
| [SWE-CFG-001](../swe1/configuration-manager-requirements.md#swe-cfg-001) | ConfigMgr/root + deployment | Một Config process; local catalog/control không đợi owner; khả năng truy cập IPC phụ thuộc Driver/binding |
| [SWE-CFG-002](../swe1/configuration-manager-requirements.md#swe-cfg-002) | ConfigValidateMgr | Trusted deployed catalog, không runtime owner-schema registration cycle |
| [SWE-CFG-003](../swe1/configuration-manager-requirements.md#swe-cfg-003) | ConfigValidateMgr | StoreMgr chỉ gửi candidate hợp lệ tới commit; reject toàn changeset khi validation fail |
| [SWE-CFG-004](../swe1/configuration-manager-requirements.md#swe-cfg-004) | ConfigValidateMgr | StoreMgr cấp baseline; ValidateChange không mutate hoặc reserve revision |
| [SWE-CFG-005](../swe1/configuration-manager-requirements.md#swe-cfg-005) | ConfigValidateMgr + owner validation contract | Thiếu mandatory owner business check thì pending/reject; exact owner interface còn draft |
| [SWE-CFG-006](../swe1/configuration-manager-requirements.md#swe-cfg-006) | ConfigMgr/API binding | Các manager kiểm tra quyền theo operation; trusted principal/owner binding thuộc IPC-001/CP-003, không tin payload tự khai |
| [SWE-CFG-007](../swe1/configuration-manager-requirements.md#swe-cfg-007) | ConfigStoreMgr | API binding cấp trusted context; operation identity gắn immutable envelope, khác RPC correlation ID |
| [SWE-CFG-008](../swe1/configuration-manager-requirements.md#swe-cfg-008) | ConfigStoreMgr + storage worker | CAS và write cùng serialized transaction; mutex trên read đơn lẻ không thay guarantee này |
| [SWE-CFG-009](../swe1/configuration-manager-requirements.md#swe-cfg-009) | ConfigStoreMgr + storage worker | Config/revisions/receipt commit nguyên tử; backend và supported durability model còn draft |
| [SWE-CFG-010](../swe1/configuration-manager-requirements.md#swe-cfg-010) | ConfigStoreMgr | Chỉ công bố durable committed state; candidate và uncertain outcome không giả thành desired mới |
| [SWE-CFG-011](../swe1/configuration-manager-requirements.md#swe-cfg-011) | ConfigStoreMgr | Storage giữ lineage/revisions; SubMgr chuyển đúng full-owner target references |
| [SWE-CFG-012](../swe1/configuration-manager-requirements.md#swe-cfg-012) | ConfigStoreMgr | Exact retry query/join cùng operation trước admission/CAS mới; không mở transaction thứ hai |
| [SWE-CFG-013](../swe1/configuration-manager-requirements.md#swe-cfg-013) | ConfigStoreMgr + writer admission | Root/binding cấp clock/deadline context; not_after không là thời hạn disk phải hoàn tất |
| [SWE-CFG-014](../swe1/configuration-manager-requirements.md#swe-cfg-014) | ConfigStoreMgr | RPC/storage failure cung cấp evidence; uncertain result phải query/recover, không suy rollback |
| [SWE-CFG-015](../swe1/configuration-manager-requirements.md#swe-cfg-015) | ConfigStoreMgr | Bounded durable history/retention; expired identity không được blind replay |
| [SWE-CFG-016](../swe1/configuration-manager-requirements.md#swe-cfg-016) | ConfigSubMgr + ConfigStoreMgr | Config cấp full immutable target; owner so target với confirmed actual khi quyết định activation |
| [SWE-CFG-017](../swe1/configuration-manager-requirements.md#swe-cfg-017) | Owner activation contract + Apply Status Tracker | Owner xử lý whole-target HOT/restart, tracker phản ánh kết quả cho owner/config có confirm; không tự apply ở Config |
| [SWE-CFG-018](../swe1/configuration-manager-requirements.md#swe-cfg-018) | ConfigMgr boundary + owner/supervisor | Config không restart owner/TCU; restart-equivalent activation phải do owner khai báo/review |
| [SWE-CFG-019](../swe1/configuration-manager-requirements.md#swe-cfg-019) | Owner reconcile contract + Apply Status Tracker | Phân biệt fresh NOT_INITIALIZED với existing runtime UNKNOWN; cold-init thuộc owner |
| [SWE-CFG-020](../swe1/configuration-manager-requirements.md#swe-cfg-020) | Owner activation authority ngoài Config | SubMgr phân phối target, tracker nhận evidence; local fencing thuộc owner, không có global apply lock |
| [SWE-CFG-021](../swe1/configuration-manager-requirements.md#swe-cfg-021) | Apply Status Tracker | API binding xác thực owner/session; tracker kiểm tra reference và increasing report sequence |
| [SWE-CFG-022](../swe1/configuration-manager-requirements.md#swe-cfg-022) | Apply Status Tracker | Report target cũ không làm target mới APPLIED/APPLY_FAILED; StoreMgr giữ current desired riêng |
| [SWE-CFG-023](../swe1/configuration-manager-requirements.md#swe-cfg-023) | Apply Status Tracker | Root/InputMgr/framework session events invalidate current confidence; SubMgr resync, không xóa desired/receipt |
| [SWE-CFG-024](../swe1/configuration-manager-requirements.md#swe-cfg-024) | Apply Status Tracker + ConfigStoreMgr | Per-owner observations và operation pinned targets; không atomic apply hoặc rollback nhiều owner |
| [SWE-CFG-025](../swe1/configuration-manager-requirements.md#swe-cfg-025) | Apply Status Tracker + owner reports | Owner mô tả failure/effects thực tế; tracker không tự suy actual unchanged |
| [SWE-CFG-026](../swe1/configuration-manager-requirements.md#swe-cfg-026) | ConfigMgr/startup + provisioning authority | ValidateMgr cấp deployed defaults; StoreMgr/worker tạo R0 theo explicit pre-start authority, không đợi Lifecycle RUNNING |
| [SWE-CFG-027](../swe1/configuration-manager-requirements.md#swe-cfg-027) | ConfigStoreMgr + ConfigMgr readiness | Corrupt/missing initialized store hoặc unsupported catalog giữ NOT_READY/reason; không tự fallback R0 |
| [SWE-CFG-028](../swe1/configuration-manager-requirements.md#swe-cfg-028) | ConfigValidateMgr + API/output policy | Store/Sub/Tracker chỉ giữ/trả reference hoặc redaction; owner tự resolve secret và report safe reason |
| [SWE-CFG-029](../swe1/configuration-manager-requirements.md#swe-cfg-029) | ConfigStoreMgr | CLI/operator tạo change mới qua validation/CAS; revision không giảm và không undo owner effects |
| [SWE-CFG-030](../swe1/configuration-manager-requirements.md#swe-cfg-030) | Owner contracts, đặc biệt Power/Lifecycle | Config chỉ lưu/phân phối target; không reset active job pins, hold budgets hoặc stop identity/deadline |
| [SWE-CFG-031](../swe1/configuration-manager-requirements.md#swe-cfg-031) | ConfigMgr admission + ConfigInputMgr | StoreMgr/writer kiểm tra gate trước admission; read/validate/query được phục vụ trong service lifetime |
| [SWE-CFG-032](../swe1/configuration-manager-requirements.md#swe-cfg-032) | ConfigMgr/resource policy + mọi manager | Bounds riêng cho RPC, work queue, bytes, history và observers; proposed numbers chưa được đo/chốt |
| [SWE-CFG-033](../swe1/configuration-manager-requirements.md#swe-cfg-033) | ConfigStoreMgr + Apply Status Tracker | SubMgr cung cấp initial/reconnect latest snapshot; coherent read không được lấy desired làm actual |
| [SWE-CFG-034](../swe1/configuration-manager-requirements.md#swe-cfg-034) | ConfigMgr/API boundary + ConfigStoreMgr | Reset/restore/migration ngoài supported v1 trả explicit unsupported/not-ready; không tạo lineage ngầm |
| [SWE-CFG-035](../swe1/configuration-manager-requirements.md#swe-cfg-035) | Từng real owner + integration | ValidateMgr catalog chỉ là phần Config; fixture không thay schema/job/restart/effect adoption của real owner |
| [SWE-CFG-036](../swe1/configuration-manager-requirements.md#swe-cfg-036) | Verification/integration work | Root/managers cung cấp evidence hooks theo design; document self-review không là runtime Pass hoặc BBB feasibility |

</details>

Allocation đủ ID chưa chứng minh requirement được hiện thực hoặc kiểm chứng. Các dòng activation/report cần giữ phạm vi owner-specific confirm ở CFG-AQ-002; việc reconcile wording SWE.1/CONFIG-OWNER-1 vẫn là design delta trước affected implementation, không âm thầm áp tất cả profile cũ.

## 7. Startup và stop — working draft

Nguồn: SWE-CFG-001/002/013/023/026/027/030/031/032/034; [CONFIG-OWNER-1 §§7–8](../swe1/configuration-owner-contract.md) và [Lifecycle–Power contract](../swe1/lifecycle-power-contract.md). User ngày 2026-12-07 đồng ý giữ startup/stop làm working draft và refine khi implement (CFG-AQ-009), không baseline mọi execution/lifetime detail hoặc coi đã có runtime evidence. PlantUML đã review direction: [startup source](diagrams/configuration-startup.puml), [stop source](diagrams/configuration-stop.puml).

### Startup: tách data readiness khỏi mutation admission

1. Launcher/supervisor khởi động Config process theo deployment. Root tạo managers và các runtime cần thiết: MainLooper, StorageLooper/thread và IPC binding. Mutation admission ban đầu đóng; không suy RUNNING từ việc process đã start.
2. ValidateMgr load/kiểm tra trusted deployed catalog. Root mở local control/error surface và đăng ký read/control API với Driver khi kết nối được. API phụ thuộc store trả NOT_READY trong lúc recovery; catalog/error phục vụ theo capability thực tế, không đợi owners online.
3. StoreMgr gửi load/recover job xuống storage worker. Normal restart phải đọc cùng store lineage, committed config và receipts; chỉ khôi phục snapshot đủ nhất quán và supported version. Store chưa xác định/corrupt/missing sau initialization giữ NOT_READY, không tự tạo defaults.
4. Explicit fresh-install provisioning là nhánh authority riêng, trước normal workload: trusted defaults + authenticated provisioning context + durable fresh marker cho phép atomic R0. Thiếu file không đủ điều kiện. Exact operator/deployment ownership và marker vẫn CP-002; không mở đường bypass qua ProposeChange thường.
5. Khi recovery/provisioning thành công, Root công bố committed snapshot cho read/Observe và đánh dấu data readiness. Tracker có manager instance/session context mới; actual trước restart chỉ historical nếu có evidence giữ lại, current UNKNOWN tới reconcile mới. Restart không tăng revision hoặc tự báo owner APPLIED.
6. InputMgr đăng ký Lifecycle gate và lấy initial/current authority snapshot qua binding có freshness/ordering. Chỉ gate RUNNING hiện hành, store/catalog ready và các admission checks hợp lệ mới cho nhận mutation mới. Lifecycle được đọc committed configuration để self-init trước bước mở mutation; tránh vòng Config đợi Lifecycle trong khi Lifecycle đợi Config.

Nếu Driver/Lifecycle chưa kết nối hoặc context chưa xác thực, mutation giữ đóng; local storage/catalog/error work có thể tiến hành. Không hứa remote API truy cập được khi Driver không hoạt động. Recovery/rebind/resubscribe tiếp tục theo IPC-004/005; exact reconnect timing/budget chưa chọn. Restart giữa một accepted stop phải khôi phục current stop authority, không mở gate từ default cũ.

### Stop: đóng nhận mutation trước, cleanup trong deadline đã có

1. InputMgr nhận STOPPING hoặc authority UNKNOWN; Root cập nhật admission gate qua cùng cơ chế đồng bộ mà writer dùng kiểm tra. UNKNOWN chỉ đóng mutation để chờ resync, không tự tạo một stop intent. Khi có accepted stop, giữ nguyên stop identity/deadline của Lifecycle/supervisor, không bắt đầu budget mới từ lúc Config nhận event.
2. StoreMgr từ chối new mutation admission; request đã tới RPC hoặc nằm queue chưa đồng nghĩa đã admitted. Exact retry/query của operation cũ không được biến thành một mutation mới. Read/validate/query vẫn phục vụ trong thời gian còn executor/capability, trả reason rõ nếu dữ liệu chưa sẵn sàng.
3. Với accepted stop, Root yêu cầu storage worker hoàn tất/reconcile công việc đã admitted trong remaining budget; MainLooper tiếp tục timer/events, không block để đợi storage. Chỉ kết quả durable-confirmed mới PERSISTED; uncertainty giữ OUTCOME_UNKNOWN. Không tự cancel/rollback operation đã admitted hoặc chờ owner apply/restart.
4. Final teardown đóng registration/work mới tương ứng, drain notification/callback và external subscriptions theo lifetime policy. Chỉ dọn queued work xác nhận chưa admission/effect; không giả mọi callback đã bắt đầu đều bị hủy hoặc mọi consumer đã nhận final event.
5. Giữ object/executors sống tới khi in-flight invocations và storage/callback completions được xử lý hoặc kết thúc theo supported shutdown model; đóng/unbind IPC theo thứ tự không gây vòng đợi, đóng storage connection trên worker của nó, dừng/join các thread từ context phù hợp. Exact drain/join ordering và deadline escalation còn draft, phải refine khi tích hợp dispatch.
6. Nếu cleanup không xong trong deadline, outside supervisor/enforcer xử lý theo Lifecycle contract. Config không tự coi cleanup ACK là confirmed process exit hoặc bảo đảm disk flush. Abrupt power loss/process kill đi theo crash-recovery model, không bắt buộc chạy graceful sequence này.

Không thêm enum lifecycle public, stop duration hoặc timeout mới trong draft này. Dùng deadline/context đã cấp; Config activation/config changes không reset active Power/Lifecycle budgets. Proposed numerical resources vẫn giữ trạng thái ở SWE.1; allocation/startup-stop không tự chốt các con số ấy.

## 8. Deployment và increment ConfigMgr đầu tiên

**Increment ID: CFG-I1. Status: Assistant proposal, 2026-12-07; chưa user chốt riêng scope/acceptance.** Mục tiêu là chạy một luồng thật qua IPC: đọc catalog/config, validate và lưu thay đổi, notify owner fixture, quan sát timer thay đổi và tra kết quả sau reconnect/restart. Giữ mọi external data/hardware giả lập; không triển khai ứng dụng Telemetry/Connectivity/MQTT thật trong increment này.

Deployment view: [PlantUML source](diagrams/configuration-deployment.puml), lưu theo yêu cầu user publish spec package. Source mô tả planned topology, không là runtime manifest đã chạy.

### Deployment tối thiểu

Working proposal: triển khai/test trên một máy Ubuntu trước để kiểm soát process/IPC/storage faults, sau đó port/build/run trên BBB. Chưa chọn Ubuntu version/compiler/architecture hoặc tuyên bố BBB feasible. Tất cả business interaction đi qua SocketDesignService; TCP loopback là deployment proposal cho một host, không tự là authentication guarantee.

| Executable / runtime | Vai trò trong CFG-I1 | Lifetime và dữ liệu |
|---|---|---|
| IPC Driver | Router/registry/session của SocketDesignService thật, pin revision đã tích hợp | Process nền riêng; source checkout dev@085a152 trong sourceCode/binderSocket, d057cda là historical review reference. Native service integration/template và runtime evidence làm theo increment |
| Config-service | Root + sáu component, API/Stub, MainLooper, StorageLooper và RPC executor | Process nền riêng; private durable store trong thư mục test riêng, catalog triển khai read-only; state không chia sẻ bằng truy cập DB từ consumer |
| Owner fixture | Consumer test cho owner fixture.telemetry, implement listener và timer effect; tham gia confirm để kiểm chứng tracker | Process nền riêng; actual runtime trong fixture, current owner/session generation đổi theo restart/reconcile |
| Lifecycle fixture | Phát current gate và STOPPING/context/deadline cho test; hỗ trợ mô phỏng UNKNOWN/disconnect | Process test riêng, chưa là LifecycleMgr thật hoặc outside enforcer đã verified |
| CLI test tool | Gọi các API catalog/read/validate/change/query/observe phục vụ học và kiểm chứng | Process theo từng lần chạy; là test client, không mở thêm app business scope |
| Test runner / launcher | Tạo workspace test/provisioning context, khởi động process, fault injection, quan sát process exit và thu evidence | Test tool chạy khi thực hiện scenario, ngoài stop scope của process đang bị thử; không phải business service mới |

Có bốn process nền trong topology này; CLI và runner chạy theo scenario. Đây không là tổng process count của platform TCU. Libraries/handlers/SQLite nếu chọn không thêm process. Runner có thể gửi kill để thử recovery nhưng không chứng minh Lifecycle supervisor/stop-latch product contract đã implement.

Driver là dependency giao tiếp: Config có thể load catalog/recover store khi Driver chưa sẵn sàng, nhưng remote API chỉ truy cập được sau registration/discovery hợp lệ. Config phục vụ committed reads khi data ready; Lifecycle fixture sau đó cấp current gate theo test. Driver/session failure phải re-resolve/re-register/re-subscribe theo generation, không reuse context cũ như current authority.

### Bộ dữ liệu và API trong increment

- Dùng trusted [CFG-SIM-1 catalog v1](../swe1/configuration-reference-catalog.md), giữ đủ sáu keys/ba owner definitions để GetCatalog/R0 nhất quán. Runtime owner fixture triển khai fixture.telemetry với full snapshot gồm active_period_ms và parked_period_ms; các owner không triển khai không được giả actual/APPLIED.
- CLI test mutation scope tập trung hai telemetry keys. Defaults active=1000 ms, parked=10000 ms; một change hợp lệ active=2000 ms vẫn phải gửi full owner snapshot chứa parked=10000 ms. Cross-field active<=parked vẫn được kiểm tra. Đây là fixture profile có sẵn, chưa là sampling requirement của app thật.
- Các API §4 đều có binding trong target CFG-I1; ReportApplied chỉ dùng với participating owner fixture. Chưa triển khai actual activation cho connectivity/mqtt, whole-owner restart workflow hoặc multi-owner summary đầy đủ trong CFG-I1. Validation/catalog vẫn giữ quy tắc của deployed catalog; phạm vi quyền của CLI fixture không đồng nghĩa API production chỉ cho telemetry.
- Lifecycle fixture có thể đọc Config trước RUNNING để thử không có startup cycle; catalog hiện chưa có real Lifecycle keys, nên case đó không là evidence Lifecycle product đã self-init theo configuration của nó.
- Dùng SQLite embedded làm working backend proposal cho increment, không thêm DB server. Transaction/config+receipt, durability settings, disk/quota model và supported crash boundaries được làm rõ ở SWE.3/implementation; user chưa chọn riêng SQLite và chưa có benchmark/durability evidence. Nếu đổi backend, cập nhật design/evidence thay vì đổi guarantee atomicity.
- Authenticated principal/session và report identity phải được binding cung cấp theo IPC-001/CP-003. Nếu giai đoạn fixture dùng injected trusted test identities, kết quả chỉ có giá trị trong test model và phải ghi rõ; không coi caller tự khai owner_id hoặc loopback là production authentication.

### Thứ tự thực hiện trong một increment

| Work package | Kết quả cần tạo | Dependency / điểm review |
|---|---|---|
| CFG-I1-A — IPC và contracts | Pin source thực tế, thiết kế/sửa Stub dispatch phù hợp, typed Config APIs + listener binding và service registration | TASK-019, IPC-001..004; giữ serial mode khi cần, kiểm tra concurrent-read/serialized-write behavior và bounded completion/lifetime; chưa code trong task tài liệu này |
| CFG-I1-B — Config core/store | Catalog/validator, snapshots, mutation/CAS, atomic config+receipt, read/query và startup provisioning/recovery | SWE.3 units/ownership và working storage backend; local component checks có thể làm độc lập phần IPC chưa hoàn tất |
| CFG-I1-C — Subscription/owner fixture | Initial/latest notifications, unregister/reconnect, timer effect và optional confirmation theo participating owner | Callback/state ordering draft, owner current session và full telemetry snapshot; không chỉ echo desired rồi tự coi APPLIED |
| CFG-I1-D — Lifecycle/fault integration | Gate fixture, graceful-stop/crash scenarios, duplicate/concurrent requests và evidence | Giữ deadline/context đã cấp, runner ngoài target stop scope; đánh giá supported model, không mở thêm scope real hardware/app |

Đây là thứ tự package trong CFG-I1, không thêm phase ASPICE mới hoặc yêu cầu hoàn tất toàn platform trước khi thử một package. Sau review scope, bước làm tiếp là SWE.3 cho package đầu và triển khai theo increment; các phần kỹ thuật còn draft được làm rõ theo phần code sắp viết, không mở lại hàng loạt câu hỏi mutex/thread cho user.

### Tiêu chí hoàn thành CFG-I1 — planned, NOT RUN

| ID | Hành vi cần chứng minh | Nguồn / evidence dự kiến |
|---|---|---|
| CFG-I1-AC01 | Bốn process nền chạy riêng; catalog/read hoạt động sau data readiness khi gate còn UNKNOWN, mutation bị chặn; explicit fresh provisioning tạo R0, missing initialized store không tự tạo lại | VCFG-01/31/32; process manifest, startup API outputs và store/context metadata |
| CFG-I1-AC02 | Unknown key/type/range/cross-field invalid bị reject toàn change; ValidateChange không thay revision/config | VCFG-02/03; before/after snapshots và typed errors |
| CFG-I1-AC03 | Change telemetry hợp lệ cho durable receipt/revision đúng; consumer nhận initial/latest full snapshot, kể cả reconnect qua nhiều changes | VCFG-09/19/25/36; committed receipt, full owner snapshots và notification trace |
| CFG-I1-AC04 | Timer fixture thực sự chạy theo configuration đã activate; trước valid confirm không tự APPLIED; current-session late old-target report không mark target mới, stale-session/sequence không ghi đè facts | VCFG-19/23/24/25; timer effect/timestamps và actual/target reports; exact measurement tolerance được đặt khi thiết kế test |
| CFG-I1-AC05 | Hai caller cùng expectedRevision chỉ có một commit; exact retry/join không tạo commit thứ hai; cùng identity khác immutable content bị reject | VCFG-06/08/14/15; concurrent calls, receipts và revision history |
| CFG-I1-AC06 | Restart Config sau confirmed commit giữ store/revisions/receipt; mất reply rồi query không làm write lại; actual không thành LIVE trước fresh reconcile | VCFG-10/13/14; process-kill/restart evidence tại các boundary được hỗ trợ. Không suy process-kill test chứng minh mọi power-loss/filesystem model |
| CFG-I1-AC07 | New mutation bị chặn khi UNKNOWN/STOPPING; read/query còn phục vụ trong service lifetime; admitted work cho committed/unknown outcome đúng, không reset stop deadline hoặc chờ owner apply | VCFG-16/35; gate/stop context, request outcomes và runner timestamps/exit observations |
| CFG-I1-AC08 | Unobserve, disconnect và Driver/provider reconnect không gọi local object đã hủy hoặc áp old-generation event; observer chậm/queue đầy có finite bounds và resync/rejection theo supported policy | VCFG-18/25/36; framework/service integration tests và queue/payload observations |
| CFG-I1-AC09 | Corrupt/missing store hoặc injected storage failure không fake PERSISTED/default fallback; chỉ xác nhận no-commit khi có evidence; uncertainty chặn mutation tới recovery | VCFG-09/10/11/32; fault location, before/after store state và explicit outcome |
| CFG-I1-AC10 | Role/scope/report checks theo identity model đã khai báo; log/error không chứa secret plaintext; build/run/evidence tái lập được với revisions, environment và fixture parameters | VCFG-05/30/38, SWE-CFG-006/028/036; ghi riêng injected-identity limitations và resource measurements chưa có |

Các tiêu chí là proposal cho một subset tích hợp, không thay 38 VCFG cases hoặc chứng minh cả 36 SWE-CFG requirements đã hoàn thành. Work chưa triển khai giữ NOT RUN. Exact numerical queues/retention/capacity/timing vẫn theo profile Proposed, chọn/đo theo increment và ghi versioned settings. Chưa có target latency/BBB capacity evidence để tự đánh Pass.

### Ngoài scope CFG-I1 và cách xử lý lỗi khi học

Actual apps, real owner schema adoption, MCU/CAN, Linux route switching, MQTT/NTRIP/SOME-IP runtime, multi-owner restart-required activation/summary và toàn bộ platform deployment được làm ở increment/service sau. Không loại chúng khỏi requirements toàn dự án; CFG-I1 chỉ cung cấp nền Config/IPC và evidence theo phạm vi.

Khi kết quả không đúng behavior đã thống nhất, ghi bug rồi sửa implementation; khi đổi phương án thiết kế, cập nhật SWE.2/SWE.3 và affected tests. Nếu cần đổi observable business behavior thì đối chiếu/cập nhật SWE.1 cùng rationale, không sửa expected result chỉ để hợp thức hóa bug. Không thêm một approval flow mới cho các fix kỹ thuật thông thường.

## 9. Architectural work agenda

Các nhóm dưới là công việc SWE.2 còn cần hoàn thiện sau direction component/execution, API, allocation, startup/stop và CFG-I1 proposal ở §§3–8; chưa là kết luận implementation hoặc evidence đã có.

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

## 10. Requirement/decision links

| Discussion topic | Existing SWE.1 basis | Open design decisions / gates |
|---|---|---|
| CFG-AQ-001: owner offline qua nhiều changes | SWE-CFG-009/010/011/016/022/023/033; CONFIG-OWNER-1 §§2–3/9 | CP-001/003/006: user understanding/profile review và exact reconcile/Observe protocol |
| Whole-owner activation/restart tradeoff | SWE-CFG-016..025/030; VCFG-19..29/34 | CP-001/006: review full-snapshot consequences, actual owner adoption |
| Mutation/retry/storage/bootstrap | SWE-CFG-007..015/026/027/029/034 | CP-002/003/005: durable format/recovery, authenticated provisioning, identity và unsupported operations |
| Runtime/deployment/evidence | SWE-CFG-001..006/028/031/032/035/036 | CP-003/004/006 và IPC-001..006: auth, lifecycle fixture, queue budget, dependency/build/runtime evidence |
| CFG-AQ-004/005: component, callback/RPC và execution | SWE-CFG-002/003/006/008/009/011/017/031/032/035/036; ADR-002 | TASK-019/025: typed interfaces, thread safety, Stub dispatch, storage serialization, callback/drain và concurrency criteria |
| CFG-AQ-006: API inventory và ba technical drafts | SWE.1 §3, SWE-CFG-002..016/021..027/031..036 và CFG-AQ-001/002/004/005 | §4 có 7 semantic APIs + Unobserve refinement và consumer callback; §5 có concurrency/subscription/timeout-stop drafts, chưa user review từng API hoặc runtime evidence |
| CFG-AQ-007/008: main sequence review, allocation và startup/stop draft | Đủ 36 SWE-CFG ở §6; startup/stop liên quan SWE-CFG-001/002/013/023/026/027/030/031/032/034 | Owner responsibilities vẫn ngoài Config; mutation gate khác data readiness; giữ existing stop authority/deadline, lifetime/binding details tiếp tục draft |
| CFG-AQ-009/010: working-draft acceptance và CFG-I1 proposal | §8 map AC01..10 tới VCFG/SWE-CFG; full project scope vẫn theo SWE.1/SYS.2 | User đồng ý refine startup/stop khi implement; single-host deployment/fixtures/backend/increment AC do assistant đề xuất, chưa user review hoặc runtime evidence |

Đây là links từ câu hỏi thiết kế về requirements; §6 đã phân bổ sơ bộ đủ 36 SWE-CFG IDs và ghi các trách nhiệm nằm ngoài Config. Chưa chứng minh allocation đầy đủ về semantics hoặc verification coverage. Relevant gates được giải quyết theo affected slice; prototype evidence có thể là đầu vào cho design/feasibility decision, chưa là product acceptance.

## 11. Working status và bước tiếp theo

CFG-AQ-001 đã có agreement về initial/latest notifications. CFG-AQ-002 làm rõ notify một chiều và owner-specific apply/confirm qua RPC riêng khi cần; ConfigMgr không chờ confirm để nhận bản mới. CFG-AQ-003 chuyển thành engineering work theo existing atomicity/recovery requirements, SQLite mới là proposal. CFG-AQ-004/005 có direction cho sáu component, callback interface, RPC trực tiếp trên executor và hai Looper; user đồng ý dependency điều chỉnh dispatch của SocketDesignService. Fixture, numerical limits, storage/IDL và exact dispatch/synchronization chưa chốt. Nếu thay đổi business requirement, cập nhật artifact gốc trước khi claim design conformant.

CFG-AQ-006: user giao assistant liệt kê API theo SWE.1 và giữ ba nhóm kỹ thuật ở mức draft để refine khi implement. §4 có API/component allocation sơ bộ và §5 có phương án concurrency/subscription/timeout-stop. User đã phản hồi đồng ý hướng API/component và ba main sequences trên chat; ghi phạm vi ở CFG-AQ-007, không suy exact signatures hoặc execution policies đã baseline.

CFG-AQ-009: user ngày 2026-12-07 chọn giữ startup/stop làm working draft, refine khi implement. §6 đã có allocation36IDs. CFG-AQ-010: assistant đề xuất deployment một Ubuntu host, CFG-I1/owner timer fixture, các work packages và 10 acceptance criteria ở §8; scope/backend/details này chưa được user review riêng. SWE.2 vẫn In progress, chưa code/runtime tests hoặc formal baseline.

CFG-AQ-011/012: user yêu cầu define toàn bộ ConfigMgr trước, code chỉ declaration skeleton, business function làm sau; sau đó yêu cầu bổ sung đầy đủ spec SWE.3 và push. Đã có [SWE.3 units/ownership/flows](../swe3/configuration-manager-detailed-design.md), function contracts và public/internal C++17 headers; chưa implementation hoặc executable service. Diagram sources cần cho bộ bàn giao đã được lưu cùng spec theo authorization mới. Bước tiếp theo là review khung/signatures rồi chọn function để triển khai theo increment; CP/IPC decisions không tự đóng từ việc publish declarations.
