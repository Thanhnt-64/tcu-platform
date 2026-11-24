# Đặc tả yêu cầu phần mềm — PowerMgr

**Document:** SRS-PWR-001. **Version:** 0.1 engineering draft. **Ngày:** 2026-11-22, Asia/Saigon.
**Profile:** PWR-SIM-1. **Owner/process:** PowerMgr / `power-service`.
**Review:** Customer/Software Architect/Developer là ba agent đóng vai; đồng thuận của họ không phải user acceptance hay automotive assessment độc lập.
**Implementation:** chưa có; kiểm thử sản phẩm/phần cứng NOT RUN. Chưa baseline toàn hệ thống và không tuyên bố tương thích ISO/AUTOSAR.

## 1. Mục đích và thẩm quyền tài liệu

Đặc tả hành vi quan sát được của power business service có thể tái sử dụng trên Ubuntu; toàn bộ input bên ngoài và tác động nguồn đều giả lập.
PowerMgr cung cấp nguồn/ignition chuẩn và mô hình idle policy hữu hạn được đề xuất; LifecycleMgr tiếp tục sở hữu operating mode và điều phối software stop.

| Thẩm quyền | Phạm vi |
|---|---|
| Ràng buộc user đã xác nhận | Nguồn/ignition độc lập; mất nguồn không bảo đảm cleanup; chỉ mô phỏng; mỗi business service một process; app/adaptation tách lớp |
| Yêu cầu hệ thống hiện có | [Platform requirements](../sys2/platform-requirements.md), [signal quality](../sys2/vehicle-data.md), [service allocation](../sys3/service-catalog.md) |
| Đề xuất bổ sung | [SYS-PWR addendum](../sys2/power-policy-addendum.md): hold hữu hạn, parking epoch, idle eligibility và recovery |
| Bằng chứng thảo luận | [Đối thoại công khai ba vai](../proposals/power/design-discussion.md); agents đề xuất learning profile, không quyết định thay user |

Mọi con số mới của PWR-SIM-1 là engineering default chờ review, không phải giá trị tiêu chuẩn automotive hay hiệu năng đã chứng minh.
Ngưỡng freshness của ignition lấy từ signal catalog hiện có, không thay thế quality model đã thống nhất.
Mâu thuẫn với parent/interface phải được ghi nhận và review; implementation không được âm thầm chọn cách diễn giải.

Diagrams: [ranh giới ownership](diagrams/power-boundary.puml), [tương tác hold/stop/loss](diagrams/power-hold-lifecycle.puml).

## 2. Phạm vi và phân công trách nhiệm

| Owner | Sở hữu | Không suy diễn thành |
|---|---|---|
| PowerMgr | Nguồn/ignition chuẩn, quality/timestamp gốc, epoch, hold, kết quả/lý do idle eligibility | Operating mode, dừng từng app, nguồn dự phòng hay quyền thực thi sleep |
| LifecycleMgr | Operating context, stop admission và điều phối software stop hữu hạn | Điều khiển điện vật lý hoặc quyền sở hữu hold của PowerMgr |
| Input adaptation / harness | Input nguồn/ignition mô phỏng có thứ tự, producer identity; hành động test abrupt loss | Công tắc nguồn BBB thật hoặc bảo đảm giao event LOST trước khi kết thúc workload |
| Từng app/service | Phản ứng nghiệp vụ với context; acquire/renew/release hold của mình khi cần | Quyền chạy vô hạn hay bảo đảm hoàn tất ECU operation |
| Vehicle Data | Read-only ignition projection giữ origin metadata | Ignition writer thứ hai hoặc tính lại freshness từ thời điểm IPC nhận |
| ConfigMgr / HealthMgr | Versioned configuration / tổng hợp quan sát | Quyền tự tạo giá trị nguồn hoặc coi thiếu input là process failure |

MCU communication profile vẫn chỉ gồm PN/CAN/ISO-TP. Tài liệu này không bổ sung board-power API cho MCU.
Chưa lựa chọn hành vi suspend, reboot, GPIO, rail, transceiver wake, battery drain hoặc ngưỡng điện áp thật.
Input adapter có thể là module implementation; tầng logic thấp hơn không mặc định thành business process mới.

