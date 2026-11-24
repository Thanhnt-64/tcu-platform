# ConfigMgr — Software requirements v0.1

Status: Proposed engineering draft, 2026-11-24; chưa user baseline, chưa implementation hoặc product verification.
Author: Software Architect agent; đầu vào Customer/Developer agents và root moderator qua [trao đổi ba vai](../proposals/configuration/design-discussion.md).
Customer trong mô phỏng đã chọn whole-owner snapshot v1; lựa chọn đó không thay user acceptance đối với toàn bộ profile hoặc từng business owner.

## 1. Mục tiêu, nguồn và ranh giới

ConfigMgr là một business service/process riêng `configuration-service` trên Ubuntu BBB; laptop chạy CLI và simulation fixtures theo setup hiện có.
Giữ application tách khỏi platform; adapter/simulator tách dưới business logic. Không mua hoặc điều khiển phần cứng/nguồn thật.
Nguồn: [SYS.2 §4](../sys2/platform-requirements.md#4-configuration), [system clarification](../sys2/configuration-control-addendum.md), [SYS.3 catalogue](../sys3/service-catalog.md).
Contract normative cho owner nằm trong [CONFIG-OWNER-1](configuration-owner-contract.md); [catalog v1](configuration-reference-catalog.md) chỉ là reference/test fixture.
[Boundary source](diagrams/configuration-boundary.puml) và [update/recovery source](diagrams/configuration-update-recovery.puml) là PlantUML; không suy diagram là evidence thực thi.

ConfigMgr sở hữu deployed schema catalogue, private durable desired store, request receipts và projection của owner reports.
Owner sở hữu runtime configuration, business validation không biểu diễn tĩnh, activation, jobs đang chạy và secret resolution; ConfigMgr không đọc secret plaintext.
ConfigMgr không restart owner/TCU, không resolve route hoặc MQTT nghiệp vụ, không làm transaction apply toàn hệ thống.
Class/thread/database/framework/IPC encoding chưa được chọn; gọi tên transaction/fsync ở đây mô tả guarantee cần chứng minh.

## 2. Quyết định, thuật ngữ và authority

| Nội dung | Authority / giới hạn |
|---|---|
| Một business service/process, application và adapter riêng; Ubuntu BBB+laptop; simulation trước | User constraints hiện có |
| Type/range/owner/sensitivity/apply policy, CAS, persist khác apply, không global restart | SYS-CFG-001..007 draft hiện có; không tự nâng thành user baseline |
| Desired chỉ sau durable commit; whole-owner snapshot; mixed HOT+RESTART_REQUIRED cùng owner chờ restart | Customer agent chọn trong thảo luận v1; cần user review trong package |
| Tất cả numerical limits tại §7 | Engineering proposals mới, chưa user accepted hoặc đo feasibility |
| Owner-specific validation, job pinning, restart safety | Contract cần từng owner adopt; reference fixture không sửa ngầm SRS của app thật |

`candidate` là snapshot được tính từ patch, chưa authoritative. `desired` là snapshot đã durable commit, bằng `persisted`; persistence failure xác định không đổi cả hai.
`store_id` định danh durable configuration lineage; `global_revision` tăng mỗi commit sau bootstrap R0, không quay lùi khi operator rollback.
`owner_target_revision` là global revision cuối làm thay đổi nội dung owner; update owner khác không nâng revision này.
`target_ref = {store_id, owner_target_revision, snapshot_digest}` tham chiếu full owner snapshot; schema/catalog version đi cùng snapshot.
`actual_ref` là owner-report về cấu hình runtime thật, có thể cũ hơn target; event delivery hoặc write-store không phải activation evidence.
`LIVE` là current authenticated session đã reconcile; `HISTORICAL` là report cũ còn giữ; `UNKNOWN` là không xác nhận được actual hiện tại.
`APPLIED` không chứng minh business dependency khỏe, job cũ đã chuyển cấu hình, hay external side effects được rollback.

## 3. Semantic APIs và trạng thái quan sát

| API | Nội dung / điều kiện |
|---|---|
| GetCatalog | Deployed schema/catalog version; key/type/bounds/owner/sensitivity/apply policy/default source; không cần owner online |
| GetConfig | Coherent desired/persisted store revision; owner targets, actual non-sensitive values/reference/confidence/instance, activation/reason và observation age |
| ValidateChange | Candidate và typed static/cross-field errors; không commit, không giữ expectedRevision như reservation |
| ProposeChange | Authenticated immutable envelope; admission/CAS/durable result; có thể trả receipt hoặc OUTCOME_UNKNOWN |
| GetChangeResult | Query cùng operation identity; immutable commit receipt cộng current observations cho pinned target set; không suy absence là no effect |
| ObserveConfigChange | Initial/reconnect full latest snapshot và manager generation; bounded coalesced notifications, không guarantee mọi intermediate event |
| ReportApplied | CONFIG-OWNER-1 actual/attempt report từ owner đã xác thực; không phải quyền sửa desired hoặc schema |

Envelope v1 bind principal, request_id, store_id, expectedRevision, catalog version, canonical patch/content và immutable boot_id/clock_id/not_after.
Canonical content fingerprint bao gồm toàn immutable envelope; cùng ID khác nội dung là REQUEST_CONFLICT, không phải retry hợp lệ.
Lookup retained receipt/in-flight identity sau authentication và store/content check, trước xét admission deadline/CAS mới; retry cùng request không chạy song song.
Nếu unknown operation đủ điều kiện mới, serialize admission và recheck CAS trong write-transaction trước commit; không chấp nhận last-writer-wins.
not_after là admission ceiling trước write-transaction cho unknown operation, không phải lời hứa disk commit kết thúc trước mốc đó.
Admission/commit markers và recovery phải phân biệt queued, admitted/in-flight, durable committed và terminal rejection; exact representation là CP-002/003.
Receipt cùng thay đổi desired phải commit nguyên tử; chỉ sau confirmed durability mới trả COMMITTED/PERSISTED.
Timeout sau admission có thể vẫn commit muộn: trả OUTCOME_UNKNOWN, query cùng identity; không hứa cancellation hoặc tự rollback.
Definitive persistence failure chỉ trả khi xác nhận config+receipt chưa commit; lỗi I/O không xác định outcome phải giữ UNKNOWN và phục hồi trước mutation mới.

| Plane | State / ý nghĩa |
|---|---|
| Request | VALIDATING / VALIDATION_PENDING / QUEUED / IN_FLIGHT / COMMITTED / REJECTED / OUTCOME_UNKNOWN; candidate chưa là desired |
| Owner activation | PENDING_RECONCILE / WAIT_RESTART / APPLYING / APPLIED / APPLY_FAILED, luôn gắn target_ref |
| Current actual knowledge | LIVE hoặc UNKNOWN; last report có thể giữ HISTORICAL và timestamp, không tự giữ APPLIED hiện hành khi mất session |
| Change summary | APPLIED / PARTIAL / UNKNOWN / APPLY_FAILED / SUPERSEDED / PENDING theo pinned affected targets và priority trong owner contract |

## 4. Software requirements

Mỗi ID dưới đây là một requirement definition; system parents mới được giải thích trong system clarification, không thay các SYS-CFG cũ âm thầm.

| ID | Yêu cầu quan sát được | System parent | Verification |
|---|---|---|---|
| SWE-CFG-001 | ConfigMgr phải chạy trong process riêng; không phụ thuộc app/broker/owner READY để phục vụ local catalog/status/error | SYS-CFM-001/008; SYS-CFG-001 | VCFG-01/27 |
| SWE-CFG-002 | Schema phải là trusted versioned catalogue được ship cùng deployment; không chờ runtime owner registration để bootstrap/validate tĩnh | SYS-CFM-001; SYS-CFG-002/006 | VCFG-01/02 |
| SWE-CFG-003 | Mỗi key phải khai báo type/range, owner, sensitivity, default/source và HOT hoặc RESTART_REQUIRED; unknown/type/range/cross-field invalid phải reject toàn change set trước commit | SYS-CFM-001; SYS-CFG-002 | VCFG-02/03 |
| SWE-CFG-004 | ValidateChange phải không mutation; simple static validation có target <=1s tại reference load hiện có, không chuyển thành deadline cho disk/owner apply | SYS-CFM-001/008; SYS-CFG-003 | VCFG-03/30 |
| SWE-CFG-005 | Owner-dependent validation chưa có kết quả phải trả VALIDATION_PENDING hoặc explicit rejection; chỉ persist offline khi deployed rules đủ kiểm tra toàn candidate | SYS-CFM-001/006; SYS-CFG-002/005 | VCFG-04 |
| SWE-CFG-006 | Mutation/query/report phải kiểm tra authenticated principal và quyền riêng; owner report chỉ cho owner được bind, không cấp quyền sửa desired/catalog | SYS-CFM-003/005/007; SYS-CFG-001 | VCFG-05 |
| SWE-CFG-007 | ProposeChange phải bind immutable envelope/fingerprint; cùng request identity khác content/store/context phải reject trước effect | SYS-CFM-003; SYS-CFG-003 | VCFG-06/07 |
| SWE-CFG-008 | expectedRevision phải CAS global revision của current store trong serialized transaction; conflict không đổi desired/receipt thành committed | SYS-CFM-002/003; SYS-CFG-003 | VCFG-08 |
| SWE-CFG-009 | Một valid change set phải atomic durable commit toàn desired delta cùng operation receipt; không durable partial-key/partial-owner persistence | SYS-CFM-002; SYS-CFG-004/005 | VCFG-09/10 |
| SWE-CFG-010 | Desired phải bằng persisted committed snapshot; trước commit chỉ candidate; definitive validation/storage rejection giữ authoritative snapshot cũ | SYS-CFM-002/006; SYS-CFG-004 | VCFG-03/09/11 |
| SWE-CFG-011 | store_id phải ổn định qua manager restart; global revision tăng mỗi commit; owner_target_revision/digest chỉ đổi cho owner có nội dung thay đổi | SYS-CFM-002; SYS-CFG-001/003 | VCFG-12/13 |
| SWE-CFG-012 | Exact retained retry phải trả cùng immutable receipt; retry operation đang in-flight chỉ join/query cùng operation, không admission/write-transaction thứ hai | SYS-CFM-003; SYS-CFG-003 | VCFG-14/15 |
| SWE-CFG-013 | not_after chỉ giới hạn admission mới; operation chưa biết chỉ được xét admission trong current store/clock và trước not_after, request expired hoặc clock sai/chưa xác định không được admit; retained receipt vẫn query được; đã admit thì deadline không tạo automatic rollback/cancel | SYS-CFM-003; SYS-CFG-003/004 | VCFG-16 |
| SWE-CFG-014 | Reply loss, disk uncertainty hoặc caller timeout sau admission phải được biểu diễn OUTCOME_UNKNOWN; recovery/query same identity trước quyết định tiếp, không suy không tìm thấy receipt là chưa commit | SYS-CFM-003/006; SYS-CFG-004 | VCFG-10/14/17 |
| SWE-CFG-015 | History/cache expiry phải explicit; không blind replay expired identity hoặc evict in-flight/unexpired receipt để nhận request mới; một change mới cần reconcile và expectedRevision mới | SYS-CFM-003/008; SYS-CFG-003 | VCFG-17/18 |
| SWE-CFG-016 | Mỗi owner phải nhận full immutable target snapshot; apply policy so toàn target với confirmed current actual, không so chỉ patch hoặc previous desired | SYS-CFM-004; SYS-CFG-002/004/005 | VCFG-19/20 |
| SWE-CFG-017 | HOT chỉ APPLIED sau owner xác nhận actual; có bất kỳ RESTART_REQUIRED difference nào thì toàn owner snapshot WAIT_RESTART tới declared safe activation | SYS-CFM-004; SYS-CFG-004/007 | VCFG-19/20/21 |
| SWE-CFG-018 | ConfigMgr không restart owner/TCU; restart activation phải do owner generation mới hoặc owner-declared restart-equivalent reinitialization đã review, không arbitrary HOT reload | SYS-CFM-004/007; SYS-CFG-007 | VCFG-21/29 |
| SWE-CFG-019 | Fresh authenticated NOT_INITIALIZED owner được cold-initialize full desired rồi report; unknown existing runtime phải reconcile trước chọn HOT hoặc báo actual | SYS-CFM-004/005/006; SYS-CFG-004/006 | VCFG-22 |
| SWE-CFG-020 | Owner phải serialize local activation và kiểm tra current instance/max-seen target fence ngay trước activation; unseen concurrent commit không được mô tả như distributed atomic apply | SYS-CFM-004/005; SYS-CFG-005 | VCFG-23 |
| SWE-CFG-021 | ReportApplied phải bind owner_instance, manager/reconcile session, tăng report sequence, store/catalog version và actual target/digest; stale/forged/lower-sequence report không đổi current knowledge | SYS-CFM-005; SYS-CFG-001/004 | VCFG-24/25 |
| SWE-CFG-022 | Authenticated current-session report actual cũ chỉ được cập nhật runtime fact; không đánh dấu target mới APPLIED/APPLY_FAILED từ outcome của target cũ | SYS-CFM-005; SYS-CFG-004/005 | VCFG-24 |
| SWE-CFG-023 | Manager restart/session disconnect/owner stop phải invalid current LIVE; giữ last report như HISTORICAL, current UNKNOWN tới authenticated reconcile, không mất durable desired/receipt | SYS-CFM-005/006; SYS-CFG-001/004 | VCFG-13/25/26 |
| SWE-CFG-024 | Multi-owner commit phải công bố outcome từng owner và summary PARTIAL khi có subset confirmed applied; không transaction activation/automatic rollback toàn hệ thống | SYS-CFM-004/005; SYS-CFG-005 | VCFG-27 |
| SWE-CFG-025 | Activation failure phải tách failure reason khỏi actual confidence; chỉ nói old actual còn LIVE khi owner xác nhận chưa đổi, partial/unknown effects phải historical+UNKNOWN | SYS-CFM-004/005; SYS-CFG-004 | VCFG-28/29 |
| SWE-CFG-026 | R0 defaults chỉ được bootstrap nguyên tử trong authenticated fresh-install/provisioned context trước normal workload activation, source DEFAULTS/version rõ; không đợi Lifecycle RUNNING để tạo config mà Lifecycle cần đọc, không dùng normal ProposeChange làm bootstrap bypass; missing file một mình không chứng minh fresh install | SYS-CFM-001/006; SYS-CFG-006 | VCFG-31 |
| SWE-CFG-027 | Existing store corrupt/missing hoặc unsupported schema/catalog phải NOT_READY với reason, giữ recovery evidence, không silent defaults/endpoint fallback; bootstrap failure không được báo PERSISTED | SYS-CFM-006; SYS-CFG-006 | VCFG-11/32 |
| SWE-CFG-028 | Secret chỉ lưu/hiển thị reference hoặc redaction; owner tự resolve; missing/denied reference phải báo activation reason, không gửi plaintext qua Config APIs/logs | SYS-CFM-007; SYS-CFG-001/007 | VCFG-05/29 |
| SWE-CFG-029 | Operator rollback phải là change set mới qua validation/CAS/persistence; revision không lùi, không tự undo external side effects hoặc rollback owner khác | SYS-CFM-007; SYS-CFG-003/005 | VCFG-33 |
| SWE-CFG-030 | Jobs/config pins phải do owner spec quyết định; config/restart không reset Power hold/epoch budgets hoặc Lifecycle pinned manifest/deadline/admission latch | SYS-CFM-007; SYS-CFG-005/007 | VCFG-34 |
| SWE-CFG-031 | Sau khi quan sát Lifecycle STOPPING/authority UNKNOWN, new mutation phải bị từ chối; read/validate/query được phép, admitted commit có thể finish/UNKNOWN trong stop budget | SYS-CFM-008; SYS-CFG-004/005 | VCFG-35 |
| SWE-CFG-032 | Queues, payloads, history, storage, observers phải hữu hạn theo reviewed profile; overflow reject trước admission/effect, không unbounded queue hoặc early receipt eviction | SYS-CFM-008; SYS-CFG-003/004 | VCFG-18/36 |
| SWE-CFG-033 | Read/observe phải cung cấp coherent versions, target/actual non-sensitive values, confidence/reason/age, source và partial summary; reconnect resync full current snapshot, không coi event là apply ACK hoặc lấy desired thay actual | SYS-CFM-005/008; SYS-CFG-001 | VCFG-01/25/36 |
| SWE-CFG-034 | Factory reset, store restore và migration ngoài supported deployed v1 phải trả explicit UNSUPPORTED/STORE_NOT_READY, không tạo lineage/R0 ngầm | SYS-CFM-006/008; SYS-CFG-006 | VCFG-32/37 |
| SWE-CFG-035 | Reference catalogue/test-owner names không được mặc định là app adoption; mỗi real owner phải chốt schema, business/cross-field checks, job/restart/effect contract trước affected implementation | SYS-CFM-001/007/008; SYS-CFG-002/005 | VCFG-38 |
| SWE-CFG-036 | Restart/recovery/fault verification phải lưu exact software/catalog/store revisions, environment và observations; spec/static review không được ghi product Pass hoặc BBB feasibility | SYS-CFM-006/008; SYS-CFG-004/006 | VCFG-09/10/13/30 |

## 5. Recovery, initialization và activation

Trusted deployment catalogue có đủ local defaults/type/cross-field rules để ConfigMgr tự init control interface, không cần owner online rồi owner lại đợi ConfigMgr.
Fresh-install authority là provisioning/operator context được xác thực; ownership và durable marker chống mất-store phải chốt tại CP-002 trước code.
V1 chọn explicit pre-start provisioning để tạo R0 trước normal TCU workload activation. Lifecycle có thể đọc committed config để self-init; ordinary ProposeChange vẫn chặn khi gate UNKNOWN/STOPPING. Bootstrap chỉ tạo store mới được cấp quyền với deployed defaults, không phải đường ghi arbitrary patch hoặc reset existing lineage.
File/path trống, rename hoặc config record không đọc được không cho phép suy ra máy mới; previously-initialized lineage mất store phải STORE_NOT_READY.
Bootstrap ghi store_id, schema/catalog/defaults version, source DEFAULTS, R0 và initial owner targets cùng atomic durable state; fail thì NOT_READY.
Normal restart đọc/recover cùng store và receipts trước nhận mutation; không nâng global revision chỉ vì process restart.
Store/canonical-format recovery chưa xác định phải fail closed cho mutation; read/error/query vẫn trả reason, không invent authoritative desired mới.
Đổi catalog không hỗ trợ, restore hoặc reset là unsupported v1; policy cấp store_id mới/migration phải thay đổi được review, không reuse lineage để che regression.

Owner fresh generation phải khai báo NOT_INITIALIZED qua authenticated reconcile; cold initialization full desired là đường hợp lệ cho RESTART_REQUIRED fields.
Owner đang chạy nhưng ConfigMgr mất knowledge phải báo runtime fact, không được tự nhận fresh cold-start để né restart policy.
Nếu current baseline LIVE: full target diff có restart field => WAIT_RESTART cho cả snapshot; chỉ HOT differences mới xét owner HOT policy.
Ví dụ R1 đổi MQTT endpoint, R2 patch publish interval: so R2 với current runtime thấy endpoint vẫn khác, do đó R2 vẫn WAIT_RESTART.
Một owner switch không chứng minh owner khác đã switch; ConfigMgr không giữ global apply lock hoặc rollback owner đã chạy khi owner khác lỗi.
Failure trước activation có thể giữ confirmed old actual; failure giữa partial effects phải UNKNOWN tới owner reconcile, không khẳng định runtime unchanged.
Service readiness/remote endpoint health độc lập với config APPLIED; owner contract phải định nghĩa khi local activation được xác nhận, không hứa remote Internet khỏe.

## 6. Semantic errors

Tên dưới đây mô tả semantic outcome; wire encoding/IDL tại CP-003. Error có request identity nếu hợp lệ, owner/key path an toàn và reason không chứa secret.

| Error / outcome | Ngữ nghĩa và effect |
|---|---|
| INVALID_REQUEST / UNKNOWN_KEY / TYPE_RANGE_ERROR / CROSS_FIELD_ERROR | Reject toàn candidate; không partial persist/apply |
| AUTH_DENIED / OWNER_IDENTITY_MISMATCH | Caller thiếu quyền hoặc owner/session không được bind; không mutation |
| CATALOG_UNSUPPORTED / OWNER_VALIDATION_REQUIRED | Schema không hỗ trợ hoặc cần owner validation; pending phải explicit, chưa là desired |
| CONFIG_CONFLICT / REQUEST_CONFLICT / STORE_MISMATCH | CAS mismatch / cùng ID khác immutable content / sai lineage; không silent overwrite |
| ADMISSION_EXPIRED / CLOCK_DOMAIN_MISMATCH | Unknown operation không được admission mới; retained receipt query không tạo effect |
| CONFIG_BUSY / RESULT_CAPACITY / STORAGE_CAPACITY | Pre-admission resource rejection; không evict in-flight/unexpired operation |
| STORAGE_FAILED / STORE_NOT_READY / OUTCOME_UNKNOWN | Chỉ STORAGE_FAILED khi no-commit đã xác định; uncertainty cần recovery/query, không suy rollback |
| HISTORY_EXPIRED / RESULT_NOT_KNOWN | Không có đủ retained evidence; không chứng minh no commit, không blind retry mutation |
| RECONCILE_REQUIRED / STALE_REPORT / SECRET_REFERENCE_UNAVAILABLE | Knowledge/session hoặc owner activation reason; không sửa desired thành config khác |
| STOPPING / LIFECYCLE_AUTHORITY_UNKNOWN / UNSUPPORTED | New admission bị chặn hoặc reset/restore/migration không hỗ trợ; read/query độc lập |

## 7. Proposed finite learning profile — chưa accepted/chưa đo

Các giới hạn này là proposal để review/fault injection, không phải số đo BBB hoặc user requirement mới. CP-001/004 phải đóng trước affected code.

| Tài nguyên | Engineering proposal và overflow rule |
|---|---|
| Catalogue / change | Tối đa 64 keys, 16 owners; 16 patched keys/request; encoded request và full observed config snapshot mỗi loại <=64KiB, kiểm tra cả byte/key count; accounting gồm desired/actual references và non-sensitive values |
| Mutation work | 16 queued +1 in-flight; queue payload tổng <=1MiB, in-flight payload <=64KiB; queue-full reject trước admission, queued deadline hết thì không admit |
| Durable receipt history | <=256 entries, <=2KiB/entry; giữ tối thiểu 120s theo monotonic trong cùng boot từ terminal commit; persisted history qua manager restart |
| Receipt reservation | Reserve slot/bytes trước admit; in-flight không bị evict/expire, complete receipt giữ đủ retention; cache-full reject new operation, exact retry/query không cần slot mới |
| Private durable store | Tổng budget đề xuất <=1MiB kể cả metadata/snapshot/receipts và transient persistence footprint; backend/compaction feasibility phải chứng minh, không vượt quota ngầm |
| Observers | <=8; mỗi observer một latest-state snapshot <=64KiB + <=2KiB metadata; coalesce hoặc disconnect/resync, không xếp mọi event |
| Time | Simple validation target <=1s tại standard load là draft hiện có; owner offline có thể pending vô thời hạn có status, không hứa bounded end-to-end activation |

Sau boot khác, receipt còn giữ chỉ chứng minh historical outcome; unknown old-clock envelope không được admission. Retention/compaction qua boot cần CP-002 xác nhận, không tự tính age bằng UTC.
History hết hạn không cho phép mutate lại cùng expired identity; operator reconcile desired/actual rồi tạo request mới với current expectedRevision nếu vẫn cần change.
Byte accounting gồm immutable envelope, canonical values/digest và status metadata; limits không chỉ đếm objects. Không chọn thread count hoặc DB để giả chứng minh budget.
Lifecycle stop không đợi owner apply/restart; ConfigMgr dừng admission khi biết STOPPING và báo commit evidence/UNKNOWN đúng, không hứa fsync hoàn tất trong 5s.

## 8. Verification scenarios — procedures only, toàn bộ NOT RUN

| Case | Procedure / expected observations |
|---|---|
| VCFG-01 | Startup thiếu broker/owner; GetCatalog/GetConfig/Observe trả local schema/status/default source và owner UNKNOWN, không startup cycle; khi LIVE hiển thị đúng actual non-sensitive values, không lấy desired thay |
| VCFG-02 | Unknown key, wrong type, bounds, cross-field invalid; reject toàn change, existing target/actual không đổi |
| VCFG-03 | Một patch nhiều fields có một invalid; ValidateChange không reserve/CAS, không partial persist; đo simple-validation target riêng |
| VCFG-04 | Owner offline: static-valid candidate được persist; owner-dependent check thiếu thì VALIDATION_PENDING/reject, không giả validated |
| VCFG-05 | Unauthorized mutation/foreign ReportApplied và secret-pattern scan CLI/log/error; không effect hoặc plaintext |
| VCFG-06 | Retry cùng ID nhưng patch/expectedRevision/not_after/catalog/principal khác; REQUEST_CONFLICT hoặc auth rejection trước effect |
| VCFG-07 | Sai store_id hoặc unknown old boot/clock; reject new admission; retained historical query không mutation |
| VCFG-08 | Hai CLI cùng expectedRevision: đúng một commit, CLI còn lại CONFIG_CONFLICT; không lost update |
| VCFG-09 | Disk full/quota trước và trong commit; chỉ trả no-commit failure sau xác nhận; target+receipt atomic, không ghi partial owner |
| VCFG-10 | Crash tại prepare/write/flush/commit/reply boundaries; recover nguyên snapshot+receipt hoặc old state, uncertain explicit; rename chưa là durability evidence |
| VCFG-11 | Bootstrap persistence failure và normal storage I/O uncertainty; không PERSISTED/default fallback; NOT_READY/recovery rõ |
| VCFG-12 | Chỉ đổi Connectivity; global revision tăng, Telemetry target revision/digest không đổi |
| VCFG-13 | Config restart sau commit; same store/revision/receipt, actual UNKNOWN + historical report tới fresh reconcile |
| VCFG-14 | Drop reply sau durable commit rồi manager restart và exact retry; một receipt/revision, query trả cùng pinned target set |
| VCFG-15 | Retry khi operation còn queued/in-flight; join/query một operation, không parallel admission/second commit |
| VCFG-16 | Queue tới not_after; chưa admit thì expire. Admit trước deadline rồi delay fsync/reply qua deadline: UNKNOWN hoặc eventual receipt, không rollback promise |
| VCFG-17 | Receipt hết retention/không có history và delayed retry; absence không proof no effect; expired identity không tạo revision mới |
| VCFG-18 | Fill queue/receipt capacity, giữ in-flight qua retention; reject new operation, không early eviction, retained retry vẫn query được |
| VCFG-19 | HOT Telemetry period/Connectivity preference; CLI chỉ APPLIED sau confirmed actual và quan sát timer/route fixture thực sự đổi |
| VCFG-20 | R1 endpoint RESTART pending rồi R2 HOT interval cùng owner; full-current-actual diff vẫn WAIT_RESTART, không áp endpoint qua HOT patch |
| VCFG-21 | Mixed HOT+RESTART same owner; cả snapshot chờ explicit safe restart/reinitialize; generation/report đúng mới APPLIED, không TCU restart |
| VCFG-22 | Fresh NOT_INITIALIZED owner cold-init full target; unknown existing runtime phải reconcile, không kẹt cold-start hoặc bypass restart |
| VCFG-23 | Owner thấy R2 trước local activation R1: fence chặn R1. R2 commit chưa tới owner: R1 có thể activate, report actual cũ và desired R2 pending |
| VCFG-24 | Late old-target report với new seq/current session chỉ đổi actual fact; lower seq/old-session drop, không mark target mới APPLIED/APPLY_FAILED |
| VCFG-25 | Disconnect/reconnect/manager-instance replacement/queued old reports; historical giữ nguyên, LIVE chỉ sau authenticated full reconcile |
| VCFG-26 | Owner stop/instance replacement khi target từng APPLIED; current UNKNOWN, old historical không chứng minh current runtime |
| VCFG-27 | Một commit ba owners: một HOT applied, một offline, một WAIT_RESTART; summary PARTIAL theo pinned refs, không automatic rollback |
| VCFG-28 | Prepare failure giữ confirmed old runtime; riêng partial-effect activation failure phải UNKNOWN, không giả atomic external undo |
| VCFG-29 | Missing/denied secret ref: owner reason, no plaintext/no endpoint fallback; old actual chỉ LIVE nếu owner xác nhận, fresh owner NOT_READY |
| VCFG-30 | Standard load trên actual environment: validation/status/byte/RSS/CPU observations; chưa có số đo thì NOT RUN, không claim feasibility |
| VCFG-31 | Authenticated pre-start fresh provisioning bootstrap R0/defaults/source atomically trước Lifecycle RUNNING; Lifecycle đọc được R0 để self-init, ordinary mutation khi gate UNKNOWN vẫn bị chặn; empty path đơn thuần không được bootstrap |
| VCFG-32 | Existing initialized store mất file/corrupt hoặc unsupported catalog; fail closed, không R0/reset/fallback endpoint |
| VCFG-33 | Operator chọn old values làm change mới; new global revision và normal CAS/apply, không undo external side effect/owner khác |
| VCFG-34 | Running job pin, active Power hold/epoch, Lifecycle stop manifest/deadline; config/restart không reset scope/budget/latch |
| VCFG-35 | Observe STOPPING/UNKNOWN rồi new mutation, read/query và admitted slow commit; reject new, không fake 5s fsync hoặc kéo dài stop |
| VCFG-36 | Oversized bytes, slow/full observer, notification gaps; bounded reject/coalesce/disconnect và full resync, không unbounded event queue |
| VCFG-37 | Request factory reset/restore/migration; explicit UNSUPPORTED, same durable lineage không silent R0 |
| VCFG-38 | Inspect every real owner adoption record; fixture không tự chứng minh Telemetry/MQTT/Connectivity app requirements hoặc jobs/restart safety |

## 9. Traceability, gates và review status

SYS-CFM-001..008 allocation nằm trực tiếp trong requirement table; SYS-CFG-001..007 được giữ như parents cụ thể, không bỏ qua hoặc đổi ý nghĩa existing draft.
[Power SWE-PWR-027](power-manager-requirements.md) và [Lifecycle SWE-LCM-029](lifecycle-manager-requirements.md) giữ owner-pinned policy/scope/deadline; CONFIG-OWNER-1 không thay contract stop.

| Gate | Owner / resolution trước affected implementation |
|---|---|
| CP-001 | User + Customer review whole-owner tradeoff, reference catalog và mọi proposed numerical limits; agent agreement không là user acceptance |
| CP-002 | Architect + Developer: atomic durable store/config+receipt, canonical storage/digests, crash recovery, provisioning authority/marker, quota/compaction và history qua boot |
| CP-003 | Architect + Developer: IPC/auth principal/store/content binding, manager/reconcile/owner identities, monotonic sequence, local fencing và admission/commit markers |
| CP-004 | Developer + platform: finite byte budgets, actual Ubuntu/kernel inventory, standard-load validation/status target và measured capacity; không bound owner-offline apply |
| CP-005 | User + Architect: catalog deployment compatibility; restore/reset/migration unsupported v1, cần explicit scoped change trước enable |
| CP-006 | Từng owner + Architect: real-key adoption, job pins, safe cold-start/restart-equivalent path, local config-switch/effect-failure semantics; Power/Lifecycle invariants giữ nguyên |

Peer-agent document review: [review artifact](../verification/configuration-manager-review.md), ghi đúng reviewer/status khi có; author self-check không thay peer review hoặc independent automotive assessment.
Product tests, disk-crash guarantees, runtime fences, BBB performance và hardware behavior: **NOT RUN**. Chưa đủ điều kiện tuyên bố SWE.1 baseline hoặc ready-to-code.
