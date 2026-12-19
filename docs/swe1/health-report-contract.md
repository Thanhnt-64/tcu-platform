# HEALTH-REPORT-1 — Semantic report và aggregate contract

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

## Vai trò của tài liệu

Đây là quy ước dữ liệu để owner báo Health và consumer đọc kết quả tổng hợp. Nó chốt ý nghĩa report, quyền báo capability, timestamps và trạng thái còn được xác nhận hay đã là lịch sử.

Producer chỉ báo nhóm capability được bind; collector kiểm tra và giữ full report; observer nhận latest snapshot. Mỗi API role có quyền riêng, không lấy ID tự khai làm bằng chứng.

**Thuật ngữ cần biết.**

- **Roster/binding:** danh sách capability được triển khai / liên kết đã xác thực giữa producer và phần được phép báo.
- **Original/receipt/evaluation time:** lúc nguồn quan sát / lúc collector nhận / lúc trả đánh giá hiện tại.
- **Source authority:** mức xác nhận report đến từ đúng producer và context hiện hành.
- **Revision fence:** ranh giới bảo đảm snapshot ban đầu nối tiếp luồng cập nhật, không bỏ trạng thái cuối lúc đăng ký.

*Biên tập cách trình bày ngày 2026-12-06. Đọc [quy ước trình bày spec](reading-guide.md); các ID, giới hạn và trạng thái Proposed/deferred vẫn giữ phạm vi đã ghi.*

**Document ID:** ICD-HLT-001. **Version:** 0.1. **Ngày:** 2026-12-05, Asia/Saigon. **Profile:** HLT-SIM-1.
**Status:** Proposed, companion normative semantics của [SRS-HLT-001](health-manager-requirements.md); chưa binding/IDL/binary ABI, chưa user baseline hoặc runtime verification.
SocketDesignService/Driver theo [ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md); protocol/router registration không tự cung cấp authorization.
Diagrams: [reporting](diagrams/health-reporting.puml), [recovery](diagrams/health-recovery.puml).

## 1. Typed conventions và ownership

`Id48` = UTF-8 string1..48 bytes từ allowlist identifier của deployed schema; không chứa free-form credentials.
`Reason64` = reason code đã khai báo kèm diagnostic text tùy chọn, tổng≤64 UTF-8 bytes; không raw payload/secret.
`U64` = unsigned64, sequence/revision không wrap; trước exhaustion kết thúc generation bằng authenticated replacement, counters saturate.
`MonoStamp` = `{boot_id:Id48, clock_id:Id48, ticks_ns:U64}`; so sánh chỉ trong cùng validated domain.
`UtcAnnotation?` = `{unix_ms:int64, quality:SYNCHRONIZED|UNSYNCHRONIZED}`; null được phép, không dùng cho freshness.
`Optional<T>`/null luôn có reason khi thiếu; không dùng0 làm placeholder timestamp đã biết. Enum values không biết phải reject, không cast sang OK.
Mọi declared length/count và encoded byte caps được kiểm trước oversized allocation; exact wire schema/canonical encoding là HLT-DP-002.