## 3. Mô hình trạng thái, thời gian và identity

### 3.1 Nguồn và ignition

Nguồn có giá trị AVAILABLE hoặc LOST do harness chốt, gắn producer generation/revision.
PWR-SIM-1 không có source heartbeat định kỳ hoặc phép đo điện áp.
Trước giá trị nguồn có thẩm quyền đầu tiên, hoặc khi adapter disconnect, nguồn hiện tại là UNKNOWN; last-observed value chỉ là metadata lịch sử.
UNKNOWN khác LOST. Sample ignition OFF không phải input mất nguồn.

Ignition nhận OFF/ACC/ON/START, hoặc null trước sample hợp lệ đầu tiên trong input generation hiện tại.
Hai trường độc lập là `value_status = UNAVAILABLE/FRESH/STALE` và `last_input_status = NONE/VALID/INVALID`.
Input hợp lệ cập nhật last-valid value/time; input lỗi xác định được là ignition chỉ thay last-input status.
Khi `receive_age_ms >= 3000`, last-valid value là STALE; trước ranh giới đó là FRESH.
Age tính từ lúc nhận sample hợp lệ, không chứng minh tuổi phép đo vật lý. Input unmapped/malformed không xác định được signal không tùy ý invalidate ignition.
Input hợp lệ cùng giá trị vẫn làm mới age; riêng age tăng không bắt buộc tạo event theo từng tick.

### 3.2 Clock domain và các generation

Trong deployment Ubuntu này, owner và PowerMgr dùng chung host boot/monotonic clock domain.
Boot identity cùng Power service generation phân biệt restart với counter wrap hoặc process ID được tái sử dụng.
Input-producer generation, snapshot revision, epoch identity và owner instance có ý nghĩa riêng, không thay thế lẫn nhau.
Generation là identity, không có thứ tự số hoặc từ điển. Authenticated resync chọn một active producer generation và một active Lifecycle gate generation; event thông thường không được tự thay lựa chọn này.
Sau resync, chỉ nhận revision tăng trong active generation; revision nhỏ hơn hoặc bằng là obsolete/duplicate, không đổi state, tạo epoch hoặc làm mới freshness. Mỗi ignition sample mới phải có producer revision mới dù giá trị không đổi.
Packet thuộc generation đã retired bị loại, kể cả khi revision lớn; snapshot resync giữ origin time thay vì biến dữ liệu cũ thành sample vừa nhận.
Gate disconnect hoặc thay generation làm gate UNKNOWN đến khi đồng bộ current snapshot; RUNNING cũ không mở lại STOPPING đã quan sát. Quy tắc này không làm API đọc nguồn phụ thuộc vào gate.
UTC chỉ là metadata; đổi UTC không gia hạn freshness, lease, epoch hoặc admission deadline.
Clock khác host và IPC binding thay thế cần review interface tại PP-003 trước implementation.

### 3.3 Parking epoch và recovery

Epoch mới bắt đầu khi last-valid ignition trong producer generation đang sống là ACC/ON/START rồi nhận sample OFF hợp lệ.
Mốc bắt đầu là thời điểm nhận OFF; không khẳng định đây là thời điểm cạnh ignition vật lý.
Khoảng thiếu input giữa active và OFF không xóa last-valid active trong cùng producer generation.
Ngân sách wall time hết sau 60 giây từ đầu epoch, không phụ thuộc số hold trùng nhau hoặc số lần renew.
OFF lặp, input invalid/stale và disconnect/reconnect cùng generation không khởi động lại ngân sách.
Ignition active hợp lệ kết thúc parking epoch và vô hiệu token còn lại; một OFF hợp lệ sau đó có thể tạo epoch mới.

