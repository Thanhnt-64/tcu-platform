# CONFIG-OWNER-1 — Configuration / owner contract v1

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

## Vai trò của tài liệu

Đây là quy ước phối hợp chung giữa ConfigMgr và owner. Nó xác định bản cấu hình nào cần áp dụng, owner phải xác nhận gì và hai bên xử lý mất kết nối/restart ra sao.

ConfigMgr giữ desired đã lưu và kết quả request. Owner giữ sự thật về actual runtime, kiểm tra nghiệp vụ, activation và cách dùng cấu hình cho job đang chạy.

**Thuật ngữ cần biết.**

- **Target/actual:** bản cấu hình owner cần dùng / bản runtime được owner xác nhận.
- **Full owner snapshot:** toàn bộ field cấu hình của một owner; patch chỉ là dữ liệu nhập để tạo bản đầy đủ.
- **Instance/session/sequence:** lần chạy process / phiên đã xác thực / số thứ tự report trong phiên.
- **LIVE/HISTORICAL/UNKNOWN:** hiện được phiên có thẩm quyền xác nhận / báo cáo đã cũ / chưa xác nhận được runtime hiện tại.

*Biên tập cách trình bày ngày 2026-12-06. Đọc [quy ước trình bày spec](reading-guide.md); các ID, giới hạn và trạng thái Proposed/deferred vẫn giữ phạm vi đã ghi.*

Status: Proposed semantic contract, 2026-11-24; chưa user baseline, chưa IPC binding hoặc runtime verification.
Author: Software Architect agent; nguồn [ba vai](../proposals/configuration/design-discussion.md), [ConfigMgr SRS](configuration-manager-requirements.md), [system addendum](../sys2/configuration-control-addendum.md).
Reference/test keys ở [catalog v1](configuration-reference-catalog.md); real owners phải adopt riêng tại CP-006, không nhận requirement ngầm vì trùng tên.
Wire encoding, classes, threads, database và transport không thuộc contract này.

## 1. Authority và ownership

ConfigMgr giữ trusted deployment catalogue, atomic durable desired/config receipts và projection của owner facts.
Owner giữ runtime truth, dynamic business validation, activation/jobs, secret resolution và readiness; OS/supervisor/operator thực hiện restart theo contract riêng.
Không runtime schema registration cycle: catalogue/defaults được ship trước, ConfigMgr local control không đợi owner online.
Authenticated config read/mutation permissions và authenticated owner report permission là các quyền độc lập; report không sửa desired/catalog.
ConfigMgr không đọc plaintext secret, không restart owner/TCU, không cấp quyền bỏ Lifecycle STOPPING, không hứa transaction activation xuyên process.

## 2. Identities và full snapshots

Field names là semantic; CP-002/003 chốt canonical serialization, digest algorithm, integer ranges và authenticated transport trước code.

