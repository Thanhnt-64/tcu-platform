# HealthMgr — Đặc tả yêu cầu phần mềm

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

## Vai trò của tài liệu

HealthMgr thu report từ các service và cho CLI/consumer đọc trạng thái tổng hợp. Nó giữ riêng điều owner đã báo và điều collector hiện còn xác nhận được.

Owner báo lifecycle/readiness/health của mình; Health đánh giá tuổi report và kết nối; supervisor chịu restart/enforcement. Health không tự đổi dữ liệu business hoặc DTC của owner.

**Thuật ngữ cần biết.**

- **Capability/roster:** chức năng cần giám sát / danh sách chức năng và owner được deployment khai báo.
- **Heartbeat/progress:** report cho biết còn báo cáo / tiến độ công việc; một loại không tự chứng minh loại kia.
- **Reported/derived health:** health owner báo / đánh giá hiện tại sau khi xét nguồn, tuổi và kết nối.
- **Observe/coalescing:** đăng ký nhận trạng thái / gộp cập nhật và giữ bản mới nhất trong quota.

*Biên tập cách trình bày ngày 2026-12-06. Đọc [quy ước trình bày spec](reading-guide.md); các ID, giới hạn và trạng thái Proposed/deferred vẫn giữ phạm vi đã ghi.*

**Document ID:** SRS-HLT-001. **Version:** 0.1 engineering draft. **Ngày:** 2026-12-05, Asia/Saigon.
**Profile:** HLT-SIM-1 (mã package HLT-SIM1). **Owner/process:** HealthMgr / `health-service`.
**Status:** Proposed; assistant soạn theo ủy quyền engineering defaults; chưa user baseline. Scoped review/disposition được ghi tại [core platform review](../verification/core-platform-services-review.md), không mặc định approved.
**Evidence:** chưa implementation; mọi component/integration/fault/performance procedure bên dưới **NOT RUN**.

## 1. Mục đích, nguồn và thẩm quyền