PowerMgr startup/restart nhận OFF không có ngân sách hold đến khi Power generation mới quan sát active rồi OFF.
Producer restart vô hiệu epoch/token cũ và reset current ignition quality; riêng OFF không tạo ngân sách thay thế.
Không phục hồi hold hoặc current operational signal từ đĩa như live state.
Recovery bảo thủ này chỉ áp dụng cho advisory eligibility; phải review lại trước khi thực thi sleep thật.

## 4. Interface theo ngữ nghĩa

Tên operation xác định business behavior; chưa lựa chọn IDL, encoding, pointer ownership, threading hoặc transport.

| Operation | Ngữ nghĩa bắt buộc |
|---|---|
| GetPowerContext | Snapshot nhất quán gồm Power/input generation, revision, evaluation time, nguồn, ignition quality/origin time, epoch, eligibility và reason |
| ObservePowerContext | Initial/reconnect resync và latest-state changes hữu hạn; phát hiện stream interruption; không cam kết history lossless |
| ListHolds | Owner/work identity hữu hạn, public debug hold_id, Power generation/epoch, effective deadline và remaining lifetime; không lộ mutation token hoặc credential |
| AcquireHold | Owner instance đã xác thực, work key, TTL và immutable operation envelope; một hold/owner/work key; không phát sinh hardware action |
| RenewHold | Token hiện hữu và owner, operation envelope mới; chỉ gia hạn trong TTL từng lần và epoch end gốc |
| ReleaseHold | Token hiện hữu và owner, operation envelope mới; bỏ hold còn hiệu lực hoặc báo token đã hết hiệu lực khi còn biết identity |
| ObserveLifecycleGate | Context RUNNING/STOPPING có thứ tự generation/revision; gate unknown/disconnected chặn acquire/renew, không chặn source read API |
| InjectInput | Chỉ đường test harness được cấp quyền; app thông thường không có setter nguồn, ignition hoặc adapter connectivity |

Acquire cho owner/work key đang có hiệu lực trả identity hiện hữu, không gia hạn deadline; muốn gia hạn phải RenewHold.
Không response hold nào cấp quyền thực thi công việc mới.
Release sau expiry không kích hoạt lại hold; token thuộc Power generation cũ bị báo stale dù slot số đã tái sử dụng.
Token history hữu hạn có thể nhận diện token expired khi còn lưu; sau đó trả unknown/stale thay vì bịa kết quả thành công.
Owner-authorized API có thể trả opaque mutation token của chính caller; CLI/aggregate observer/log chỉ dùng debug hold_id không có quyền mutation và phải redact token/credential.
Release không yêu cầu nguồn AVAILABLE, ignition FRESH hoặc gate RUNNING: source/gate outage không chặn giải phóng. Nó vẫn cần owner, token/envelope, Power generation và result-cache admission hợp lệ.
Nếu cache đầy thì release mới cũng không mutation; hold vẫn hết hạn theo deadline đã có, không được gia hạn để chờ release.

### 4.1 Mutation và retry envelope

Envelope gồm operation kind, content-bound operation ID, owner instance, host clock/Power generation, epoch, `not_after` tuyệt đối và payload.
Content binding gồm deadline và token/work parameters. Giữ operation ID nhưng thay các trường này là invalid.
Canonical encoding, authenticated identity mapping và content-binding mechanism là gate PP-003.
Thứ tự xử lý bắt buộc: (1) xác thực owner, kiểm tra current Power generation, clock domain và content-bound envelope; (2) tìm exact cached operation; (3) chỉ khi operation chưa biết mới xét admission hiện tại.
Exact retry còn cache trả historical outcome mà không mutation, kể cả khi token đã hết hạn, epoch đã đóng hoặc gate đã STOPPING/UNKNOWN; response đánh giá riêng current token validity. Power generation cũ luôn bị loại trước cache lookup.
Operation chưa biết chỉ được admission nếu `now < not_after <= now + 1000 ms`; acquire/renew còn phải có current epoch và các điều kiện hiện tại. Release kiểm tra epoch gắn với token nhưng không đòi epoch vẫn mở hoặc idle eligibility còn đúng.
Response phân biệt original outcome với current token validity; grant thành công cũ không được giả thành hold đang sống. Không tìm thấy cache record không chứng minh operation chưa từng được thực hiện.