| Field | Ý nghĩa / validation |
|---|---|
| contract_version / schema_version | CONFIG-OWNER-1 major và supported data schema; reject version không hỗ trợ trước dùng payload |
| catalog_version | Trusted deployed schema/defaults/apply rules; owner phải hỗ trợ version đã bind, không suy từ key name |
| store_id | Durable lineage; ổn định qua ConfigMgr restart; unknown/different store phải reconcile, không so số revision xuyên lineage |
| global_revision | Revision của full committed desired snapshot; tăng theo commit, bootstrap là R0 |
| owner_id | Stable owner capability trong catalogue; authenticated endpoint/principal phải được phép đại diện owner này |
| target_ref | store_id + owner_target_revision + snapshot_digest; revision là lần cuối nội dung owner đổi, không tăng vì owner khác đổi |
| owner_snapshot | Full immutable typed values của owner, source/default metadata và catalog/schema version; patch không phải activation unit |
| manager_instance | Identity của current ConfigMgr process/control session; restart đổi identity, không thay durable lineage |
| owner_instance | Identity generation runtime owner hiện tại; restart đổi, PID đơn lẻ không đủ; generation IDs không có thứ tự số/từ điển |
| reconcile_epoch | Session identity do authenticated handshake giữa current manager/owner bind; reconnect/instance change phải cấp session mới |
| report_seq | Tăng nghiêm ngặt trong session đã bind owner_instance; duplicate/lùi và retired session bị drop, không refresh confidence |
| actual_ref | store/revision/digest runtime owner xác nhận đang dùng; có thể là target cũ; kèm schema/catalog tương ứng |
| actual_snapshot | Full typed actual values hoặc authenticated resolvable snapshot; chỉ secret references/redaction, đủ trả non-sensitive applied values dù desired đã đổi |
| runtime_phase | NOT_INITIALIZED hoặc RUNNING/STOPPING/STOPPED theo owner facts; NOT_INITIALIZED phải là chưa có active configuration |
| activation_target / state / reason | Attempt outcome cho target cụ thể; không dùng failure của target cũ để kết luận current target thất bại |
| evaluated_at / observed_at | Owner evaluation và manager receive context/clock domain; timestamp không biến report lịch sử thành live truth |
| confidence / historical_report | Current LIVE/UNKNOWN; last confirmed fact có thể giữ HISTORICAL, instance/time/reason đầy đủ |

Full owner snapshot là normative unit dù wire binding tương lai dùng chunk/reference; receiver phải xác nhận đủ content và digest trước dùng.
Default source metadata không thay expectedRevision/CAS; owner actual không được tự gắn target_ref mới nếu values/digest chưa thật sự active.
No-op candidate không đổi semantic owner snapshot phải không nâng owner_target_revision; immutable request outcome vẫn cần explicit representation tại CP-002.

## 3. Reconcile và observation protocol

1. Xác thực principal/owner scope, contract/catalog/store, current manager_instance và owner_instance trước tạo reconcile_epoch.
2. ConfigMgr gửi current full target; owner gửi runtime phase, actual fact nếu có và session-bound increasing report_seq.
3. Chỉ current authenticated reconcile/report xác nhận runtime mới được LIVE; receipt hoặc event-send thành công không thay owner evidence.
4. ConfigMgr restart giữ desired/store/history, invalidate all old sessions; old report là HISTORICAL, current UNKNOWN tới handshake mới.
5. Disconnect, stopped owner hoặc owner generation replacement làm current UNKNOWN; không xóa durable desired hoặc giả owner còn APPLIED.
6. Reconnect/Observe phải lấy coherent full latest state+manager generation; coalesced gaps được phép, không replay old-generation event để mở session.

LIVE diễn tả current connected/reconciled knowledge theo supported binding, không guarantee tức thời phát hiện crash; detection/age budget phải chốt CP-003/004.
Owner runtime report là business evidence tại instance/time, không tự chứng minh ConfigMgr disk durability hoặc remote dependency khỏe.
Không reconstruct actual values từ current desired; snapshot actual chưa resolve được phải báo unavailable/UNKNOWN thay vì echo target mới như đã chạy.
Owner/ConfigMgr history có thể lưu fact cho debug; không phục hồi historical actual thành current LIVE chỉ vì process vừa restart.

## 4. Chọn HOT / restart / cold initialization

Owner đánh giá **full desired target so với confirmed current runtime**, gồm mọi inherited desired values; không chỉ patch hoặc previous desired.
Nếu baseline LIVE và chỉ HOT differences: owner xét declared business policy, chuẩn bị tài nguyên, activate rồi report actual khi thật sự switch.
Nếu có ít nhất một RESTART_REQUIRED difference: toàn full-owner snapshot WAIT_RESTART, kể cả HOT fields; v1 chấp nhận HOT bị chậm.
Nếu baseline của existing RUNNING runtime UNKNOWN: PENDING_RECONCILE; không đoán HOT eligibility hoặc công bố APPLIED.
Fresh authenticated NOT_INITIALIZED instance có thể cold-initialize **full** target rồi report actual; không cần baseline cũ để bootstrap vô hạn.
Cold-start/restart phải là owner generation mới hoặc explicit owner-declared restart-equivalent reinitialization đã review tại CP-006; arbitrary HOT reload không đủ.
ConfigMgr không tạo restart action. Operator/owner/supervisor thực hiện theo quyền và Lifecycle gate hiện hành; STOPPING không bị config đổi thành RUNNING.

