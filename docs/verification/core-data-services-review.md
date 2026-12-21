# VehicleData / Positioning — AI peer document review

Ngày: 2026-12-05, Asia/Saigon. Reviewer: delegated `core_data_review` AI agent, tách khỏi hai tác giả VehicleData/Positioning trong lượt review này; root điều phối.
Đây là peer review tài liệu giữa các agent, không phải user acceptance, independent automotive/industry assessment, baseline hoặc product verification.

## Scope và disposition ban đầu

Đã đọc toàn bộ tám artifact đã freeze:

- [VehicleData SRS](../swe1/vehicle-data-requirements.md), [signal profile/vectors](../swe1/vehicle-data-signal-profile.md), [flow](../swe1/diagrams/vehicle-data-flow.puml), [resync](../swe1/diagrams/vehicle-data-resync.puml).
- [Positioning SRS](../swe1/positioning-manager-requirements.md), [POS-DATA-1](../swe1/positioning-data-contract.md), [fix](../swe1/diagrams/positioning-fix.puml), [correction](../swe1/diagrams/positioning-correction.puml).

Đối chiếu [toàn bộ Vehicle Data SYS.2](../sys2/vehicle-data.md), SYS-POS-001..010 và reference load trong [application requirements](../sys2/application-requirements.md), [SYS.3](../sys3/system-architecture.md), [service catalog](../sys3/service-catalog.md), [Power SRS](../swe1/power-manager-requirements.md), [LC-POWER-1](../swe1/lifecycle-power-contract.md), [CONFIG-OWNER-1](../swe1/configuration-owner-contract.md) và [ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md).
Không mở rộng scope sang app SRS, diagnostic/UDS hoặc MCU/hardware mới.

**Initial disposition: 2 MAJOR findings OPEN.** Cần sửa semantics/oracle của draft rồi re-review; chưa coi các finding là đã resolved chỉ vì tác giả nhận thông tin.
MAJOR ở đây là khoảng trống contract có thể làm implementation giữ current data sai tuổi hoặc bỏ lỡ current-state transition; không phải kết luận về safety classification.
Các implementation/profile gates được giữ riêng bên dưới; việc còn gate không ngăn việc viết/publish một Proposed SRS sau review phù hợp.
Toàn bộ product/component/integration/BBB verification: **NOT RUN / NOT VERIFIED**.

## Disposition sau actual-source re-review

Reviewer đã đọc lại toàn bộ tám source sau khi tác giả freeze bản sửa. **CDR-001 và CDR-002: CLARIFIED ở mức tài liệu; không còn finding OPEN trong phạm vi review này.**
Không thấy mâu thuẫn mới cần sửa trước bàn giao các artifact dưới dạng **Proposed draft**. Đây không phải user acceptance, baseline, ready-to-code hoặc kết quả runtime Pass.
Finding/evidence/hash ban đầu được giữ nguyên để truy vết; resolution dưới đây căn cứ actual source mới, không chỉ author claim.
VD-DP/POS-DP, IPC/Power/Config/Lifecycle gates bên dưới vẫn mở; mọi runtime scenario vẫn **NOT RUN / NOT VERIFIED**.

## Findings gốc và theo dõi resolution

### CDR-001 — MAJOR — Mốc GNSS reception chưa được fence trước queue/validation

**Initial disposition: OPEN. Current disposition: CLARIFIED — document level**, re-reviewed 2026-12-05, Asia/Saigon.

Evidence tại snapshot review ban đầu:

- [POS-DATA-1 §2](../swe1/positioning-data-contract.md#2-gnss-source-report-và-accepted-fix), dòng 46: owner thêm `original_reception_at` **sau** authentication/session/sequence và payload validation; dòng 49 cho phép giữ encoded report tới 1000 ms.
- [SWE-POS-006/009](../swe1/positioning-manager-requirements.md#4-software-requirements) dùng original reception để tính freshness và yêu cầu accepted equal-value sample mới refresh origin; [fix diagram](../swe1/diagrams/positioning-fix.puml) ghi “Validate; stamp original TCU monotonic reception”.
- Contract chưa nói capture immutable fully-received TCU ingress trước queue/decode/validation rồi chỉ attach mốc đó khi report được accept. Khác với [VehicleData §3](../swe1/vehicle-data-requirements.md#3-mô-hình-dữ-liệu-và-thời-gian), mốc GNSS có thể bị hiểu là thời điểm xử lý xong.

Nếu report đủ bytes tại t=1000, chờ queue rồi accept tại t=1900, cách hiểu hiện tại cho phép gán origin=1900. Read tại t=4000 sẽ báo age=2100/FRESH thay vì age=3000/STALE; queue delay làm trẻ current position/GGA.
Rủi ro này không yêu cầu phát hiện historical replay ở nguồn hoặc đồng bộ clock laptop; chỉ cần giữ đúng local TCU receive-age theo SYS-POS-002/SYS-OPS-004/005.

Requested correction: pin origin tại lần nhận đầy đủ report đầu tiên ở TCU, trước application-controlled queue/validation; validation không được thay origin. Invalid/duplicate/timeout phải không cập nhật last-valid time. Nếu report đã quá freshness boundary khi được xử lý, không được đưa nó thành FRESH.
Thêm delayed-queue oracle với ingress1000/process1900/read4000 => origin1000/age3000/STALE và GGA suppressed; cập nhật SRS/contract/fix diagram nhất quán.

Resolution evidence trong actual source đã đọc lại:

- [SWE-POS-006/009](../swe1/positioning-manager-requirements.md#4-software-requirements) pin immutable complete-report TCU ingress trước queue/auth/validation; accept giữ origin đó. Admission tại/quá ingress+1000ms bị reject, không có accepted-state/time effect.
- [POS-DATA-1 §§1–3](../swe1/positioning-data-contract.md#1-ownership-và-clock-identity) phân biệt `original_reception_at` với diagnostic `accepted_at`, không cho caller/laptop chọn origin và không gia hạn tại dequeue/validation/retry. Bound ingress-to-admission bao gồm cả queue/auth/validation.
- VPOS-28, PF-11/PF-12 ghi đúng oracle ingress1000/process1900/read4000 => age3000/STALE và boundary admission2000 => DEADLINE_EXCEEDED/no effect. [Fix diagram](../swe1/diagrams/positioning-fix.puml) đã giữ cùng prequeue origin/admission semantics.

Các sửa này giải quyết ambiguity của finding ở mức tài liệu. Runtime timestamp capture, admission serialization, queue-delay và GGA suppression tests vẫn **NOT RUN**; POS-DP-002/004/006 chưa đóng.

### CDR-002 — MAJOR — Positioning observation thiếu snapshot-to-successor fence

**Initial disposition: OPEN. Current disposition: CLARIFIED — document level**, re-reviewed 2026-12-05, Asia/Saigon.

Evidence tại snapshot review ban đầu:

- [SWE-POS-011](../swe1/positioning-manager-requirements.md#4-software-requirements) yêu cầu initial/reconnect resync và coalescing, nhưng chưa yêu cầu fence giữa initial snapshot và successor stream.
- [POS-DATA-1 §3](../swe1/positioning-data-contract.md#3-current-historical-và-observation-snapshot), dòng 73–75, nói full atomic snapshot/initial resync và resync sau gap/disconnect; chưa cấm read-then-subscribe hoặc yêu cầu explicit gap/close khi successor continuity không chứng minh.
- VPOS-10/11 và [fix diagram](../swe1/diagrams/positioning-fix.puml) chưa có oracle update tại đúng ranh giới snapshot/subscription. [SYS.3 §3–4](../sys3/system-architecture.md#3-service-contracts-và-interaction-rules) yêu cầu current-state resync/continuity; [VehicleData §4](../swe1/vehicle-data-requirements.md#4-api-lỗi-và-observation-protocol) đã diễn đạt fence tương ứng.

Implementation có thể đọc snapshot R, bỏ lỡ NO_FIX R+1 trước khi subscribe, rồi không nhận event/gap nào nữa. Consumer tiếp tục trình bày position usable cũ hoặc bỏ lỡ sink invalidation dù initial snapshot tự nó coherent. Coalescing không giải quyết khoảng trống trước subscription.

Requested correction: quy định atomic get-and-observe hoặc subscribe trước + snapshot/bounded catch-up có fence tương đương cho **cả ObserveFix và ObserveSinkHealth**. Initial R chỉ được nối với current successor/latest; duplicate/lower/retired events không apply; continuity không chứng minh thì explicit resync-required/gap hoặc observable close.
Thêm oracle NO_FIX và sink-generation invalidation xảy ra giữa snapshot/subscribe ở connect/reconnect; consumer phải nhận latest state hoặc explicit resync path, không giữ snapshot cũ vô hạn.

Resolution evidence trong actual source đã đọc lại:

- [SWE-POS-011 và semantic API table](../swe1/positioning-manager-requirements.md#3-state-model-và-semantic-apis) yêu cầu atomic Get-and-Observe cho **cả ObserveFix và ObserveSinkHealth**, snapshotR/fence tại cùng owner state-order boundary.
- [POS-DATA-1 §3](../swe1/positioning-data-contract.md#3-current-historical-và-observation-snapshot) có observation session/instance, initialR, full successor `base_revision`/`state_revision:W`, bounded coalescing giữ base và duplicate W<=applied revision bị drop. Unproven base/session/generation phải GAP/RESYNC_REQUIRED hoặc observable close; consumer invalidate cache authority và atomic resync.
- Initial response được charge vào finite in-flight slots; successor đến trước initial chỉ được hold trong bounded observer slot, không apply trước fence. Không tạo thêm queue để giải race.
- VPOS-29, PF-13 và PC-11/PC-12 bao phủ NO_FIX/sink invalidation tại boundary, duplicate/coalescing và continuity loss. [Fix](../swe1/diagrams/positioning-fix.puml)/[correction](../swe1/diagrams/positioning-correction.puml) diagrams thể hiện cùng fence/resync behavior.

Các sửa này đóng khoảng trống semantic của finding ở mức tài liệu. Authenticated binding, atomicity/race/coalescing/overflow/slow-consumer tests vẫn **NOT RUN**; POS-DP-002/004/006 chưa đóng.

## Các invariants đã đối chiếu, không phải runtime Pass

- VehicleData dùng hai trục quality, valid zero và invalid-only startup; invalid attributable giữ last-valid value/origin, unknown/unattributable frames không invalidate signal khác. Original CAN LE/BE mapping, sentinel/status/padding và vectors được ghi là proposal, không giả OEM encoding hoặc user acceptance.
- Ignition chỉ là Power projection. Owner fact/as-of giữ lại khi `current=null`; projection confidence/cache ceiling không biến thành canonical STALE. Duplicate/retired contexts không refresh origin, equal-value Power inputs có current-read revalidation; không bắt buộc per-sample event hay freshness owner thứ hai.
- Whole VehicleData snapshot có một observation point/evaluation time, age riêng từng signal; không khẳng định các phép đo vật lý đồng thời. Boot/clock/schema/generation/revision khác nhau được giữ riêng, UTC không là freshness clock.
- Positioning NO_FIX là valid report làm current/GGA unusable ngay, không xóa last-valid history hoặc refresh tuổi. Invalid malformed report không bị đổi thành NO_FIX; UTC quality, source connection, fix label, sink health và caster state độc lập. Typed GGA inputs không bịa RTK hoặc sentence/checksum coverage.
- Correction contract giữ original first-complete ingress, shared boot/clock, sink-issued stream context và sink/profile fences. Quota 32+32 KiB/32+32 slots tính cả application-controlled IPC copies/fragments; sink reserve trước allocate, active partial write không bị evict để nhường quota.
- Expiry được kiểm tra trước/giữa write với final-byte/cancel evidence vẫn là gate. Partial interruption reset receiver/context và drop pending; receiver reconnect chỉ nhận post-handshake ingress. Sender restart không tự làm mất GNSS API; correction không persist hoặc replay offline.
- NTRIP caster/HTTP/auth/GGA cadence/RTCM stream parser và receive-freshness/end-to-end forwarding coverage được ghi PARTIAL/DEFERRED. Sink-delivery freshness không được trình bày như authoritative caster receive freshness hoặc RTCM GNSS observation age.
- Count+byte/time bounds, overflow/drop/coalesce, config actual/desired/restart ownership và stop cleanup được nêu; các khả năng này chưa được đo hoặc thực thi.

## Gates còn mở, tách khỏi fixes của findings

| Gate family | Evidence bắt buộc trước affected code/acceptance; chưa đóng bởi review này |
|---|---|
| VD-DP-001 / POS-DP-001 | User review original fixtures, altitude/field requirements, split quota, timing/default budgets; không suy agent proposal là accepted requirement |
| VD-DP-002/003 / POS-DP-002 / IPC-001..005 | Authenticated roles/principals, schema/clock/sequence encoding, session/instance selection, request deadline mapping, origin/current-read semantics, snapshot/Observe fence và continuity handling |
| POS-DP-003 | Future NTRIP SRS adopt immutable ingress/stream/sink contract; charge mọi sender/parser/Driver/codec copy và fragment đúng bucket, caller-loss invalidation, no ambiguous-frame replay |
| VD-DP-004 / POS-DP-004 / IPC-003/006 | Ubuntu/BBB inventory, effective kernel/Driver buffers/drop accounting, metadata/total RSS/CPU, bounded nonblocking/cancellable receiver và final-byte/incomplete-frame-discard evidence |
| VD-DP-005/006 / POS-DP-005 / CP-006 / LP gates | Real owner schema/full target/actual activation fence, stop participant identity/order, cleanup bounds và supervisor independence; draft không tự tạo Config keys hoặc restart authority |
| POS-DP-006 / all VVD/VPOS cases | Actual component/integration/load/fault evidence với revision/build/profile/environment/expected-actual; NTRIP integration vẫn deferred |

## Evidence đã thực hiện và giới hạn

Đã đọc/cross-check tám source và các parent nêu trên; review bằng logic/oracle và arithmetic, không sửa tám owned files.
Read-only structural count thấy **32 SWE-VD definitions / 26 VVD cases** và **36 SWE-POS definitions / 27 VPOS cases**, mỗi nhóm không trùng ID definition.
Kiểm tra arithmetic sáu CAN vectors max/interior/endian swap cho kết quả speed250/60/286.95 và fuel100/50/348.35 đúng bảng expected; đây không là chạy encoder/decoder.
Không chạy product code, IPC/restart/fault tests, receiver writes, resource benchmarks, BBB/hardware actions hoặc PlantUML engine trong review này.
Không dùng Git/network; product scenarios và golden byte algorithms chưa implement vẫn **NOT RUN**.

SHA-256 của snapshot review ban đầu, để phân biệt evidence gốc với bản sửa re-review (không phải Git baseline):

| Artifact | SHA-256 |
|---|---|
| vehicle-data-requirements.md | `27fe4defbcbea0899314fa07eef7a5955dcd3753978ef1889a0764aac987eb24` |
| vehicle-data-signal-profile.md | `40de6a06c738ce621691d588be48ad86e36f6bcbbffa063e48742f68d6b82525` |
| vehicle-data-flow.puml | `cff944cc54039ebfce1f2f7487100f51c49b9720309e52f33657577ee1aa3f53` |
| vehicle-data-resync.puml | `9ef7b06c0d0df0b4e9a213143a8bb3b753ededd52c780ba7f46b9261f38df1be` |
| positioning-manager-requirements.md | `ea6fbaa3ec8e24446c0353c55f5ee57cb01a09f715829947ec2a4f30761e68f1` |
| positioning-data-contract.md | `4426b679c5e682a2af727e49c54aeaddc129c21163f890df00f74bf8e9714074` |
| positioning-fix.puml | `e891c72f05827249e5c7493db10c9ca53b2c9dc28f36b2b64a8ae77870e17482` |
| positioning-correction.puml | `8aef828d0883c0f204f38b9e54a5a2a9aecdba2b2b6f7bc9db0fc498a43d2e29` |

## Final-source re-review snapshot

Đã đọc lại coherence cả tám source hiện tại, không chỉ các đoạn author sửa. Count read-only sau sửa: **32 SWE-VD / 26 VVD**, **36 SWE-POS / 29 VPOS**, **13 PF + 12 PC = 25 Positioning typed vectors**; không trùng definition ID trong từng nhóm.
Các con số **27 VPOS** và SHA-256 ở mục trước là evidence của snapshot ban đầu, không phải count/hash cuối.
VehicleData vẫn giữ split-quality/origin-preserving Power projection/cache authority và các gate; cập nhật timezone/header review link không đổi các semantics đó. Correction aggregate/copies/original-age/partial-write/generation fences, NTRIP PARTIAL/DEFERRED coverage và các resource/config/stop gates vẫn nhất quán với phạm vi đã review.
Không chạy thêm runtime tests, PlantUML engine, Git hoặc network trong re-review này. Root structural/renderer checks nếu có phải ghi riêng với actual tool evidence.

Sau conclusion, root chỉ cập nhật administrative review-status metadata: header/footer Positioning SRS và header POS-DATA-1 ghi CDR-001/002 CLARIFIED; footer VehicleData SRS ghi scoped peer-agent document review. Reviewer đã đọc lại các đoạn metadata đó và refresh final hashes dưới đây; không mở rộng review scope hoặc rerun semantic/runtime tests. Proposed/chưa user baseline/NOT RUN và các gates giữ nguyên. Initial snapshot hashes phía trên không đổi.

SHA-256 của final-source snapshot sau administrative metadata update đã xác nhận (không phải Git baseline):

| Artifact | SHA-256 |
|---|---|
| vehicle-data-requirements.md | `edce211d01496b31f43905b4570124f37c3d0662b3aef717c535db0a0de28eae` |
| vehicle-data-signal-profile.md | `aadf6110c2e2beb13f63cdad2f8c401d9979dc504449602c3c6f5e652ff98941` |
| vehicle-data-flow.puml | `cff944cc54039ebfce1f2f7487100f51c49b9720309e52f33657577ee1aa3f53` |
| vehicle-data-resync.puml | `9ef7b06c0d0df0b4e9a213143a8bb3b753ededd52c780ba7f46b9261f38df1be` |
| positioning-manager-requirements.md | `ef8e9f6bcd99338f8bc434d3b29943fe3617bca3e5887411ca5a89c312f2d2fc` |
| positioning-data-contract.md | `e844a3e8ad9b70de7480c1ae3e04225520165bb546c8a9399b2551cdc3227c57` |
| positioning-fix.puml | `0775e9f5a959038182d29f94a98f9e7eaf206c6d9072332f0c8abc7f930cd6d6` |
| positioning-correction.puml | `bc5e5c98d0467e39428f6fa42e08a6f7a4744ec585ee8f199e5351bbdb6b8faa` |

Nếu root thay source sau snapshot này, các hash trên chỉ còn chỉ revision đã review; thay đổi semantic mới cần review impact tương ứng. Giữ cả finding gốc và resolution để không xóa lịch sử review.
Review artifact được freeze sau cập nhật administrative snapshot này.