Reserve result-cache slot trước mutation, giữ outcome 120 giây và không đẩy bỏ sớm chỉ để nhận mutation khác.
Cache tối đa 256 entries. Cache đầy từ chối admission trước tác dụng; bản thân rejection không cần record cache vô hạn.
Sau cache expiry, envelope gốc đã quá `not_after` và bị loại trước tác dụng; server không cần request-ID history vô hạn.
Caller không gia hạn deadline hoặc đổi operation ID như automatic retry khi mutation có kết quả chưa chắc chắn.
Caller phải resync trước; release/renewal chủ động sau đó là operation mới lên token hiện hữu đã biết và current context.
Restart vô hiệu envelope/token cũ bằng Power generation; không tự acquire/replay.

### 4.2 Bộ lỗi ngữ nghĩa ổn định

| Error | Ý nghĩa / quan sát |
|---|---|
| AUTH_DENIED | Caller thiếu owner/control capability bắt buộc; không mutation |
| INVALID_REQUEST | Sai type/range/required field hoặc content-bound envelope không nhất quán |
| CLOCK_DOMAIN_MISMATCH | Không diễn giải được deadline trong boot/clock domain đã chọn |
| STALE_CONTEXT | Power/input/epoch hoặc ordered gate context không hiện hành; cần resync |
| ADMISSION_EXPIRED | Operation chưa biết đã tới/quá immutable not_after |
| INPUT_NOT_AUTHORITATIVE | Nguồn/adapter/ignition quality chưa đủ để cấp acquire/renew |
| HOLD_BUDGET_UNAVAILABLE | Chưa có epoch hợp lệ hoặc shared wall-time cap đã hết |
| STOPPING | Đã quan sát stop gate từ chối acquire/renew |
| GATE_UNAVAILABLE | Chưa có authoritative RUNNING gate hiện hành |
| RESOURCE_EXHAUSTED | Chạm giới hạn hold/owner/result cache trước mutation |
| TOKEN_OWNER_MISMATCH | Caller đã xác thực không sở hữu token |
| TOKEN_EXPIRED / TOKEN_UNKNOWN | Không còn hold hiện hữu có hiệu lực; không phải grant mới thành công |

Lỗi kèm operation identity khi hợp lệ, generation/revision hiện tại và giải thích hữu hạn phục vụ recovery.
Đây là platform API errors, không phải UDS NRC. Transport timeout/disconnection phải phân biệt được với server business rejection.

## 5. Software requirements

“Shall” below denotes the proposed engineering contract, not user acceptance of every rule.