| Entity | Typed semantic fields / invariant |
|---|---|
| Roster | `roster_version:Id48, roster_digest:Id48, entries:1..64<RosterEntry>`; trusted deployed artifact, không online auto-enrollment |
| RosterEntry | `capability_id:Id48, owner_id:Id48, required:bool, expected_clock_mode:SAME_HOST|RECEIPT_ONLY`; v1 aggregate giữ toàn declared set, owner có1..8 capabilities |
| ProducerIdentity | `owner_id, producer_instance_id, boot_id:Id48`; principal/actual process credential lấy từ authenticated binding, không tin tự khai UUID/PID |
| CollectorIdentity | `collector_instance_id:Id48, collector_generation:Id48, boot_id:Id48`; generation mới sau restart, session cũ không còn hiệu lực |
| BoundProducer | `identity, collector_generation, report_session_id:Id48, bound_capability_ids:1..8<Id48>, roster_version, expected_clock_domain, mode`; complete mapping và candidate/current distinction |
| CapabilityState | `capability_id, lifecycle:STARTING|RUNNING|STOPPING|STOPPED|FAILED, lifecycle_reason:Reason64, readiness:READY|NOT_READY, readiness_reason:Reason64, health:UNKNOWN|OK|DEGRADED|FAULT, health_reason:Reason64` |
| Progress | `progress_counter:Optional<U64>, progress_at:Optional<MonoStamp>, progress_reason:Reason64`; optional theo owner, heartbeat không tự đổi counter |
| Counters | `0..4<{counter_id:Id48,value:U64}>`; defined meanings/unit do owner publish, stable within producer instance, không arbitrary key/value tree |

Roster sai/oversize/duplicate hoặc owner mapping không xác định làm collector NOT_READY, không cắt bớt entries để vừa quota.
`required` phản ánh deployed reporting expectation, không là flag producer được tự tắt; required=false vẫn giữ row khi đã nằm trong declared roster.
HLT-SIM-1 mặc định same-host Ubuntu boot clock; `clock_id` thực tế và CLOCK_BOOTTIME mapping phải chốt trước code, không trộn CLOCK_MONOTONIC với BOOTTIME tùy tiện.
Remote RECEIPT_ONLY chỉ explicit test fixture được roster cho phép; không mở thêm app/remote command scope.

## 2. Binding và authenticated resync

| Message | Typed fields / outcome |
|---|---|
| BindProducerRequest | `protocol_version:U64=1, roster_version, owner_id, producer_instance_id, boot_id, clock_id:Id48, declared_capability_ids:1..8<Id48>, correlation_id:Id48` + authenticated channel context |
| ResyncChallenge | `collector_identity, report_session_id:Id48, challenge_id:Id48, bound_set, challenge_issued_at:MonoStamp, challenge_expires_at:MonoStamp` (issued+1000ms), mode |
| ResyncSnapshot | Full ReportEnvelope bên dưới + challenge identity; newly evaluated owner snapshot, không copy historical observation chỉ vì challenge mới |
| BindingAccepted | Current authenticated binding, `accepted_sequence:U64, accepted_receipt_at:MonoStamp`; accepted whole snapshot, không durable proof |

Bind/resync không thay existing current instance cho tới khi xác thực actual authorized process và full valid response trước challenge ceiling.
Current same process reconnect giữ sequence tăng từ last accepted; muốn reset sequence phải chứng minh actual new producer instance qua trusted authority, không chỉ đổi UUID.
New instance acceptance retire old session/instance atomically; mọi delayed old frame/reply bị reject STALE_INSTANCE/RESYNC_REQUIRED.
Collector restart không có continuity proof: generation mới yêu cầu new challenge/full evaluation từ actual producer; replay từ old collector generation không hợp lệ dù seq lớn.
Driver reconnect retire route session và invalidate current authority, nhưng không là authorization để bind foreign instance hoặc reset sequence.
Nếu chưa có concrete credential/fencing implementation thì binding gate còn mở; không dùng test `principal` trong payload như production identity.

## 3. ReportEnvelope và acceptance

| Field | Type / ngữ nghĩa |
|---|---|
| `protocol_version` | U64=1; unsupported reject |
| `collector_generation`, `report_session_id` | Id48; match current authenticated binding; challenge ID bắt buộc trong resync response |
| `owner_id`, `producer_instance_id`, `roster_version` | Id48; match bound principal/instance/declared roster |
| `sequence` | U64≥1, strictly increasing cho current producer instance; retry cùng sequence không refresh |
| `original_observed_at` | MonoStamp; lúc owner đánh giá full report snapshot, không phải lúc collector decode hoặc replay |
| `utc` | Optional<UtcAnnotation>; không authority cho timeouts |
| `capabilities` | 1..8<{CapabilityState, Progress, Counters}>; exact complete bound set, no missing/duplicate/foreign row |
| `correlation_id` | Id48; trace only, không authentication hoặc durable operation ID |