HealthMgr tổng hợp khả năng quan sát của các capability trên Ubuntu BBB hoặc host Ubuntu dùng cho mô phỏng.
Nguồn: [SYS.2 §2](../sys2/platform-requirements.md#2-lifecycle-mode-và-nguồn), [SYS.2 §5](../sys2/platform-requirements.md#5-observability-time-security-và-resource-envelope), [SYS.3 catalogue](../sys3/service-catalog.md).
Contracts liên quan: [LifecycleMgr](lifecycle-manager-requirements.md), [ConfigMgr](configuration-manager-requirements.md), [HEALTH-REPORT-1](health-report-contract.md).
IPC theo [ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md): SocketDesignService tại mốc review `d057cda99ac0face8a1079d4ea95a1c60db43b82`; Driver/router là infrastructure process riêng.
PlantUML: [reporting](diagrams/health-reporting.puml), [recovery](diagrams/health-recovery.puml); source diagram không chứng minh runtime behavior.

| Nguồn | Authority / giới hạn |
|---|---|
| Ràng buộc user hiện có | Mỗi business service một process; application/adaptation tách; readiness/health riêng; simulation, không điều khiển nguồn/hardware BBB thật; reuse IPC theo ADR-002 |
| Engineering targets đã có trong SYS.2 | Heartbeat/progress tối đa mỗi 2s; không report 6s → UNKNOWN/UNRESPONSIVE; local query ≤1s và startup status/error ≤10s; restart supervisor tối đa 3/60s; tổng RSS ≤256MiB và CPU ≤60% một core |
| Defaults mới của HLT-SIM-1 | Trusted roster, full-owner snapshot, authenticated resync/fencing, finite limits §5, report-age rules và whole-owner config policy; proposed trong phiên này, chưa user acceptance riêng |
| Chưa có evidence | Exact bindings/auth, Driver integration, producer adoption, CPU/RSS/latency trên BBB; không thay target cũ bằng framework defaults |

Các parent vẫn Proposed; con số là mục tiêu cần đo, không phải kết quả đã đạt hoặc yêu cầu ISO/AUTOSAR.
Spec này chỉ refine allocation Health; khoảng trống parent được ghi ở HLT-DP, không tự sửa SYS.2 hay tạo user agreement mới.

## 2. Scope, ownership và failure boundary

| Owner | Trách nhiệm |
|---|---|
| HealthMgr | Current collector observation, last accepted owner reports, derived report responsiveness, coherent cached aggregate và counters của chính collector |
| Capability owner | Actual lifecycle/readiness/health, reason/counters nghiệp vụ, heartbeat/progress và cấu hình runtime thật; Health không ghi ngược trạng thái này |
| ConfigMgr + owner | Desired/persisted revision và actual activation qua CONFIG-OWNER-1; report Health không thay ReportApplied hoặc chứng minh APPLIED |
| Deployment/integrator | Trusted versioned capability roster, owner-to-capability binding và reporting expectations; không lấy dynamic registration làm quyền sở hữu |
| Lifecycle + supervisor | Stop intent, admission/cleanup plan, process exit/restart evidence và enforcement; Health không là manifest authority hay dependency bắt buộc để stop |
| Driver / OS facilities | Routing/session/correlation và process/log facilities; endpoint ID, PID hoặc UUID chưa là authenticated authorization |

Non-goals: DTC database, UDS/NRC policy, diagnostic job/progress model, MQTT/NTRIP/app implementation, canonical Vehicle Data/Power/GNSS, automatic restart hoặc automatic global TCU stop.
Ứng dụng được defer; roster không bắt app chưa triển khai phải READY. Một required capability đã khai báo không được âm thầm bỏ khỏi aggregate khi lỗi.
Driver outage/Health outage chỉ làm mất report authority; các data owner độc lập tiếp tục theo policy của chúng, không cần Health ACK mới xử lý nghiệp vụ.
Health không suy process dead từ timeout/disconnect; `reported STOPPED`, stop intent và supervisor-confirmed process exit là ba bằng chứng khác nhau.
Health cung cấp self-status không phụ thuộc chính producer reports; collector READY nghĩa dịch vụ tổng hợp sẵn sàng, không nghĩa mọi capability khỏe.

## 3. Mô hình trạng thái và thời gian

Mỗi capability có ba owner-reported fields độc lập: lifecycle `STARTING/RUNNING/STOPPING/STOPPED/FAILED`, readiness `READY/NOT_READY`, health `UNKNOWN/OK/DEGRADED/FAULT`; mỗi field có reason.
`last_report` giữ nguyên source values, instance, sequence và original observation time; không đổi owner FAULT thành OK khi chỉ nhận heartbeat.
`current_observation` riêng gồm link, authority, freshness, derived health/reason, evaluation time và ages; unknown không được điền bằng giá trị giả.
Report chưa từng có: UNKNOWN/NO_REPORT; tại `expected_since+6000ms` chưa có report hợp lệ: UNKNOWN/UNRESPONSIVE.
Có report: tại `now >= freshness_deadline` phải UNKNOWN/UNRESPONSIVE; trước mốc đó chỉ sử dụng owner health khi authority hiện hành đủ mạnh.
Cùng host, `freshness_deadline = min(original_observed_at+6000ms, accepted_receipt_at+6000ms)` trong cùng boot/clock domain; receipt không làm trẻ observation đã trễ.
Report sequence mới nhưng observation cũ không được gia hạn deadline vượt original ceiling; duplicate/replay/invalid/over-quota không refresh timer.
Provider disconnect lập tức làm current authority UNKNOWN, reason PROVIDER_DISCONNECTED; link và report timeout là fields độc lập, có thể cùng tồn tại.
Reconnect chỉ phục hồi authority sau authenticated resync và full snapshot mới; không dùng lịch sử, socket reconnect hoặc UUID mới như fresh proof.
Mất sequence ghi `sequence_gap_count`; không suy số business events đã mất, không backfill event history. Report hợp lệ mới có thể phục hồi current observation.
`progress_at`/counter tùy business tách khỏi report heartbeat: counter không tăng không tự chứng minh hung, còn heartbeat không chứng minh công việc đúng.
Query đánh giá toàn roster tại một `evaluated_at` từ cached facts; age/deadline không bị giữ nguyên vì không có event mới; không synchronous fan-out tới owners.
Deadline/age dùng monotonic boot clock đã bind; UTC chỉ annotation với time-quality `SYNCHRONIZED/UNSYNCHRONIZED`, nhảy ±1h không đổi verdict.
Clock domain/boot mismatch không được trừ trực tiếp. Same-host profile reject mismatch; declared remote fixture chỉ có receipt-age, source-age UNKNOWN và current derived health UNKNOWN/SOURCE_AGE_UNVERIFIED.
Remote receipt-age chỉ nói collector vừa nhận report, không chứng minh source vừa quan sát; không tự downgrade sang remote mode khi clock sai.
Collector restart tạo generation mới, mọi row UNKNOWN tới resync; v1 không persist/restore health facts như LIVE, và không reset business data/config của owner.

## 4. Semantic APIs, lỗi và stop

Tên API là contract nghiệp vụ, chưa là class/thread/IDL/binary encoding; chi tiết typed fields tại [HEALTH-REPORT-1](health-report-contract.md).

| API | Kết quả / điều kiện |
|---|---|
| GetCollectorStatus | Build/profile/config/roster revisions, collector lifecycle/readiness/health, ingress/observer/drop counters; không tổng hợp thành collector FAULT chỉ vì owner FAULT |
| BindProducer / ResyncProducer | Xác thực owner + actual producer instance theo roster; cấp collector generation/session challenge; không nhận đăng ký capability tùy ý |
| ReportHealth | Full snapshot toàn capability set của một owner binding; validate atomic trước replace; ACK chỉ nghĩa collector accepted report, không durable/business success |
| QueryStatus | Coherent cached all-roster snapshot hoặc subset hợp lệ, original/source + current observation/reason/age; thiếu dữ liệu vẫn trả row UNKNOWN |
| ObserveHealth | Atomic get-and-observe: capture initial full snapshot và install observer tại cùng revision fence với state publication; bounded latest-state stream sau fence, reconnect/gap bắt buộc resync; không guarantee mọi intermediate transition |
| ReleaseObserver | Idempotent đóng subscription hiện hành; không xóa producer hoặc last report |

Read-only role chỉ query/observe; producer role chỉ report bound capabilities; test-admin riêng cho fault fixture. Untrusted identity fields không tự cấp quyền.
Errors có `code, operation, capability/owner_ref?, collector_generation, reason, retryable, correlation_id`; không chứa secret/raw business payload và không map sang UDS NRC.
Stable semantic codes: INVALID_ARGUMENT, PAYLOAD_TOO_LARGE, UNAUTHORIZED, FORBIDDEN, UNKNOWN_CAPABILITY, OWNER_MISMATCH, STALE_INSTANCE, RESYNC_REQUIRED, STALE_SEQUENCE, CLOCK_DOMAIN_MISMATCH, STALE_OBSERVATION, CAPACITY_EXCEEDED, DEADLINE_EXCEEDED, STOPPING, NOT_READY.
Response failure/timeout không chứng minh report chưa accepted; producer tiếp tục sequence tăng với full snapshot, không cần durable operation retry hay unbounded retransmit queue.
Observe fence phải bao phủ report/link-loss/expiry publications giữa initial capture và stream handoff; initial cũ không overwrite successor. Latest cuối cùng phải được deliver hoặc explicit gap/close+RESYNC_REQUIRED, kể cả sau đó không còn report/query; expiry phải tự evaluate/publish theo monotonic deadline.
Collector tự đọc deployed roster và committed config/catalog để init; không đợi chính producer READY hoặc Lifecycle RUNNING để cung cấp status/error, tránh vòng startup.
Sau khi quan sát Lifecycle STOPPING: đóng BindProducer/observer admission mới, không mở lại từ message generation cũ; existing reports/reads chỉ trong cleanup window được cấp.
Profile đề xuất drain tối đa 500 ms từ lúc collector quan sát STOPPING, và luôn không vượt remaining Lifecycle cleanup deadline; hết window từ chối STOPPING/đóng stream, không chờ consumer ACK.
Lifecycle authority UNKNOWN chặn binding/subscription mới nhưng vẫn cho bounded read và authenticated existing reports; tự nó không là stop intent.
Nếu remaining deadline chưa biết hoặc đã hết, collector không kéo dài drain; stop adoption phải được Lifecycle owner/integrator bind tại HLT-DP-004 trước code.
Collector có thể báo last STOPPING; không hứa tự gửi final STOPPED sau exit. CLI fallback query supervisor/journald theo quyền, không dùng Health làm exit observer.

## 5. Finite limits và cấu hình HLT-SIM-1

Tất cả byte limits là encoded bytes tính cả envelope; validate count/length trước allocation/copy vượt cap. GiB/MiB/KiB dùng lũy thừa 2.

| Đối tượng | Default giới hạn / hành vi khi đầy |
|---|---|
| Roster/bindings | ≤64 required capabilities, ≤64 current producer bindings, ≤8 capabilities/owner; roster trùng/không đầy đủ/oversize làm collector NOT_READY, không accept partial roster |
| Report/request | Report ≤4KiB, full bound-owner set; mỗi request read/bind ≤4KiB; identifier ≤48 UTF-8 bytes, reason ≤64 bytes, ≤4 saturating uint64 counters/capability, không opaque extension/blob |
| Report ingress | Một pending latest report/producer, tổng ≤64 slots/256KiB; ≤4 accepted reports/s/producer, burst4; excess reject/counter, không refresh freshness; framework queues phải tính trong cap |
| Current/history | ≤64 normalized rows, ≤896 encoded bytes/row, envelope ≤4KiB; snapshot ≤64KiB; một last accepted record/capability, không event ring, disk spool hoặc historical replay queue |
| Read APIs | ≤8 in-flight +8 queued requests, tổng request storage ≤64KiB; caller deadline clamp ≤1s; hết chỗ reject trước admission, hết deadline không chờ owner |
| Observers | ≤8, mỗi observer một pending full snapshot ≤64KiB, tổng ≤512KiB; latest replaces old; tối đa 4 deliveries/s/observer, pending không drain >2s đóng RESYNC_REQUIRED; replacement không reset slow-consumer timer |
| Producer resync | ≤8 in-flight/32KiB, challenge hết hạn sau1s; candidate chưa accepted không thay current binding; full valid response trước ceiling mới hoàn tất resync |
| Volatile accounting | Report/bind/read/observer serialized staging tổng ≤1MiB; implementation object/codec/Driver overhead phải đo riêng, không coi encoded-byte cap là RSS proof |
| Logging/counters | Health allocation đề xuất1MiB trong quota persistent toàn hệ thống32MiB; invalid-input log ≤1/s burst5 toàn collector và counters tổng; uint64 saturates, không wrap |
| Performance allocation | Health target riêng RSS≤16MiB, CPU≤3% một core/60s tại fixture chuẩn bên dưới; IPC Driver và workload khác vẫn nằm trong SYS-OPS-009, chưa chứng minh tổng≤256MiB |

Health component fixture chuẩn đề xuất: 64 mock producers/64 capabilities, report mỗi 2 s,8 observers đọc latest mỗi 1 s và1 QueryStatus/s, chạy≥10 phút; fault/stress đo riêng.
Integrated benchmark dùng actual deployed roster/tải chuẩn SYS.2 và bao gồm IPC Driver; benchmark component không thay resource evidence toàn platform.
New targets: valid report admission verdict≤250 ms tại local collector ingress; expiry read đánh giá chính xác mốc6 s, change notification target≤250 ms sau decision; không cam kết external transit.
Manifest/identity/transport và mọi limit là RESTART_REQUIRED trong full owner config; timing parent2 s/6 s không expose HOT key cho operator tự thay.
V1 cho HOT chỉ `health.log_verbosity` trong enum ERROR/WARN/INFO; áp whole-owner snapshot theo CONFIG-OWNER-1, report actual độc lập Health aggregate.
Mixed HOT+RESTART_REQUIRED difference giữ toàn owner target WAIT_RESTART; invalid config giữ last applied, NOT_READY nếu chưa có hợp lệ; thay2 s/6 s cần parent impact/user review, không silent HOT override.

## 6. Software requirements

Mỗi mục có mã bên dưới là một yêu cầu. Contract/profile bổ sung chi tiết; bảng truy vết thu gọn giữ nguồn và case tham chiếu, không định nghĩa lại ID.


<a id="swe-hlt-001"></a>
### SWE-HLT-001 — Giữ HealthMgr là nơi tổng hợp quan sát

**Mục đích nghiệp vụ.** Cho phép giám sát độc lập mà không thay nghiệp vụ của service khác.

**Yêu cầu chính xác.**

- HealthMgr phải là process riêng, chỉ sở hữu aggregate/report observation.

**Giới hạn và xử lý lỗi.**

- Không sửa canonical owner state hoặc triển khai app/DTC/UDS business.


<a id="swe-hlt-002"></a>
### SWE-HLT-002 — Cung cấp trạng thái khi các producer chưa có

**Mục đích nghiệp vụ.** Giúp CLI thấy lỗi khởi động thay vì bị chờ dependency.

**Yêu cầu chính xác.**

- Local collector status/config error phải có trong startup target ≤10 s.
- cached status query target ≤1 s.

**Giới hạn và xử lý lỗi.**

- Không đợi producer/app/external dependency READY.


<a id="swe-hlt-003"></a>
### SWE-HLT-003 — Tách sự thật owner báo và đánh giá hiện tại

**Mục đích nghiệp vụ.** Tránh dùng health của collector để đại diện toàn bộ platform.

**Yêu cầu chính xác.**

- Mỗi row phải tách lifecycle/readiness/reported health/reasons, last_report và current observation.
- Collector health không đại diện mọi capability.


<a id="swe-hlt-004"></a>
### SWE-HLT-004 — Giữ danh sách capability từ deployment tin cậy

**Mục đích nghiệp vụ.** Tránh report tùy ý thêm hoặc xóa chức năng cần giám sát.

**Yêu cầu chính xác.**

- Roster phải tin cậy, có version và liên kết owner với expected capabilities rõ.
- Unknown/duplicate/foreign dynamic registration không được thêm/xóa required row.


<a id="swe-hlt-005"></a>
### SWE-HLT-005 — Xác thực người đọc và producer báo cáo

**Mục đích nghiệp vụ.** Ngăn process tự khai UUID hoặc endpoint để mạo danh owner.

**Yêu cầu chính xác.**

- Read/bind/report/observe phải kiểm tra authenticated principal/role và actual process-instance binding.
- Driver source/session, PID hoặc UUID riêng không đủ authorization.


<a id="swe-hlt-006"></a>
### SWE-HLT-006 — Nhận toàn bộ báo cáo của một owner

**Mục đích nghiệp vụ.** Tránh chỉ làm mới capability khỏe và che capability lỗi.

**Yêu cầu chính xác.**

- Producer phải report toàn bound owner set.
- không partial refresh.

**Giới hạn và xử lý lỗi.**

- Sai/missing/duplicate capability hoặc enum/type/count không hợp lệ phải reject toàn report trước replace.


<a id="swe-hlt-007"></a>
### SWE-HLT-007 — Giữ heartbeat riêng với tiến độ nghiệp vụ

**Mục đích nghiệp vụ.** Giúp nhận biết service còn báo cáo mà không giả định công việc đã hoàn thành.

**Yêu cầu chính xác.**

- Owner adapter phải phát full snapshot heartbeat/progress tối đa mỗi 2 s khi capability còn reporting.
- Heartbeat không tự đổi readiness/health hoặc chứng minh business progress.


<a id="swe-hlt-008"></a>
### SWE-HLT-008 — Đánh dấu thiếu report sau sáu giây

**Mục đích nghiệp vụ.** Cho phép thấy mất khả năng quan sát mà không kết luận process đã chết.

**Yêu cầu chính xác.**

- Khi ≥6 s không có current report hợp lệ, derived phải UNKNOWN/UNRESPONSIVE.
- Never-reported dùng expected_since.

**Giới hạn và xử lý lỗi.**

- Không tự đổi actual owner health hoặc kết luận process dead.


<a id="swe-hlt-009"></a>
### SWE-HLT-009 — Giữ mốc quan sát gốc của report

**Mục đích nghiệp vụ.** Tránh report tới muộn hoặc phát lại làm dữ liệu trông mới.

**Yêu cầu chính xác.**

- Cùng host phải giữ riêng original observation, receipt và evaluation timestamps.
- dùng min ceiling ở §3.
- Replay, old observation và report invalid/over-quota không gia hạn freshness.


<a id="swe-hlt-010"></a>
### SWE-HLT-010 — Hạ mức xác nhận khi producer mất kết nối

**Mục đích nghiệp vụ.** Giữ report cũ để điều tra nhưng không trình bày như trạng thái hiện hành.

**Yêu cầu chính xác.**

- Provider disconnect phải invalidate current authority và công bố link reason ngay khi quan sát.
- No-report timeout là fact riêng.
- last report chỉ còn lịch sử.


<a id="swe-hlt-011"></a>
### SWE-HLT-011 — Kiểm tra thứ tự report trong đúng phiên

**Mục đích nghiệp vụ.** Tránh dữ liệu cũ thay report mới hoặc reset timer.

**Yêu cầu chính xác.**

- Accepted producer snapshot phải liên kết collector generation/session và sequence tăng.
- Duplicate/non-increasing/retired-instance reports không đổi facts/timers.
- Sequence gap có counter riêng.


<a id="swe-hlt-012"></a>
### SWE-HLT-012 — Thay instance qua đồng bộ có xác thực

**Mục đích nghiệp vụ.** Tránh đổi UUID tự khai để né chống replay.

**Yêu cầu chính xác.**

- Instance replacement/reset sequence chỉ sau authenticated resync xác nhận actual authorized instance và retire binding cũ.
- UUID tự khai không tạo authority mới.


<a id="swe-hlt-013"></a>
### SWE-HLT-013 — Đồng bộ lại sau collector hoặc Driver lỗi

**Mục đích nghiệp vụ.** Tránh report lịch sử tự trở lại LIVE sau reconnect.

**Yêu cầu chính xác.**

- Collector/Driver reconnect hoặc collector restart phải lấy latest full owner snapshot qua resync.
- Đọc lại cache hoặc kết nối lên chưa đủ biến history thành current/LIVE.


<a id="swe-hlt-014"></a>
### SWE-HLT-014 — Đọc một bản tổng hợp nhất quán từ cache

**Mục đích nghiệp vụ.** Giữ status query nhanh và không phụ thuộc tất cả owner trả lời đồng thời.

**Yêu cầu chính xác.**

- Aggregate read phải dùng cached coherent roster tại một evaluated_at, kèm generation/revision/source/age/reasons.

**Giới hạn và xử lý lỗi.**

- Không synchronous fan-out hoặc bỏ missing owner để trả success.


<a id="swe-hlt-015"></a>
### SWE-HLT-015 — Nối initial snapshot liền với luồng Observe

**Mục đích nghiệp vụ.** Tránh bỏ trạng thái cuối ngay khi observer bắt đầu theo dõi.

**Yêu cầu chính xác.**

- Observe phải atomic capture initial/install observer tại revision fence chung publication.
- Successor/latest không mất qua handoff/coalescing.
- expiry tự publish dù không report/query.
- không bảo đảm mọi intermediate event.

**Giới hạn và xử lý lỗi.**

- Thiếu continuity proof phải gap/close+RESYNC_REQUIRED rõ.


<a id="swe-hlt-016"></a>
### SWE-HLT-016 — Dùng clock phù hợp cho timeout và tuổi report

**Mục đích nghiệp vụ.** Giữ kết quả giám sát đúng khi UTC được chỉnh.

**Yêu cầu chính xác.**

- Timeout/age/rate/backoff phải dùng bound monotonic domain.
- UTC jump ±1h không đổi verdict.
- Boot/domain mismatch không được so age trực tiếp.


<a id="swe-hlt-017"></a>
### SWE-HLT-017 — Giữ report từ xa ở mức chưa xác nhận nguồn

**Mục đích nghiệp vụ.** Tránh đánh đồng vừa nhận message với vừa có quan sát mới ở nguồn.

**Yêu cầu chính xác.**

- Remote fixture phải khai RECEIPT_ONLY, source-age UNKNOWN và derived UNKNOWN/SOURCE_AGE_UNVERIFIED.

**Giới hạn và xử lý lỗi.**

- Không suy source-fresh hoặc tự fallback từ wrong same-host clock.


<a id="swe-hlt-018"></a>
### SWE-HLT-018 — Kiểm tra kích thước trước cấp phát

**Mục đích nghiệp vụ.** Giữ full report và full roster trong giới hạn có thể xử lý.

**Yêu cầu chính xác.**

- Report/request/snapshot/roster/counter phải theo §5.
- Reject trước allocation vô hạn.
- toàn required set dùng cùng failure granularity.
- Counter saturation không wrap.


<a id="swe-hlt-019"></a>
### SWE-HLT-019 — Giới hạn mọi hàng đợi report và observer

**Mục đích nghiệp vụ.** Ngăn client chậm hoặc producer flood làm mất kiểm soát bộ nhớ.

**Yêu cầu chính xác.**

- Ingress/read/resync/observer/framework staging phải hữu hạn theo count và bytes.
- Overflow phải reject hoặc latest coalesce đúng §5.
- input bị reject không refresh timer.


<a id="swe-hlt-020"></a>
### SWE-HLT-020 — Giữ một report cuối thay vì lịch sử event

**Mục đích nghiệp vụ.** Giữ aggregator có tài nguyên hữu hạn và không biến thành kho replay.

**Yêu cầu chính xác.**

- V1 chỉ giữ một last report/capability và bounded latest snapshot.
- Collector restart không khôi phục historical thành fresh.

**Giới hạn và xử lý lỗi.**

- Không durable health replay/history spool.


<a id="swe-hlt-021"></a>
### SWE-HLT-021 — Ghi lỗi giám sát bằng mã platform an toàn

**Mục đích nghiệp vụ.** Giúp điều tra report lỗi mà không tạo NRC hoặc lộ dữ liệu.

**Yêu cầu chính xác.**

- Errors/logs phải có structured platform codes, UTC quality, monotonic và correlation.
- flood phải rate-limit, giữ tổng counters.

**Giới hạn và xử lý lỗi.**

- Không NRC, secret hoặc raw payload.


<a id="swe-hlt-022"></a>
### SWE-HLT-022 — Áp dụng cấu hình Health theo contract chung

**Mục đích nghiệp vụ.** Giữ config actual và các timing parent không bị đổi ngầm.

**Yêu cầu chính xác.**

- Health config phải validate full-owner snapshot, report actual theo CONFIG-OWNER-1.
- RESTART_REQUIRED/HOT và mixed-target WAIT_RESTART theo §5.

**Giới hạn và xử lý lỗi.**

- Không tự đổi parent2 s/6 s.


<a id="swe-hlt-023"></a>
### SWE-HLT-023 — Không lấy health OK thay bằng chứng config applied

**Mục đích nghiệp vụ.** Giữ trạng thái cấu hình dựa trên report activation đúng nguồn.

**Yêu cầu chính xác.**

- Health report không thay Config actual activation evidence.
- Desired, receipt hoặc health OK không được coi là actual APPLIED hoặc dùng để sửa owner config.


<a id="swe-hlt-024"></a>
### SWE-HLT-024 — Khởi tạo từ roster và cấu hình đã triển khai

**Mục đích nghiệp vụ.** Tránh vòng chờ producer và collector trong startup.

**Yêu cầu chính xác.**

- Collector phải bootstrap từ deployed roster và committed config/catalog.
- Local error vẫn đọc được khi invalid.

**Giới hạn và xử lý lỗi.**

- Không phụ thuộc runtime producer registration tạo startup cycle.


<a id="swe-hlt-025"></a>
### SWE-HLT-025 — Dọn Health trong thời hạn stop còn lại

**Mục đích nghiệp vụ.** Tránh observer hoặc report cuối kéo dài việc dừng.

**Yêu cầu chính xác.**

- Khi quan sát STOPPING, đóng admission mới cho bind/observer.
- Existing reads/reports/drain phải ≤500 ms và trong remaining Lifecycle window.

**Giới hạn và xử lý lỗi.**

- Không chờ final observer ACK.


<a id="swe-hlt-026"></a>
### SWE-HLT-026 — Giữ UNKNOWN khác với stop intent

**Mục đích nghiệp vụ.** Tránh mất liên lạc tự biến thành lệnh dừng hoặc mở lại STOPPING.

**Yêu cầu chính xác.**

- Lifecycle authority UNKNOWN chỉ chặn new binding/subscription, không giả stop intent.
- Stale RUNNING không mở STOPPING.
- Health không hứa final STOPPED event hoặc process-exit evidence.


<a id="swe-hlt-027"></a>
### SWE-HLT-027 — Giữ Health outage không điều khiển workload

**Mục đích nghiệp vụ.** Tránh aggregator lỗi làm dừng hoặc restart toàn bộ service.

**Yêu cầu chính xác.**

- Health/Driver outage không được tự dừng/restart data owners hoặc cản Lifecycle stop.
- Health chỉ phản ánh mất authority.
- supervisor giữ restart policy ≤3/60 s.


<a id="swe-hlt-028"></a>
### SWE-HLT-028 — Cô lập fault injection trong test

**Mục đích nghiệp vụ.** Cho phép học và kiểm thử mà không điều khiển nguồn BBB thật.

**Yêu cầu chính xác.**

- Fault injection chỉ dành test-admin trong Ubuntu sandbox.

**Giới hạn và xử lý lỗi.**

- Không cắt nguồn/reboot BBB, reset DTC hoặc tự tạo diagnostic/NRC outcomes.


<a id="swe-hlt-029"></a>
### SWE-HLT-029 — Ánh xạ report lên IPC đã chọn

**Mục đích nghiệp vụ.** Giữ việc tái sử dụng framework đáp ứng semantics của service.

**Yêu cầu chính xác.**

- IPC phải reuse ADR-002 Driver/router và owner semantics.
- Binding phải map auth/deadline/queues/reconnect/resync.
- Framework defaults không phải bằng chứng đạt target.


<a id="swe-hlt-030"></a>
### SWE-HLT-030 — Ghi evidence để tái hiện verification

**Mục đích nghiệp vụ.** Giữ kết quả có revision và điều kiện chạy rõ ràng.

**Yêu cầu chính xác.**

- Verification phải giữ software/profile/roster/config/clock/Driver revisions, seed/fault schedule và expected/actual.
- Chưa chạy phải ghi NOT RUN hoặc BLOCKED kèm reason.


<a id="swe-hlt-031"></a>
### SWE-HLT-031 — Đo tài nguyên và timing thực tế

**Mục đích nghiệp vụ.** Tránh lấy giới hạn serialized bytes thay bằng chứng RSS/CPU.

**Yêu cầu chính xác.**

- Phải đo Health RSS ≤16 MiB/CPU ≤3% một core cùng parent budgets/startup/query/report timing.
- Byte caps hoặc source review không chứng minh feasibility.


<a id="swe-hlt-032"></a>
### SWE-HLT-032 — Theo dõi các quyết định còn mở

**Mục đích nghiệp vụ.** Tránh mặc định kỹ thuật chưa review trở thành yêu cầu đã được user chốt.

**Yêu cầu chính xác.**

- Trước affected code/baseline phải chốt HLT-DP liên quan về parent delta, auth/binding/adoption/stop và actual performance.
- Defaults chưa review không được coi user-accepted.


<details>
<summary>Truy vết nguồn yêu cầu và hồ sơ kiểm chứng hiện có</summary>

| Mã yêu cầu | Parent | Planned verification |
|---|---|---|
| [SWE-HLT-001](#swe-hlt-001) | SYS-LC-001/003; SYS-OPS-001 | VHLT-01/03/23 |
| [SWE-HLT-002](#swe-hlt-002) | SYS-LC-002; SYS-OPS-001 | VHLT-01/02 |
| [SWE-HLT-003](#swe-hlt-003) | SYS-LC-001; SYS-OPS-001/002 | VHLT-03 |
| [SWE-HLT-004](#swe-hlt-004) | SYS-LC-001; SYS-OPS-006/010 | VHLT-04/05 |
| [SWE-HLT-005](#swe-hlt-005) | SYS-OPS-006/008 | VHLT-05/12 |
| [SWE-HLT-006](#swe-hlt-006) | SYS-LC-001; SYS-OPS-010/011 | VHLT-06/17 |
| [SWE-HLT-007](#swe-hlt-007) | SYS-OPS-002; SYS-LC-001 | VHLT-03/07 |
| [SWE-HLT-008](#swe-hlt-008) | SYS-OPS-002 | VHLT-07/08 |
| [SWE-HLT-009](#swe-hlt-009) | SYS-OPS-002/004/005 | VHLT-08/09/17 |
| [SWE-HLT-010](#swe-hlt-010) | SYS-OPS-001/002; SYS-LC-003 | VHLT-10 |
| [SWE-HLT-011](#swe-hlt-011) | SYS-OPS-002/005/010 | VHLT-09/11 |
| [SWE-HLT-012](#swe-hlt-012) | SYS-OPS-005/006 | VHLT-11/12 |
| [SWE-HLT-013](#swe-hlt-013) | SYS-LC-006/008; SYS-OPS-005 | VHLT-10/12/13 |
| [SWE-HLT-014](#swe-hlt-014) | SYS-OPS-001; SYS-LC-006 | VHLT-02/14 |
| [SWE-HLT-015](#swe-hlt-015) | SYS-LC-006; SYS-OPS-002/010 | VHLT-14/18 |
| [SWE-HLT-016](#swe-hlt-016) | SYS-OPS-004/005 | VHLT-15 |
| [SWE-HLT-017](#swe-hlt-017) | SYS-OPS-002/004/005 | VHLT-15/16 |
| [SWE-HLT-018](#swe-hlt-018) | SYS-OPS-010/011 | VHLT-06/17/19 |
| [SWE-HLT-019](#swe-hlt-019) | SYS-OPS-010/011 | VHLT-17/18/19 |
| [SWE-HLT-020](#swe-hlt-020) | SYS-LC-008; SYS-OPS-005/010 | VHLT-13/19 |
| [SWE-HLT-021](#swe-hlt-021) | SYS-OPS-003/008/010 | VHLT-20 |
| [SWE-HLT-022](#swe-hlt-022) | SYS-CFG-002/004/005/007; SYS-OPS-002 | VHLT-21 |
| [SWE-HLT-023](#swe-hlt-023) | SYS-CFG-001/004/005; SYS-LC-001 | VHLT-21/23 |
| [SWE-HLT-024](#swe-hlt-024) | SYS-LC-002/003; SYS-CFG-006 | VHLT-01/04 |
| [SWE-HLT-025](#swe-hlt-025) | SYS-LC-007; SYS-OPS-010 | VHLT-22 |
| [SWE-HLT-026](#swe-hlt-026) | SYS-LC-001/007/008 | VHLT-22 |
| [SWE-HLT-027](#swe-hlt-027) | SYS-LC-003/007; SYS-OPS-012 | VHLT-10/13/23 |
| [SWE-HLT-028](#swe-hlt-028) | SYS-LC-009; SYS-OPS-006/013 | VHLT-20/24 |
| [SWE-HLT-029](#swe-hlt-029) | SYS-OPS-001/006/010/011 | VHLT-12/17/25 |
| [SWE-HLT-030](#swe-hlt-030) | SYS-OPS-013 | VHLT-24/25 |
| [SWE-HLT-031](#swe-hlt-031) | SYS-LC-002; SYS-OPS-001/002/009 | VHLT-02/07/25 |
| [SWE-HLT-032](#swe-hlt-032) | SYS-LC-001/007; SYS-OPS-006/009/013 | VHLT-21/22/25 |

</details>


## 7. Planned verification procedures

**Toàn bộ 25 case: NOT RUN.** Controlled-clock component cases không thay integration timing trên process/Driver thật; không có kết luận Pass.
Mỗi run lưu exact revision/build/OS/hardware, declared roster, clock domain, config và timestamps; thiếu fixture/quyền ghi BLOCKED, không thay bằng mock rồi claim integration đạt.

| Case | Procedure | Expected observation / evidence |
|---|---|---|
| VHLT-01 | Start collector khi toàn producer absent; lặp invalid config và missing roster | Local status/error target≤10s; UNKNOWN rows hoặc collector NOT_READY rõ; không chờ producer/app hoặc silent default |
| VHLT-02 | Giữ một owner không đáp ứng, query whole roster ở tải chuẩn; đo local ingress/reply | Cached result target≤1s, owner UNKNOWN; packet trace không fan-out; startup/query latencies giữ số đo thực |
| VHLT-03 | Report RUNNING+NOT_READY+FAULT, heartbeat mới và progress đứng; đổi riêng từng field | Ba thuộc tính/reasons độc lập; owner FAULT không đổi bởi heartbeat, collector có thể READY/OK |
| VHLT-04 | Load roster duplicate/65 capabilities/owner>8; bỏ required producer và thử dynamic add | Reject toàn invalid roster; valid roster luôn đủ rows, missing giữ UNKNOWN, không tự thêm capability |
| VHLT-05 | Read role gọi Report; producer forge principal/foreign cap/session; unknown cap | Structured deny, không replace row/timer, audit không secret; Driver ID riêng không cho quyền |
| VHLT-06 | Multi-cap owner: omit một row, duplicate row, bad enum/type/counter rồi full valid report | Mỗi invalid report reject toàn owner snapshot; không refresh một phần; valid snapshot replace atomic |
| VHLT-07 | Producers phát mỗi2s; dừng một producer, query5.999s/6.000s theo controlled clock | Heartbeat maximum interval2s; exact threshold derived UNKNOWN/UNRESPONSIVE; actual reported health vẫn nguyên |
| VHLT-08 | Never-report row; delayed same-host observation ở tuổi4s rồi6s; replay sau đó | expected_since timeout đúng; deadline không vượt original+6s; stale reject và không reset report age |
| VHLT-09 | Duplicate/lower seq, gap seq, fresh seq mang observation cũ, over-quota flood | Không refresh bằng rejected/replayed data; gap counter đúng, latest valid mới có thể recover, không backfill queue |
| VHLT-10 | Disconnect provider khi report còn trẻ; qua6s; reconnect không resync; kill Driver | Link/disconnect và timeout riêng; authority mất ngay; history giữ nguyên; data owner độc lập còn hoạt động |
| VHLT-11 | Old producer tự gửi UUID mới/seq1; replace authorized instance, rồi old frames tới trễ | Unauthorized reset reject; new authenticated binding retire old; retired report không sửa facts/timers |
| VHLT-12 | Resync current producer, expired challenge, forged instance; restart Driver và delayed old reply | Bind current actual instance/challenge/generation, full fresh report mới phục hồi; old session/late reply reject |
| VHLT-13 | Kill/restart collector khi owner FAULT/OK; replay old report rồi resync | Generation mới, rows UNKNOWN tới fresh authenticated snapshot; không restored LIVE; owners không restart theo Health |
| VHLT-14 | Pause handoff sau initial capture R; inject riêng owner FAULT, link loss, expiry R+1 trước stream install; sau đó không report/query; lặp reconnect và reorder initial/successor | Atomic fence phải gồm R+1 trong initial mới hơn hoặc successor delivery; passive observer thấy final/latest hoặc explicit gap/close+resync; initial R không overwrite R+1; whole roster coherent |
| VHLT-15 | UTC jump±1h; boot/clock mismatch; future observation; reset monotonic fixture epoch | Deadline/verdict không đổi do UTC; wrong domain/future rejected; không tính age qua epoch hoặc silent remote fallback |
| VHLT-16 | Declared remote RECEIPT_ONLY fixture phát mới rồi giữ source timestamp cũ | Receipt-age có nghĩa riêng, source-age UNKNOWN, derived UNKNOWN/SOURCE_AGE_UNVERIFIED; không claim source fresh |
| VHLT-17 | Report>4KiB, queue/rate saturation, delayed handler; measure bytes/admission | Reject trước excess allocation, caps giữ, report verdict target≤250ms tại chuẩn; rejection không refresh freshness |
| VHLT-18 | 8 observers+thứ9; slow consumer>2s; updates nhanh hơn delivery rồi dừng ở final FAULT/link-loss/expiry; inject thiếu fence/continuity proof trong handoff | Caps/coalescing giữ final latest tới delivery hoặc explicit gap/close+RESYNC_REQUIRED; pending replacement không reset2s; thiếu proof không silently success; reconnect full fenced snapshot, không event replay |
| VHLT-19 | Fill read/resync slots,64 rows và maximum field sizes; counters tới uint64 max | Count+byte caps giữ, no wrap/no ring/spool; full snapshot fit≤64KiB; không evict required row để fit |
| VHLT-20 | Flood malformed/unauthorized input kèm secret-pattern payload; fault call bằng read role | Structured non-NRC errors, log rate≤1/s burst5 và total counter; secret scan sạch; fault denied trước effect |
| VHLT-21 | HOT verbosity; mixed limit+verbosity target; invalid timing change; mất Health report lúc Config actual APPLIED | Whole-owner activation/WAIT_RESTART đúng;2s/6s không HOT đổi; Config actual độc lập, Health không ghi desired/actual |
| VHLT-22 | STOPPING với slow observers; remaining cleanup<500ms; unknown gate; late old RUNNING | New admission đóng, existing reads/reports/drain bounded remaining window; không chờ ACK/final STOPPED; UNKNOWN không tự stop |
| VHLT-23 | Collector down khi CAN/Power/mock owner hoạt động; owner FAULT; supervisor exit/stop intent khác reported STOPPED | No automatic global stop/restart; business/config owners độc lập; process exit chỉ supervisor fact, Health không DTC/UDS side effect |
| VHLT-24 | Hai lần cùng seed/roster/config và schedule loss/delay/kill/UTC; thử fault ngoài sandbox | Reproducible business verdicts theo clock tolerance khai báo; artifacts đủ; không tác động power/hardware/host scope thật |
| VHLT-25 | Run fixture chuẩn≥10 phút rồi integrated actual roster trên Ubuntu/BBB với Driver pinned | Evidence RSS/CPU/bytes/latency và parent total workloads; vượt target ghi fail/rationale, thiếu BBB ghi BLOCKED; không source-review Pass |

## 8. Traceability, parent deltas và gates

| Parent group | Allocation |
|---|---|
| SYS-LC-001..003/006/008 | SWE-HLT-001..004,007,010,013..015,020,024,026..027: independent facts, startup, latest state và outage boundary |
| SYS-LC-007/009; SYS-OPS-012 | SWE-HLT-025..028: bounded stop observation, supervisor ownership và safe simulation |
| SYS-OPS-001..005/006/008 | SWE-HLT-002..003,005,007..017,020..021,029: cached reads, heartbeat, clock/auth/recovery |
| SYS-OPS-009..011/013 | SWE-HLT-004,006,011,015,018..021,025,028..032: quotas, evidence, gates và resource targets |
| SYS-CFG-001/002/004..007 | SWE-HLT-022..024: owner config/adoption, actual independence và whole-owner policy |

| Open gate | Owner / resolution trước affected code hoặc baseline |
|---|---|
| HLT-DP-001 — parent delta | BA/User + Architect: review roster authority, current-vs-reported semantics, full-owner atomic report, remote receipt-only và finite profile. Đây là refinements mới của SYS-LC/OPS; nếu cần system requirement mới hoặc đổi2s/6s/startup/query target, đề xuất delta có rationale/impact trước sửa parent, chưa user accepted |
| HLT-DP-002 — authenticated binding | Security/IPC integrator: actual principal/process credential, roster provenance, instance retirement, clock identity/challenge/replay fence; map IPC-001/004, không coi Driver registry là auth. Chốt codec byte accounting, error wire mapping và deadline/read-timeout IPC-002/003 trước code |
| HLT-DP-003 — producer adoption | Từng service owner + Config owner: whole bound set,≤2s report cadence, progress meaning, source clock, config schema/HOT/restart policy và self-report path; mock/reference roster không mặc định là contract đã adopt của mọi app |
| HLT-DP-004 — deployment/stop | Lifecycle/OS integrator: actual roster/unit/process mapping, Health/Driver ordering, stop deadline delivery/drain và fallback CLI quyền; align LP-002/006, CP-003/006, IPC-005; không dùng Health để chờ chính producers start/exit |
| HLT-DP-005 — finite/performance evidence | Developer/verification + platform integrator: prove framework queues/lifetimes/caps, fit≤64KiB, pin dependency/package IPC-006; đo startup/query/2s/6s/report latency/RSS/CPU trên actual build+BBB, phân bổ Driver trong≤256MiB; ghi evidence trước affected production code/acceptance, không coi proposal16MiB đã feasible |

Gate có thể đóng theo implementation slice với scope/evidence rõ; spec/static checks chưa đóng auth/adoption/runtime gates.
Phạm vi bàn giao là Proposed engineering draft có scoped peer-agent document review; chưa user baseline, implementation hoặc product verification. Lịch sử Git và trạng thái publish được ghi trong project handoff.