| ID | Requirement | Parent | Planned verification |
|---|---|---|---|
| SWE-PWR-001 | PowerMgr shall be the sole canonical writer for source and raw ignition, accepting input only from the authorized simulation path | SYS-PWR-001 | VPWR-01/15 |
| SWE-PWR-002 | Source shall retain harness-latched AVAILABLE/LOST only from the authenticated resync-selected producer generation and strictly increasing revisions; retired generations and duplicate/obsolete revisions shall have no effects; startup/disconnect shall expose current UNKNOWN, not infer LOST or AVAILABLE | SYS-PWR-001 | VPWR-01/04/05/10 |
| SWE-PWR-003 | Ignition shall implement the existing split quality model; invalid attributable input shall retain last-valid value/time and shall not be converted to OFF | SYS-PWR-001 | VPWR-02 |
| SWE-PWR-004 | Ignition shall become STALE at age >=3000 ms using monotonic reception time; newly produced valid equal-value samples with new revisions shall refresh age, whereas invalid/duplicate/obsolete samples shall not | SYS-PWR-001 | VPWR-02/03/04 |
| SWE-PWR-005 | Startup/Power or producer restart shall expose unavailable current ignition until new input; history shall not be restored as fresh | SYS-PWR-001/004 | VPWR-01/10 |
| SWE-PWR-006 | Read-only projections shall preserve input generation/origin last-valid reception context; IPC receipt shall not restart ignition age | SYS-PWR-001/002 | VPWR-03/04 |
| SWE-PWR-007 | Read shall return an atomic semantic snapshot with Power/input generation, revision and evaluation time; eligibility and listed reasons shall be consistent with that snapshot | SYS-PWR-002/005 | VPWR-04/13 |
| SWE-PWR-008 | Observation shall support authenticated current-generation resync, retain origin timestamps, detect stream interruption and discard retired-generation or duplicate/obsolete revision events; bounded latest-state delivery shall not let slow clients block ownership logic or create unbounded queues | SYS-PWR-002/007 | VPWR-04/10/16 |
| SWE-PWR-009 | A new parking epoch shall require observed same-generation last-valid active then valid OFF, and shall start at OFF reception; startup OFF alone shall not grant budget | SYS-PWR-003 | VPWR-06/10 |
| SWE-PWR-010 | The shared epoch budget shall expire at start+60 seconds wall time; OFF repeats, invalid/stale input, disconnect/reconnect, renew or reacquire shall not move its end | SYS-PWR-003 | VPWR-06/08 |
| SWE-PWR-011 | Power restart or producer-generation replacement shall invalidate prior epoch/tokens without restoring or issuing a replacement OFF budget; valid active then OFF is required again | SYS-PWR-003/004 | VPWR-10 |
| SWE-PWR-012 | Hold identity shall bind authenticated owner instance, work key, Power generation and epoch; one effective hold per owner/work key shall exist and another owner shall not alter it. Owner mutation tokens shall be distinct from public diagnostic hold identifiers | SYS-PWR-004 | VPWR-07/15 |
| SWE-PWR-013 | Acquire/renew shall require authoritative source AVAILABLE, connected adapter, OFF/FRESH/last-input VALID, authoritative RUNNING gate and remaining epoch budget; TTL shall be positive and <=15 seconds | SYS-PWR-003/004/005 | VPWR-05/07/12 |
| SWE-PWR-014 | Effective hold expiry shall be min(grant-or-renewal time+TTL, epoch end), with now>=expiry ineffective on read/decision/mutation, independently of timer callback latency | SYS-PWR-003 | VPWR-07/08 |
| SWE-PWR-015 | Renewal shall modify only an existing effective owned hold within the same epoch; neither repeated acquire nor an expired token shall silently become renewal/new acquire | SYS-PWR-003/004 | VPWR-07/08 |
| SWE-PWR-016 | Release shall remove an effective owned hold without extending life and without requiring source/ignition/gate eligibility; identity/envelope/current Power generation and cache checks remain mandatory. Expired/released/unknown outcomes shall distinguish absence from a grant; rejected release shall leave the original expiry unchanged | SYS-PWR-004 | VPWR-05/07/11/16 |
| SWE-PWR-017 | An owner crash/disconnect shall not extend a hold; safe observed disconnect may release it earlier, but the contract shall rely only on its existing <=15-second expiry, not immediate crash detection | SYS-PWR-004 | VPWR-09 |
| SWE-PWR-018 | Mutations shall first authenticate and validate current Power generation, clock domain and content-bound immutable envelope, then look up exact cached outcome, then apply the <=1-second deadline/current-state admission checks only to unknown operations; changed payload/deadline under the same ID shall be rejected | SYS-PWR-004 | VPWR-11/15 |
| SWE-PWR-019 | An exact retained retry shall return original outcome without new effects even after expiry, epoch closure or STOPPING/UNKNOWN gate, while separately reporting current token validity. Old Power generations shall always fail before cache lookup; historical success shall not imply a live grant | SYS-PWR-004 | VPWR-10/11/13 |
| SWE-PWR-020 | An unknown operation at/past its original not_after shall be rejected before effect, including after cache expiry; absent history shall not prove no prior execution. Clients shall resync rather than automatically replay with changed identity/deadline | SYS-PWR-004 | VPWR-11 |
| SWE-PWR-021 | Before mutation, PowerMgr shall reserve one of at most256 result slots, retain its outcome for120seconds, and reject new mutation when full without evicting an unexpired record | SYS-PWR-004/007 | VPWR-11/16 |
| SWE-PWR-022 | Power generation change shall invalidate all old tokens/envelopes; caller reconnect shall not implicitly restore or replay grants | SYS-PWR-004 | VPWR-10/11 |
| SWE-PWR-023 | idle_eligible shall be true only for source AVAILABLE, connected adapter, ignition OFF/FRESH/last-input VALID, known RUNNING gate and zero effective holds | SYS-PWR-005 | VPWR-05/07/12 |
| SWE-PWR-024 | UNKNOWN/disconnected/invalid/stale state shall block idle eligibility without rewriting ignition to OFF, declaring source LOST or forcing a Lifecycle operating-mode change | SYS-PWR-001/005 | VPWR-02/05/12 |
| SWE-PWR-025 | New acquire/renew shall be denied once STOPPING is observed; disconnect/generation replacement shall make gate UNKNOWN until authenticated resync. Retired-generation and duplicate/obsolete revisions shall not reopen admission. Stop is not globally atomic across processes; prior grants shall not delay stop or authorize later work, and exact cached replies shall follow SWE-PWR-019 | SYS-PWR-006 | VPWR-11/13 |
| SWE-PWR-026 | No hold or pending PowerMgr API shall extend Lifecycle's5-second software-stop budget; abrupt source-loss injection may end workloads without event/flush completion | SYS-PWR-006 | VPWR-13/14 |
| SWE-PWR-027 | Applied configuration shall have a visible revision; policy changes affecting active epochs/holds shall require an explicit apply/restart policy before enabled, with no silent budget reset | SYS-PWR-007 | VPWR-17 |
| SWE-PWR-028 | CLI-facing reads shall explain source/input quality, generations, epoch end, effective holds, eligibility blockers and typed rejection causes using public debug hold identifiers; aggregate views/logs shall expose neither credentials nor owner mutation tokens | SYS-PWR-007 | VPWR-01/12/15 |
| SWE-PWR-029 | PowerMgr shall limit effective holds to32 globally and8 per owner, cache to256 results and all delivery/log state to declared finite budgets; admission overflow shall have no partial grant | SYS-PWR-007 | VPWR-16 |
| SWE-PWR-030 | Missing/stale input shall be observable business quality, not automatically process failure; health/readiness shall remain distinguishable from source/ignition status | SYS-PWR-001/007 | VPWR-01/05 |
| SWE-PWR-031 | Local read capability shall not require a live input sample or reachable Lifecycle/app service; unknown dependencies shall be represented in state, while readiness faults identify missing implementation resources | SYS-PWR-002/007 | VPWR-01/05 |
| SWE-PWR-032 | PWR-SIM-1 shall expose eligibility only; actual sleep/wake, voltage/battery policy, MCU board-power control and exact binding/thread/class design shall remain gated/deferred rather than implied by this SRS | SYS-PWR-008 | VPWR-14/17 |