`ReportEnvelope` encoded≤4096 bytes kể cả envelope; typed field maxima không cho phép vượt byte cap khi dùng đồng thời.
Producer phải chọn representation/counter set đủ cho complete declared owner set; không được drop required row để fit; không thể fit thì adoption/profile gate chưa đóng.
Collector validate schema/length → authenticated binding/roster/session → complete set → sequence/clock/observation → rate/capacity, rồi atomic replace full owner report.
Invalid report không thay current rows, sequence watermark hay accepted receipt; error counters của collector vẫn có thể tăng.
`accepted_receipt_at` là original collector ingress timestamp của frame sau này được accept, không processing/ACK time; xếp hàng/codec không tạo receipt mới.
Same-host original observation phải cùng validated boot/clock, không ở tương lai, và age<6000 ms tại receipt; stale/future/domain mismatch reject.
Sequence gap chỉ là khoảng trống report sequence, có thể do coalescing/loss: tăng gap count theo missing sequence bounded arithmetic; không tạo placeholders/history hoặc suy business sample loss.
ACK gồm `collector_generation, accepted_sequence, accepted_receipt_at, snapshot_revision`; mất ACK producer gửi full latest với sequence tăng, không unbounded retry queue.
Report accepted chỉ là volatile receipt; không nghĩa owner READY/healthy/durable hay đã làm business operation thành công.

## 4. QueryStatusSnapshot

| Entity/field | Type / ý nghĩa |
|---|---|
| Snapshot envelope | `collector_identity, profile_version, roster_version, applied_config_ref, snapshot_revision:U64, evaluated_at:MonoStamp, utc?, rows:1..64<CapabilityRow>, collector_status` |
| Observation fence | `collector_generation, observer_id:Id48, initial_revision:U64, initial_evaluated_at:MonoStamp`; logical boundary chung cho capture initial snapshot và install subscription, không quy định binary schema |
| CapabilityRow | `capability_id, owner_id, required, expected_since:MonoStamp, last_report:Optional<LastReport>, current_observation:Observation` |
| LastReport | Exact `producer_instance_id, sequence, original_observed_at, accepted_receipt_at, reported_state, progress, counters`; `classification:CURRENT_SOURCE_PROVEN|HISTORICAL|RECEIPT_ONLY` |
| Link | `CONNECTED|DISCONNECTED|UNKNOWN`, `link_reason`, `link_observed_at:Optional<MonoStamp>`; Driver route presence riêng không chứng minh process tồn tại |
| Authority | `CURRENT_SOURCE_PROVEN|UNKNOWN|RECEIPT_ONLY`, `authority_reason`; current source proof chỉ sau current authenticated full resync và valid same-host observation |
| Report freshness | `NEVER_REPORTED|WITHIN_WINDOW|TIMED_OUT`, `responsiveness:RESPONSIVE|UNRESPONSIVE|UNCONFIRMED`, `report_required:bool` từ roster/authority policy, không producer tùy chọn |
| Ages/deadline | `source_age_ms:Optional<U64>, receipt_age_ms:Optional<U64>, freshness_deadline:Optional<MonoStamp>`; source-age UNKNOWN cho remote/different epoch |
| Derived health | `UNKNOWN|OK|DEGRADED|FAULT`, `reason:Reason64`; riêng khỏi reported_state.health; không thêm UNRESPONSIVE vào owner health enum |
| Evidence references | Optional trusted `stop_intent_ref`, `process_exit_observation_ref` chỉ khi binding được adopt; kèm source/evaluation time, null không nghĩa no-stop/process-alive |
| Collector status | Own lifecycle/readiness/health+reasons, build/config/roster refs, active bindings/observers, report accept/reject/gap/drop counters; không all-owner summary success bit |