Ví dụ R1 đổi mqtt.endpoint, owner còn runtime R0; R2 patch publish interval giữ endpoint desired R1. Full R2 khác R0 ở endpoint nên vẫn WAIT_RESTART.
Startup missing secret có thể giữ owner NOT_READY/NOT_INITIALIZED; không tự dùng endpoint/default/credential khác để báo APPLIED.
APPLIED chỉ nói active configuration; jobs đã pin snapshot cũ và endpoint connectivity/readiness phải quan sát riêng theo owner contract.

## 5. Local activation fence và reports đến muộn

Owner phải có một serialized activation authority cho runtime của instance; không cho hai target switch ngược thứ tự do worker/IPC reply race.
Trong cùng store, nhận target hợp lệ nâng max_seen_target_revision; target trùng phải verify digest/content, revision thấp không hạ fence.
Ngay trước local activation, kiểm tra captured owner_instance/session vẫn hiện hành và target không thấp hơn max_seen; sai thì bỏ attempt/resync.
Commit mới chưa được owner quan sát vẫn có thể race với local activation target cũ; contract không hứa shared global lock/atomic notification.
Owner phải báo actual thực tế nếu target cũ đã active; ConfigMgr giữ desired mới pending, không giả rằng stale activation đã bị chặn toàn hệ thống.
Report từ current session với report_seq mới có thể cập nhật actual cũ; report_seq lùi/duplicate hoặc old manager/owner/reconcile session phải drop.
Actual cũ không làm current target APPLIED; attempt failure gắn target cũ cũng không làm current target APPLY_FAILED.
Owner restart phải lấy current target/fence qua reconcile; không dùng cached latest-number như bằng chứng desired hiện hành của lineage/session mới.

## 6. Failures, secrets và side effects

Chuẩn bị thất bại trước switch chỉ được giữ old actual LIVE nếu owner xác nhận runtime chưa đổi; report explicit failed target và safe reason.
Nếu failure sau partial local/external effects làm actual không xác định: giữ last-known ref HISTORICAL, current UNKNOWN/PENDING_RECONCILE, không hứa old runtime unchanged.
Owner resolve secret reference bằng quyền riêng; ConfigMgr chỉ biết reference/redaction. Missing/denied/invalid reference phải reason, không gửi plaintext/log secret.
Full snapshot unit không tự chứng minh arbitrary external effects transactional; CP-006 phải định nghĩa local config switch và fault boundary của từng owner.
Operator rollback là request mới với old values và current CAS; new revision tăng, không undo external effects hoặc tự rollback owner đã apply.
Runtime/job pins do owner chọn; active Power epochs/holds không reset budget, Lifecycle stop scope/config/deadline đã pin không đổi bởi activation/restart.

## 7. Persist/admission/retry boundary

ConfigMgr authenticate rồi bind immutable principal/request/store/catalog/expectedRevision/content/boot-clock/not_after trước admission.
Retained receipt/in-flight lookup phải trước deadline/current-CAS dành cho new operation; exact retry query/join cùng operation, không write lần hai.
Unknown operation chỉ admit trước not_after và trong current store/clock; writer serialize, transaction recheck global CAS và commit config+receipt nguyên tử.
not_after không là disk/fsync completion deadline; admitted operation timeout có thể commit sau đó và phải OUTCOME_UNKNOWN/query cùng identity.
Receipt retention/capacity hoặc current process không có record không chứng minh operation chưa commit; recover authoritative store trước new admission.
Expired/unknown identity không blind replay; reconcile desired/actual và dùng request mới/current expectedRevision nếu operator còn cần thay đổi.
Sau observed STOPPING hoặc Lifecycle authority UNKNOWN, reject new mutation; read/validation/query vẫn được, admitted commit có thể finish hoặc UNKNOWN.
Rule admission này áp dụng normal runtime ProposeChange. First initialization là explicit pre-start provisioning dùng trusted defaults và fresh-install authority trước normal workload activation, không đòi Lifecycle RUNNING hoặc cho arbitrary patch bypass gate.
Không đợi owner apply để hoàn tất persist, không đợi fsync vô hạn để kéo dài Lifecycle stop, không fake guaranteed flush trong deadline stop.