## 6. Selected profile and decision details

| Parameter | PWR-SIM-1 value / authority |
|---|---|
| Ignition stale boundary | 3000 ms from existing signal catalog; comparison is >= |
| Shared parking epoch / per-grant TTL | 60000 ms / positive requested TTL <=15000 ms; proposed learning defaults |
| Hold capacity | 32 globally,8 per authenticated owner; owner-instance tracking must be bounded within implementation resource review |
| Mutation admission / result retention | Unknown-operation not_after within1000 ms;256 cached outcomes retained120000 ms |
| Supply | Explicit harness-latched input, no heartbeat, no voltage range |
| Software stop | Existing Lifecycle system deadline5000 ms; not a new PowerMgr grace extension |
| Performance/resource fields still open | PowerMgr API latency, notification latency, observer/record/log byte limits, RSS/CPU allocation: PP-004; not invented Pass criteria |

Global expiry restricts the time a hold can veto idle, not the duration of UNKNOWN quality or the time until the system actually sleeps.
Quality loss does not renew any hold. A still-live hold continues toward its original deadline; acquire/renew remain denied until required authority recovers.
At valid active ignition, its old parking hold is no longer meaningful and is invalidated; mode handling remains Lifecycle's responsibility.
Input producer restart differs from a same-generation connection gap and must be detectable, not inferred from a socket descriptor number.