QueryStatus từ local cached facts tại một evaluated_at, không gọi owners; cả subset lẫn full query vẫn xác định roster version và unknown/missing rows rõ.
`snapshot_revision` tăng khi accepted owner snapshot/link/authority/expiry/roster generation thay đổi; age được tính lại mỗi read, không cần tăng revision mỗi tick.
Caller không được so revision giữa collector generations hoặc dùng equal revision để giữ age/freshness frozen.
Normalized row≤896 bytes và snapshot envelope≤4096 bytes;64 rows cộng envelope≤61440 bytes, dưới snapshot cap65536 bytes. Codec phải chứng minh accounting trước code; mọi field maximum không mặc nhiên dùng đồng thời được.
Report tạo normalized row vượt896 bytes phải reject toàn report trước replace; producer phải chọn diagnostic text/counters hữu hạn đủ fit complete owner set, không bỏ required row. Việc fit actual schema là adoption gate, chưa được chứng minh bằng phép cộng này.
Snapshot≤65536 bytes tính cả all rows; không pagination khiến caller lầm partial snapshot là complete. Không fit là explicit NOT_READY/profile defect, không evict row.
V1 last_report/history tối đa một record/capability, gộp trong normalized row budget; không full raw report archive hoặc per-event ring.

## 5. Derivation và recovery rules

1. Chưa có report: last_report=null, source/receipt age=null, derived UNKNOWN/NO_REPORT; sau expected_since+6 s thêm UNRESPONSIVE/TIMED_OUT.
2. Current authenticated same-host fresh report và connected link: classify CURRENT_SOURCE_PROVEN; derived health copy owner health, giữ owner reasons riêng.
3. Same-host deadline là min(original+6 s,receipt+6 s). `now >= deadline` tạo TIMED_OUT/UNRESPONSIVE, derived UNKNOWN; reported_state không đổi.
4. Provider/Driver disconnect: authority UNKNOWN, last_report HISTORICAL ngay khi collector quan sát; fresh-age counter không che disconnect. Nếu sau đó deadline qua, timeout vẫn hiển thị đồng thời link failure.
5. Valid report mới chỉ recover sau current binding/resync; stale sequence/retired session không effect. Old historical row không được gọi LIVE vì reconnect thành công.
6. Remote declared RECEIPT_ONLY: receipt responsiveness theo receipt+6 s, source-age null/UNKNOWN; last report RECEIPT_ONLY, derived UNKNOWN/SOURCE_AGE_UNVERIFIED dù reported health OK.
7. Collector restart: volatile facts mất, generation mới, current rows UNKNOWN; no restored fresh history. Owner giữ business state/config và tiếp tục independent processing.
8. `reported lifecycle STOPPED` hoặc link disconnected không chứng minh process exit. Lifecycle STOPPING chỉ stop intent; actual exit nếu có phải trusted supervisor fact riêng.

Never-report expected_since là thời điểm collector nhận trusted roster cho generation hiện hành, không UTC/user-supplied timestamp.
Clock mismatch trong SAME_HOST reject, không đổi mode; received original old epoch có thể log reason nhưng không tính source age.
Read at threshold tính bằng current monotonic now; notifications coalesce tối đa 4/s, target delivery≤250 ms sau decision tại normal local load, không bảo đảm mọi threshold event tới slow client.
No-report/disconnect không tự phát restart/stop/config writes/DTC. Supervisor policy≤3 automatic restarts/60 s không thuộc aggregator algorithm.

## 6. Observation, stop và quotas

