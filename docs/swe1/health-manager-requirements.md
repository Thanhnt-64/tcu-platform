# HealthMgr — Đặc tả yêu cầu phần mềm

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
Profile đề xuất drain tối đa 500ms từ lúc collector quan sát STOPPING, và luôn không vượt remaining Lifecycle cleanup deadline; hết window từ chối STOPPING/đóng stream, không chờ consumer ACK.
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

Health component fixture chuẩn đề xuất: 64 mock producers/64 capabilities, report mỗi2s,8 observers đọc latest mỗi1s và1 QueryStatus/s, chạy≥10 phút; fault/stress đo riêng.
Integrated benchmark dùng actual deployed roster/tải chuẩn SYS.2 và bao gồm IPC Driver; benchmark component không thay resource evidence toàn platform.
New targets: valid report admission verdict≤250ms tại local collector ingress; expiry read đánh giá chính xác mốc6s, change notification target≤250ms sau decision; không cam kết external transit.
Manifest/identity/transport và mọi limit là RESTART_REQUIRED trong full owner config; timing parent2s/6s không expose HOT key cho operator tự thay.
V1 cho HOT chỉ `health.log_verbosity` trong enum ERROR/WARN/INFO; áp whole-owner snapshot theo CONFIG-OWNER-1, report actual độc lập Health aggregate.
Mixed HOT+RESTART_REQUIRED difference giữ toàn owner target WAIT_RESTART; invalid config giữ last applied, NOT_READY nếu chưa có hợp lệ; thay2s/6s cần parent impact/user review, không silent HOT override.

## 6. Software requirements

Mỗi dòng dưới đây là một requirement definition; chi tiết contract/profile là phần tham chiếu của yêu cầu, không tạo ID trùng.