Snapshot clients may use a reevaluation hint based on ignition freshness, earliest hold expiry and epoch end.
That hint is not a sleep permit or a promise of stability: new input/hold/gate changes can invalidate a prior revision earlier.
No actual action is authorized by a saved `idle_eligible=true` result. A future execution protocol needs its own admission/commit review under PP-005.

## 7. Planned verification scenarios

All cases below are **NOT RUN**. Use controlled clocks/adapters for component tests and distinct Ubuntu processes for IPC/restart integration.
Normal ignition fixtures must continue valid samples at the catalog cadence when testing15/60-second hold boundaries; otherwise the3-second stale rule correctly blocks idle first.

| Case | Setup / action | Expected evidence |
|---|---|---|
| VPWR-01 | Start with no input; read; inject source AVAILABLE and ignition ON then OFF | Initial source UNKNOWN/value null/UNAVAILABLE/NONE; reads work; source and ignition remain independent; mode not written by PowerMgr |
| VPWR-02 | Valid OFF, then attributable invalid ignition; compare before/at3000ms; recover with valid OFF | Last good value/time unchanged, last-input INVALID blocks idle immediately; STALE at boundary; recovery refreshes quality without resetting epoch |
| VPWR-03 | Repeat equal valid values; stop input; change UTC both ways; project through delayed Vehicle Data | Age follows origin monotonic valid reception; no age reset at projection; UTC never moves deadlines |
| VPWR-04 | Subscribe/reconnect while input/hold changes; queue retired-generation and duplicate/out-of-order revision events; repeat an equal-value sample with a new revision; slow one reader | Authenticated resync selects current generation, origin age preserved; retired/obsolete events have no effect and do not refresh freshness; genuinely new sample can refresh it; no mixed snapshot or unbounded history/owner blockage |
| VPWR-05 | Disconnect input adapter while last source AVAILABLE; lose Lifecycle gate; try release with valid owner/envelope/cache; reconnect same producer; separately latch LOST | Disconnect gives current UNKNOWN, not LOST; idle/acquire/renew blocked; release remains allowed without source/gate eligibility; explicit LOST distinct; authority restored only through valid resync |
| VPWR-06 | Startup OFF; then valid ON, input gap, valid OFF; repeated OFF and disconnect/reconnect | Startup has zero hold budget; observed active->OFF establishes one epoch at OFF reception; later repeats/gaps do not replenish it |
| VPWR-07 | At epoch start acquire15s; duplicate acquire; release; acquire with requested0/>15s; renew near expiry | At most one effective owner/work hold; duplicate acquire no extension; expiry clamped; invalid TTL rejected; release has no new grant |
| VPWR-08 | Maintain fresh OFF; renew/reacquire across15s and just before/at/after60s epoch end | Wall-time cap immutable; now>=expiry ends effect even if callback delayed; no post-cap grant; expiry alone does not command sleep |
| VPWR-09 | Kill a holding owner and omit disconnect notification | No automatic extension; resource becomes ineffective by its existing<=15s expiry, without a false immediate-crash-detection promise |
| VPWR-10 | Restart PowerMgr or input producer during OFF; replay old token and queued old-generation active/OFF; try acquire; then current-generation valid active->OFF | Old Power token/envelope rejected before cache lookup; retired input cannot alter state/open epoch; no recovered budget/hold; initial OFF cannot grant; legitimate new transition can open a new epoch |
| VPWR-11 | Lose grant reply; exact retry after token expiry, active ignition closes epoch, STOPPING and gate outage; retry after120s and Power restart; alter deadline keeping ID; intentional release with unavailable source/gate | One original effect; retained historical result returned with current ineffective token despite old epoch/gate; old Power generation always rejected; absent expired record is uncertainty, not proof of no send; deadline/content checks reject replay; valid new release does not reacquire |
| VPWR-12 | Independently remove each eligibility precondition; expire all holds with quality still bad | Precise blockers; invalid/stale never inferred OFF/LOST;60s cap does not force eligibility when authority remains missing |
| VPWR-13 | Race acquire with Lifecycle STOPPING; delay gate IPC; disconnect/replace gate generation; send queued retired-generation RUNNING and duplicate/lower current revisions; exact-retry retained pre-stop grant | Pre-observation grant cannot delay stop; new admission denied after STOPPING or while UNKNOWN; authenticated resync required; old events cannot reopen admission; exact retry returns historical outcome without new effects; total Lifecycle deadline unchanged |
| VPWR-14 | Source LOST harness action kills workloads before notification/flush; restore model and restart | No final-event/durable-write guarantee; restart starts current signals unavailable; host BBB remains powered and no real suspend/reboot occurs |
| VPWR-15 | Unauthorized input setter; other owner token; forged generation/clock/content binding; compare owner-authorized reply with aggregate CLI/ListHolds/log output | Typed rejection before effects; only owner API may return own opaque token; aggregate views use non-authorizing debug hold_id with no mutation token/credential; no invented UDS NRC |
| VPWR-16 | Fill32global/8owner holds; fill256unexpired result records; attempt new acquire/renew/release while cache full, including source/gate outage; slow observers/log sink | Admission rejection without partial mutation/early cache eviction; rejected release does not extend hold, which still expires by prior deadline; exact retained retries need no new slot; byte/performance budgets remain a gate |
| VPWR-17 | Inspect profile/apply plan and proposed future sleep integration | Profile/user review outstanding; active-policy change cannot silently reset budget; no class/thread/binding or hardware capability inferred from document existence |