Observe admission≤8 consumers là atomic get-and-observe: collector capture full snapshot tại fence R và install observer trong cùng ordering domain với report/link/expiry publication; không tách read R rồi đăng ký stream không fence.
Initial delivery là full snapshot R hoặc successor S≥R nếu đã coalesce; mọi publication R'>R phải được bao phủ bởi latest delivery revision≥R' hoặc explicit gap/close+RESYNC_REQUIRED. Initial cũ không được phát/apply sau successor mới hơn làm rollback trạng thái.
Bounded subscribe-first+catch-up được phép nếu chứng minh cùng guarantee; không chứng minh continuity phải signal gap/close và lấy full fenced resync, không coi success im lặng là đủ.
Mỗi consumer một pending latest snapshot≤64 KiB, tổng≤512 KiB, không event FIFO; latest cuối cùng giữ tới delivery hoặc explicit failure/cancel, dù sau handoff không còn owner report/query. In-flight/initial buffers vẫn tính trong existing staging caps, không tạo catch-up queue ngoài quota.
Updates replace pending snapshot và tăng coalesced counter; consumer không drain pending được>2 s thì đóng RESYNC_REQUIRED. Replacement không reset tuổi undrained pending đầu tiên; old generation/duplicate revisions không apply như new state.
Expiry dùng collector monotonic deadline để tự evaluate/publish UNKNOWN/UNRESPONSIVE và revision mới dù observer thụ động, không có report/query tiếp; link loss/FAULT publications cũng tham gia cùng fence. Coalescing chỉ bỏ intermediate states, không làm mất final/latest state qua initial-to-stream handoff.
Consumer sau gap/reconnect phải lấy full fenced Observe initial; QueryStatus riêng không chứng minh continuity cho stream tạo sau nó. Không yêu cầu server tái tạo từng event đã mất, và equal revision không cho phép freeze age/deadline.
Report ingress≤64 slots/256 KiB, một latest slot/producer; quota4 accepted/s burst4/producer. Rate rejects không refresh age; queue replacement phải giữ newest sequence và không tăng authority trước acceptance.
Full snapshot atomicity áp cho bound owner set cả normal/recovery/fault profiles; không producer nào có quyền refresh riêng row khỏe rồi che row lỗi.
Read≤8 in-flight+8 queued/64 KiB; resync≤8 in-flight/32 KiB; aggregate serialized staging≤1 MiB, bao gồm encoding buffers trong service adapter.
Class/object/framework overhead không nằm ngoài kiểm soát: SWE.2 phải tính allocation/lifetime và đo RSS; caps không tự chứng minh16 MiB target.
Quan sát Lifecycle STOPPING: reject new producer/observer admissions, existing read/report/drain≤min(500 ms,remaining cleanup); không còn positive window thì stop ngay, không chờ ACK.
Authority UNKNOWN không phải stop; existing reports và cached reads vẫn bounded. Late old RUNNING không mở admission đã STOPPING trong current stop epoch.
Health stop không yêu cầu producer final report hoặc mọi capability STOPPED; supervisor stop plan phải giữ provider phù hợp và confirm exit ngoài Health.
Error structure/stop policy/full-owner configuration limits theo SRS; platform errors không NRC. Stop/deadline binding chưa có không được tự coi daemon name đã triển khai guarantee.

## 7. Compatibility và gates

HLT-DP-001..005 trong SRS giữ authority: parent refinements, authenticated binding, producer/config adoption, deployment/stop và actual performance evidence.
Exact wire codec/service IDs/Driver routing, principal credentials, session fencing, framework queue byte accounting/read timeout và BBB packaging thuộc SWE.2 sau gate; không tạo IPC core mới.
Report protocol version khác/unknown fields không hỗ trợ trả INVALID_ARGUMENT/NOT_READY có reason, không silently decode thành success.
Contract không cấp read access cho secret refs/data ngoài role; logs chỉ reason/correlation/aggregate counters, không toàn envelope chứa business payload.
Document checks chưa là integration evidence. Tất cả VHLT trong SRS **NOT RUN**; chưa user baseline hay declaration of compliance. Scoped review/disposition theo [core platform review](../verification/core-platform-services-review.md), không mặc định approved.