## 8. Bootstrap, store integrity và deployment

Chỉ authenticated fresh-install/provisioned authority cho phép atomic R0, versioned defaults/source DEFAULTS và initial full owner targets.
R0 được provision trước normal TCU workload activation; Lifecycle đọc committed R0 để self-init, tránh Config-waits-Lifecycle/Lifecycle-waits-Config. Existing initialized store không được đi lại bootstrap path; exact deployment/provisioning ownership vẫn là CP-002.
Missing file/path không chứng minh fresh install; previously initialized store bị mất/corrupt phải fail closed NOT_READY, không reset R0/default fallback.
Provisioning marker ownership, canonical storage recovery và supported atomic commit evidence là CP-002; rename đơn thuần chưa đủ.
Store identity bền vững qua manager restart; restore/reset/migration unsupported v1 và phải explicit error, không tự cấp new store để che lỗi.
Reference catalogue có thể validate mà owner offline; nếu required business check chưa có thì VALIDATION_PENDING/reject, chưa durable desired.

## 9. Per-owner và aggregate outcome

GetConfig trả current desired target từng owner cùng actual/confidence, activation target/state/reason và observation time; không một global applied revision giả.
GetChangeResult giữ immutable commit receipt và **pinned affected target set** của operation, tách khỏi current desired có thể đã đổi.
Outcome dưới đây là observation tại as_of của pinned set, không phải durable receipt khẳng định business luôn giữ snapshot đó.

| Ưu tiên | Derived summary cho pinned affected targets |
|---|---|
| 1 | APPLIED nếu mọi owner có LIVE actual_ref khớp chính xác pinned target_ref |
| 2 | PARTIAL nếu ít nhất một nhưng chưa đủ mọi owner khớp LIVE; kèm explicit pending/unknown/failure/superseded từng owner |
| 3 | Không owner khớp và có UNKNOWN knowledge => UNKNOWN; historical matches giữ riêng, không tính thành live success |
| 4 | Không khớp/không unknown, có explicit failure của pinned target => APPLY_FAILED |
| 5 | Không các trường hợp trên, pinned target đã bị newer desired thay thế => SUPERSEDED; không suy failed hoặc undo |
| 6 | Còn lại PENDING, kèm WAIT_RESTART/APPLYING hoặc reason; offline không được fake APPLIED |

Actual khớp pinned old target có thể cho operation cũ APPLIED tại as_of trong khi current desired mới vẫn pending; CLI phải hiển thị cả hai references.
Mất LIVE sau APPLIED làm current summary phải reevaluate; last-observed applied history không bị xóa nhưng không phải current truth.
Không tự rollback khi PARTIAL/APPLY_FAILED, không khẳng định owners chuyển đồng thời; persistence toàn changeset không là global activation transaction.

## 10. Gates và evidence

CP-001 profile/user review; CP-002 durable store/provisioning/recovery; CP-003 IPC/auth/content/session/fence; CP-004 finite budgets/performance;
CP-005 migration/reset/restore support; CP-006 real-owner schema/job/safe restart/local switch adoption: xem gate owners trong [SRS](configuration-manager-requirements.md#9-traceability-gates-và-review-status).
Tất cả scenario runtime, exact disk-crash durability, authentication/fences, Linux/BBB feasibility: **NOT RUN**. Document agreement không là user baseline hoặc ready-to-code evidence.