## 8. Traceability and remaining gates

| System parent | Software allocation |
|---|---|
| SYS-PWR-001 | SWE-PWR-001..006,024,030: canonical quality and source distinction |
| SYS-PWR-002 | SWE-PWR-006..008,031: snapshot/resync and independent observation |
| SYS-PWR-003 | SWE-PWR-009..015: epoch/TTL and immutable shared limit |
| SYS-PWR-004 | SWE-PWR-011..022: identity, token ownership and bounded retry/restart |
| SYS-PWR-005 | SWE-PWR-007,013,023,024: advisory eligibility and explicit blockers |
| SYS-PWR-006 | SWE-PWR-025,026: observed stop gate and abrupt loss |
| SYS-PWR-007 | SWE-PWR-008,021,027..031: configuration, explanation and resource gates |
| SYS-PWR-008 | SWE-PWR-032: future scope and design gates |

| Open point | Owner / resolution gate |
|---|---|
| PP-001 | User + simulated Customer: review proposed hold/epoch recovery policy,60s/15s/capacity defaults; no user approval inferred from agent agreement |
| PP-002 | Specified as proposed semantics in [Lifecycle–Power contract v1](lifecycle-power-contract.md): authority, fields, generation/revision/UNKNOWN/resync and nonblocking stop. Not user baseline or runtime verified; authentication/binding remain PP-003 and Lifecycle LP-002/003, timing clarification LP-001 must be reviewed before integration |
| PP-003 | Architect + Developer, SWE.2: IPC/identity authentication, canonical content-bound envelope, clock-domain encoding, bounded owner/token history and retry representation |
| PP-004 | Developer + platform: Ubuntu/kernel inventory, finite byte/observer/log budgets, API/event latency and RSS/CPU allocation, measured verification; product tests NOT RUN |
| PP-005 | Future system change: physical sleep/wake, battery/voltage, board-power/MCU scope and action commit/recovery protocol; re-review OFF-after-restart tradeoff before any actual action |

Document review checks traceability, internal consistency and observable scenario coverage only.
Successful Markdown/PlantUML inspection is not evidence that runtime races, resource budgets, BBB behavior or automotive-standard compliance have passed.