| ID | Yêu cầu quan sát được | Parent | Planned verification |
|---|---|---|---|
| SWE-HLT-001 | HealthMgr phải là process riêng, chỉ sở hữu aggregate/report observation; không sửa canonical owner state hoặc triển khai app/DTC/UDS business | SYS-LC-001/003; SYS-OPS-001 | VHLT-01/03/23 |
| SWE-HLT-002 | Local collector status/config error phải có trong startup target≤10s, cached status query target≤1s; không đợi producer/app/external dependency READY | SYS-LC-002; SYS-OPS-001 | VHLT-01/02 |
| SWE-HLT-003 | Mỗi row phải tách lifecycle/readiness/reported health và reasons, last_report khỏi current observation; collector health không đại diện tất cả capability | SYS-LC-001; SYS-OPS-001/002 | VHLT-03 |
| SWE-HLT-004 | Roster phải trusted/versioned, bind explicit owner/expected capabilities; unknown/duplicate/foreign dynamic registration không được thêm hoặc xóa required row | SYS-LC-001; SYS-OPS-006/010 | VHLT-04/05 |
| SWE-HLT-005 | Read/bind/report/observe phải enforce authenticated principal/role/actual process-instance binding; Driver source/session, PID hay UUID riêng không đủ authorization | SYS-OPS-006/008 | VHLT-05/12 |
| SWE-HLT-006 | Producer chỉ được report toàn bound owner set; sai/missing/duplicate capability, invalid enum/type/count phải reject toàn report trước replace, không partial refresh | SYS-LC-001; SYS-OPS-010/011 | VHLT-06/17 |
| SWE-HLT-007 | Owner adapter phải emit heartbeat/progress full snapshot tối đa mỗi2s khi capability còn reporting; heartbeat không tự đổi readiness/health hoặc chứng minh business progress | SYS-OPS-002; SYS-LC-001 | VHLT-03/07 |
| SWE-HLT-008 | Tại≥6s không có current report hợp lệ phải derived UNKNOWN/UNRESPONSIVE; never-reported dùng expected_since; không tự đổi actual owner health hay kết luận process dead | SYS-OPS-002 | VHLT-07/08 |
| SWE-HLT-009 | Cùng host phải giữ original observation/receipt/evaluation timestamps riêng và dùng min ceiling §3; replay, old observation, invalid/over-quota report không gia hạn freshness | SYS-OPS-002/004/005 | VHLT-08/09/17 |
| SWE-HLT-010 | Provider disconnect phải invalid current authority và công bố link reason ngay khi được quan sát; no-report timeout là fact riêng, last report chỉ còn lịch sử | SYS-OPS-001/002; SYS-LC-003 | VHLT-10 |
| SWE-HLT-011 | Mỗi accepted producer snapshot phải bind collector generation/session và sequence tăng; duplicate/non-increasing/retired-instance reports không thay facts/timers, sequence gap có counter riêng | SYS-OPS-002/005/010 | VHLT-09/11 |
| SWE-HLT-012 | Instance replacement/reset sequence chỉ sau authenticated resync xác nhận actual authorized instance và retire binding cũ; đổi UUID tự khai không tạo authority mới | SYS-OPS-005/006 | VHLT-11/12 |
| SWE-HLT-013 | Collector/Driver reconnect hoặc collector restart phải resync latest full owner snapshot; historical cache không trở lại current/LIVE chỉ vì đọc lại hoặc kết nối lên | SYS-LC-006/008; SYS-OPS-005 | VHLT-10/12/13 |
| SWE-HLT-014 | Aggregate read phải từ cached coherent roster tại một evaluated_at, kèm generation/revision/source/age/reasons; không synchronous fan-out hoặc bỏ missing owner để trả success | SYS-OPS-001; SYS-LC-006 | VHLT-02/14 |
| SWE-HLT-015 | Observe phải atomic capture initial/install observer tại revision fence chung với publication; successor/latest không mất qua handoff/coalescing, expiry tự publish dù không report/query; thiếu continuity proof phải explicit gap/close+RESYNC_REQUIRED, không bảo đảm mọi intermediate event | SYS-LC-006; SYS-OPS-002/010 | VHLT-14/18 |
| SWE-HLT-016 | Timeout/age/rate/backoff phải dùng bound monotonic domain; UTC jump±1h không đổi verdict; boot/domain mismatch không được so age trực tiếp | SYS-OPS-004/005 | VHLT-15 |
| SWE-HLT-017 | Remote fixture phải explicit RECEIPT_ONLY, source-age UNKNOWN và derived UNKNOWN/SOURCE_AGE_UNVERIFIED; không tự suy source-fresh hoặc tự fallback từ wrong same-host clock | SYS-OPS-002/004/005 | VHLT-15/16 |
| SWE-HLT-018 | Report/request/snapshot/roster/counter limits phải theo §5; reject trước unbounded allocation, toàn required set cùng failure granularity và saturation không wrap | SYS-OPS-010/011 | VHLT-06/17/19 |
| SWE-HLT-019 | Ingress/read/resync/observer/framework staging phải hữu hạn theo count+bytes; overflow reject hoặc latest coalesce đúng §5, không refresh timer bằng input bị reject | SYS-OPS-010/011 | VHLT-17/18/19 |
| SWE-HLT-020 | V1 chỉ giữ một last report/capability và bounded latest snapshot; không durable health replay/history spool; collector restart không khôi phục historical thành fresh | SYS-LC-008; SYS-OPS-005/010 | VHLT-13/19 |
| SWE-HLT-021 | Errors/logs phải structured platform codes, UTC quality/monotonic/correlation; không NRC hoặc secret/raw payload; flood rate-limit giữ tổng counters | SYS-OPS-003/008/010 | VHLT-20 |
| SWE-HLT-022 | Health config phải validate full-owner snapshot, report actual theo CONFIG-OWNER-1; RESTART_REQUIRED/HOT và mixed-target WAIT_RESTART theo §5, không tự đổi parent2s/6s | SYS-CFG-002/004/005/007; SYS-OPS-002 | VHLT-21 |
| SWE-HLT-023 | Health report không thay Config actual activation evidence; desired/receipt/health OK không được tổng hợp thành actual APPLIED hoặc sửa owner config | SYS-CFG-001/004/005; SYS-LC-001 | VHLT-21/23 |
| SWE-HLT-024 | Collector phải tự bootstrap từ deployed roster+committed config/catalog, local error còn đọc được khi invalid; không runtime producer registration/startup dependency cycle | SYS-LC-002/003; SYS-CFG-006 | VHLT-01/04 |
| SWE-HLT-025 | Quan sát STOPPING phải đóng new bind/observer admission, bounded existing reads/reports/drain≤500ms trong remaining Lifecycle window; không đợi final observer ACK | SYS-LC-007; SYS-OPS-010 | VHLT-22 |
| SWE-HLT-026 | Lifecycle authority UNKNOWN chỉ chặn new binding/subscription, không giả stop intent; stale RUNNING không mở STOPPING; Health không hứa final STOPPED event hay process-exit evidence | SYS-LC-001/007/008 | VHLT-22 |
| SWE-HLT-027 | Health/Driver outage không được tự dừng/restart data owners hoặc cản Lifecycle stop; Health chỉ phản ánh mất authority, supervisor giữ restart policy≤3/60s | SYS-LC-003/007; SYS-OPS-012 | VHLT-10/13/23 |
| SWE-HLT-028 | Fault injection chỉ test-admin trong sandbox Ubuntu, không cắt nguồn/reboot BBB, reset DTC hay tự tạo diagnostic/NRC outcomes | SYS-LC-009; SYS-OPS-006/013 | VHLT-20/24 |
| SWE-HLT-029 | IPC phải reuse ADR-002 Driver/router và owner semantics; binding phải map auth, deadline, queues, reconnect/resync, không nhận framework default như bằng chứng đạt target | SYS-OPS-001/006/010/011 | VHLT-12/17/25 |
| SWE-HLT-030 | Verification phải pin software/profile/roster/config/clock/Driver revisions, seed/fault schedule và expected/actual; mọi chưa chạy ghi NOT RUN hoặc BLOCKED có reason | SYS-OPS-013 | VHLT-24/25 |
| SWE-HLT-031 | Health process target RSS≤16MiB/CPU≤3% một core và parent budgets/startup/query/report timing phải đo thực tế; không claim feasibility từ byte caps/source review | SYS-LC-002; SYS-OPS-001/002/009 | VHLT-02/07/25 |
| SWE-HLT-032 | Trước affected code/baseline phải chốt relevant HLT-DP về parent delta, auth/binding/adoption/stop và actual performance; defaults chưa review không được coi user-accepted | SYS-LC-001/007; SYS-OPS-006/009/013 | VHLT-21/22/25 |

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
