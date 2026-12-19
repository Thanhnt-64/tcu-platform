# Đặc tả yêu cầu phần mềm — PowerMgr

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

## Vai trò của tài liệu

PowerMgr giữ trạng thái nguồn và ignition chuẩn, đồng thời đánh giá khi nào hệ thống đủ điều kiện idle. Nó cấp các hold có thời hạn để công việc được phép giữ hoạt động trong parking epoch.

Harness tạo input nguồn/ignition; Power xác nhận quality và hold; Lifecycle quyết định mode/stop; supervisor thực thi dừng process. Bản này chưa điều khiển nguồn BBB thật.

**Thuật ngữ cần biết.**

- **Fresh/stale:** mẫu hợp lệ còn trong ngưỡng tuổi / đã quá tuổi; khác input lần cuối valid/invalid.
- **Parking epoch:** khoảng budget bắt đầu từ chuyển active sang OFF được quan sát hợp lệ.
- **Hold/TTL:** quyền tạm chặn idle / thời gian quyền còn hiệu lực.
- **Gate/generation:** quyền nhận công việc mới theo Lifecycle / mã thế hệ ngăn dùng lại trạng thái của lần chạy cũ.

*Biên tập cách trình bày ngày 2026-12-06. Đọc [quy ước trình bày spec](reading-guide.md); các ID, giới hạn và trạng thái Proposed/deferred vẫn giữ phạm vi đã ghi.*

**Document:** SRS-PWR-001. **Version:** 0.1 engineering draft. **Ngày:** 2026-11-22, Asia/Saigon.
**Profile:** PWR-SIM-1. **Owner/process:** PowerMgr / `power-service`.
**Review:** Customer/Software Architect/Developer là ba agent đóng vai; đồng thuận của họ không phải user acceptance hay automotive assessment độc lập.
**Implementation:** đã có [engineering service/build/demo](../../sourceCode/core-services.md), [SWE.2](../swe2/core-services-architecture.md), [SWE.3](../swe3/core-services-detailed-design.md) và [executed verification/trace](../verification/core-services-verification.md). Các planned cases ở dưới giữ nguyên như đầu vào; chúng không tự thành PASS. Config/Lifecycle/Health runtime và Ubuntu/BBB acceptance còn mở. Chưa baseline toàn hệ thống hoặc tuyên bố ISO/AUTOSAR compatibility.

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
Generation là identity, không có thứ tự số hoặc từ điển. Native-session resync chọn một active producer generation và một active Lifecycle gate generation; event thông thường không được tự thay lựa chọn này.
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
| AcquireHold | Owner native session, work key, TTL và immutable operation envelope; một hold/owner/work key; không phát sinh hardware action |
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
Canonical encoding, native caller-session mapping và content-binding mechanism là gate PP-003.
Thứ tự xử lý bắt buộc: (1) xác định native owner session, kiểm tra current Power generation, clock domain và content-bound envelope; (2) tìm exact cached operation; (3) chỉ khi operation chưa biết mới xét admission hiện tại.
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
| TOKEN_OWNER_MISMATCH | Caller session không sở hữu token |
| TOKEN_EXPIRED / TOKEN_UNKNOWN | Không còn hold hiện hữu có hiệu lực; không phải grant mới thành công |

Lỗi kèm operation identity khi hợp lệ, generation/revision hiện tại và giải thích hữu hạn phục vụ recovery.
Đây là platform API errors, không phải UDS NRC. Transport timeout/disconnection phải phân biệt được với server business rejection.

## 5. Software requirements

“Shall” below denotes the proposed engineering contract, not user acceptance of every rule.


<a id="swe-pwr-001"></a>
### SWE-PWR-001 — Giữ một nguồn chuẩn cho nguồn điện và ignition

**Mục đích nghiệp vụ.** Tránh các service tự diễn giải tín hiệu nguồn theo các cách khác nhau.

**Yêu cầu chính xác.**

- PowerMgr là sole canonical writer cho source và raw ignition.

**Giới hạn và xử lý lỗi.**

- Chỉ nhận input từ authorized simulation path.


<a id="swe-pwr-002"></a>
### SWE-PWR-002 — Xác nhận source theo đúng thế hệ producer

**Mục đích nghiệp vụ.** Tránh dữ liệu cũ làm hệ thống hiểu nhầm nguồn AVAILABLE hoặc LOST.

**Yêu cầu chính xác.**

- Source phải giữ harness-latched AVAILABLE/LOST chỉ từ producer generation được native-session resync chọn và revisions tăng.
- Retired generations và duplicate/obsolete revisions không gây effect.
- Startup/disconnect phải current UNKNOWN, không suy LOST hoặc AVAILABLE.


<a id="swe-pwr-003"></a>
### SWE-PWR-003 — Giữ giá trị ignition hợp lệ cuối

**Mục đích nghiệp vụ.** Tránh input lỗi bị hiểu là xe đã tắt ignition.

**Yêu cầu chính xác.**

- Ignition phải dùng split quality model hiện có.
- Invalid attributable input giữ last-valid value/time và không đổi thành OFF.


<a id="swe-pwr-004"></a>
### SWE-PWR-004 — Tính ignition stale theo mẫu hợp lệ

**Mục đích nghiệp vụ.** Ngăn dữ liệu trùng hoặc lỗi làm tín hiệu trông mới hơn.

**Yêu cầu chính xác.**

- Ignition thành STALE khi age >=3000 ms theo monotonic reception time.
- Valid equal-value sample mới có revision mới phải refresh age.
- invalid/duplicate/obsolete sample không được refresh.


<a id="swe-pwr-005"></a>
### SWE-PWR-005 — Khởi động lại với ignition chưa xác nhận

**Mục đích nghiệp vụ.** Tránh lịch sử cũ được dùng như input hiện tại.

**Yêu cầu chính xác.**

- Startup, Power restart hoặc producer restart phải current ignition unavailable tới input mới.

**Giới hạn và xử lý lỗi.**

- Không khôi phục history thành fresh.


<a id="swe-pwr-006"></a>
### SWE-PWR-006 — Giữ tuổi tín hiệu khi chuyển qua IPC

**Mục đích nghiệp vụ.** Giúp các service đọc ignition có cùng mốc nguồn.

**Yêu cầu chính xác.**

- Read-only projection phải giữ input generation và origin last-valid reception context.
- IPC receipt không được tính lại tuổi ignition từ đầu.


<a id="swe-pwr-007"></a>
### SWE-PWR-007 — Đọc một trạng thái nhất quán

**Mục đích nghiệp vụ.** Giúp quyết định idle và các lý do đi cùng phản ánh cùng một thời điểm.

**Yêu cầu chính xác.**

- Read phải trả atomic semantic snapshot với Power/input generation, revision và evaluation time.
- Eligibility và reasons được liệt kê phải nhất quán với snapshot đó.


<a id="swe-pwr-008"></a>
### SWE-PWR-008 — Theo dõi latest state có đồng bộ lại

**Mục đích nghiệp vụ.** Giúp consumer cập nhật đúng sau gián đoạn mà không chặn PowerMgr.

**Yêu cầu chính xác.**

- Observation phải native current-generation resync, giữ origin timestamps, nhận biết stream interruption và bỏ retired-generation/duplicate/obsolete events.
- Latest-state delivery phải hữu hạn.
- client chậm không chặn ownership logic hoặc tạo queue vô hạn.


<a id="swe-pwr-009"></a>
### SWE-PWR-009 — Chỉ cấp parking budget sau chuyển active sang OFF

**Mục đích nghiệp vụ.** Tránh startup đang OFF tự tạo quyền kéo dài hoạt động.

**Yêu cầu chính xác.**

- Parking epoch mới cần observed same-generation last-valid active rồi valid OFF, bắt đầu tại OFF reception.
- Startup OFF riêng lẻ không cấp budget.


<a id="swe-pwr-010"></a>
### SWE-PWR-010 — Giữ hạn cuối parking epoch cố định

**Mục đích nghiệp vụ.** Ngăn các thao tác hold kéo dài tổng thời gian được phép.

**Yêu cầu chính xác.**

- Shared epoch budget kết thúc tại start+60 seconds wall time, tức thời gian trôi từ start.
- OFF repeats, invalid/stale input, disconnect/reconnect, renew hoặc reacquire không được dịch epoch end.


<a id="swe-pwr-011"></a>
### SWE-PWR-011 — Vô hiệu parking budget sau thay thế thế hệ

**Mục đích nghiệp vụ.** Tránh restart làm cấp lại budget OFF đã dùng.

**Yêu cầu chính xác.**

- Power restart hoặc producer-generation replacement phải invalidate prior epoch/tokens.
- phải quan sát valid active rồi OFF một lần nữa.

**Giới hạn và xử lý lỗi.**

- Không restore hay cấp replacement OFF budget.


<a id="swe-pwr-012"></a>
### SWE-PWR-012 — Gắn hold với đúng owner và công việc

**Mục đích nghiệp vụ.** Ngăn service khác đổi hold hoặc sử dụng ID công khai như quyền thao tác.

**Yêu cầu chính xác.**

- Hold identity phải liên kết native owner session, work key, Power generation và epoch.
- Mỗi owner/work key chỉ một effective hold.
- owner khác không được đổi.
- Owner mutation token phải khác public diagnostic hold identifier.


<a id="swe-pwr-013"></a>
### SWE-PWR-013 — Chỉ nhận hold khi đủ điều kiện hoạt động

**Mục đích nghiệp vụ.** Giữ quyền kéo dài hoạt động trong phạm vi nguồn và ignition đã xác nhận.

**Yêu cầu chính xác.**

- Acquire/renew cần authoritative source AVAILABLE, connected adapter, OFF/FRESH/last-input VALID, authoritative RUNNING gate và epoch budget còn lại.
- TTL phải dương và <=15 seconds.


<a id="swe-pwr-014"></a>
### SWE-PWR-014 — Chặn hold theo cả TTL và epoch

**Mục đích nghiệp vụ.** Giữ hạn hết hiệu lực đúng dù timer callback xử lý chậm.

**Yêu cầu chính xác.**

- Effective expiry là min(grant-or-renewal time+TTL, epoch end).

**Giới hạn và xử lý lỗi.**

- Khi now>=expiry, hold mất hiệu lực trên read/decision/mutation, độc lập độ trễ timer callback.


<a id="swe-pwr-015"></a>
### SWE-PWR-015 — Gia hạn đúng hold còn hiệu lực

**Mục đích nghiệp vụ.** Tránh thao tác lặp âm thầm tạo hoặc gia hạn quyền mới.

**Yêu cầu chính xác.**

- Renewal chỉ đổi existing effective owned hold trong cùng epoch.
- Repeated acquire hoặc expired token không tự thành renewal/new acquire.


<a id="swe-pwr-016"></a>
### SWE-PWR-016 — Cho phép release mà không cần ignition còn hợp lệ

**Mục đích nghiệp vụ.** Giúp owner trả quyền đang giữ kể cả khi điều kiện nguồn đã đổi.

**Yêu cầu chính xác.**

- Release xóa effective owned hold, không kéo dài lifetime và không cần source/ignition/gate eligibility.
- Vẫn kiểm tra identity/envelope/current Power generation và cache.
- Expired/released/unknown phải phân biệt absence với grant.
- release bị reject giữ original expiry.


<a id="swe-pwr-017"></a>
### SWE-PWR-017 — Giữ hold hữu hạn khi owner mất kết nối

**Mục đích nghiệp vụ.** Tránh phụ thuộc vào phát hiện crash tức thời để bảo vệ budget.

**Yêu cầu chính xác.**

- Owner crash/disconnect không kéo dài hold.
- Disconnect quan sát an toàn có thể release sớm.
- contract chỉ dựa existing expiry <=15 seconds, không dựa immediate crash detection.


<a id="swe-pwr-018"></a>
### SWE-PWR-018 — Kiểm tra identity trước khi nhận thao tác hold

**Mục đích nghiệp vụ.** Ngăn request cũ hoặc đổi nội dung vượt các điều kiện admission.

**Yêu cầu chính xác.**

- Mutation phải lấy owner từ native session và validate current Power generation, clock domain cùng content-bound immutable envelope trước.
- sau đó lookup exact cached outcome.
- Cùng ID mà đổi payload/deadline phải reject.

**Giới hạn và xử lý lỗi.**

- Chỉ unknown operation mới kiểm tra deadline <=1-second và current-state admission.


<a id="swe-pwr-019"></a>
### SWE-PWR-019 — Trả lịch sử retry riêng với hiệu lực hiện tại

**Mục đích nghiệp vụ.** Tránh historical success bị hiểu là token vẫn còn dùng được.

**Yêu cầu chính xác.**

- Exact retained retry trả original outcome không effect mới, kể cả sau expiry, epoch closure hoặc STOPPING/UNKNOWN gate.
- đồng thời báo current token validity riêng.
- Old Power generations luôn fail trước cache lookup.
- Historical success không chứng minh live grant.


<a id="swe-pwr-020"></a>
### SWE-PWR-020 — Không nhận request hold đã hết hạn

**Mục đích nghiệp vụ.** Tránh lịch sử hết hạn dẫn tới thực hiện lại thao tác cũ.

**Yêu cầu chính xác.**

- Unknown operation tại/quá original not_after phải reject trước effect, kể cả cache đã expire.
- client phải resync thay vì tự replay với identity/deadline mới.

**Giới hạn và xử lý lỗi.**

- Không có history chưa chứng minh chưa từng execute.


<a id="swe-pwr-021"></a>
### SWE-PWR-021 — Giữ chỗ kết quả trước khi thay hold

**Mục đích nghiệp vụ.** Cho phép trả lại kết quả retry mà không xóa lịch sử còn hiệu lực.

**Yêu cầu chính xác.**

- Trước mutation, PowerMgr phải reserve một trong tối đa 256 result slots, giữ outcome120 seconds.

**Giới hạn và xử lý lỗi.**

- Khi đầy phải reject mutation mới, không evict unexpired record.


<a id="swe-pwr-022"></a>
### SWE-PWR-022 — Không phục hồi quyền hold qua reconnect

**Mục đích nghiệp vụ.** Tránh quyền của thế hệ trước tự sống lại.

**Yêu cầu chính xác.**

- Power generation change phải invalidate mọi old tokens/envelopes.
- Caller reconnect không tự restore hoặc replay grants.


<a id="swe-pwr-023"></a>
### SWE-PWR-023 — Công bố điều kiện đủ để idle

**Mục đích nghiệp vụ.** Giúp Lifecycle quyết định từ tín hiệu và hold hiện tại.

**Yêu cầu chính xác.**

- idle_eligible chỉ true khi source AVAILABLE, adapter connected, ignition OFF/FRESH/last-input VALID, RUNNING gate đã xác nhận và không effective hold.


<a id="swe-pwr-024"></a>
### SWE-PWR-024 — Chặn idle khi trạng thái chưa đáng tin

**Mục đích nghiệp vụ.** Tránh dùng input chưa rõ để đưa hệ thống sang trạng thái khác.

**Yêu cầu chính xác.**

- UNKNOWN/disconnected/invalid/stale phải chặn idle eligibility.

**Giới hạn và xử lý lỗi.**

- Không viết lại ignition thành OFF, tuyên bố source LOST hoặc ép Lifecycle operating-mode change.


<a id="swe-pwr-025"></a>
### SWE-PWR-025 — Chặn hold mới khi đã quan sát stop

**Mục đích nghiệp vụ.** Giữ lệnh dừng không bị các quyền hold cũ mở lại.

**Yêu cầu chính xác.**

- Khi thấy STOPPING phải từ chối acquire/renew mới.
- Disconnect/generation replacement làm gate UNKNOWN tới native-session resync.
- retired/duplicate/obsolete revisions không mở admission.
- Stop không globally atomic giữa process.
- prior grants không trì hoãn stop hoặc cấp quyền làm việc sau stop.
- Exact cached reply theo SWE-PWR-019.


<a id="swe-pwr-026"></a>
### SWE-PWR-026 — Giữ deadline dừng độc lập Power hold

**Mục đích nghiệp vụ.** Tránh một API hoặc hold kéo dài thời gian dừng hệ thống.

**Yêu cầu chính xác.**

- Không hold hoặc pending PowerMgr API nào được kéo dài Lifecycle software-stop budget5 seconds.
- Abrupt source-loss injection có thể kết thúc workload trước event/flush completion.


<a id="swe-pwr-027"></a>
### SWE-PWR-027 — Theo dõi phiên bản cấu hình đang áp dụng

**Mục đích nghiệp vụ.** Tránh cấu hình mới âm thầm cấp lại budget đang chạy.

**Yêu cầu chính xác.**

- Applied configuration phải có visible revision.
- Trước khi bật policy change ảnh hưởng active epoch/hold phải có explicit apply/restart policy.
- không silent budget reset.


<a id="swe-pwr-028"></a>
### SWE-PWR-028 — Giải thích điều kiện hoạt động cho CLI

**Mục đích nghiệp vụ.** Cho người dùng biết vì sao hold hoặc idle bị chặn mà không lộ token.

**Yêu cầu chính xác.**

- Read cho CLI phải nêu source/input quality, generations, epoch end, effective holds, eligibility blockers và typed rejection causes bằng public debug hold IDs.
- Aggregate views/logs không expose credential hoặc owner mutation token.


<a id="swe-pwr-029"></a>
### SWE-PWR-029 — Giới hạn hold và trạng thái phụ trợ

**Mục đích nghiệp vụ.** Ngăn overload tạo grant một phần hoặc bộ nhớ tăng vô hạn.

**Yêu cầu chính xác.**

- PowerMgr có tối đa 32 effective holds toàn hệ thống và8 mỗi owner.
- cache tối đa 256 results.
- Delivery/log state phải theo finite budgets.
- Admission overflow không được partial grant.


<a id="swe-pwr-030"></a>
### SWE-PWR-030 — Phân biệt input lỗi và process lỗi

**Mục đích nghiệp vụ.** Giúp Health đánh giá service mà vẫn thấy chất lượng tín hiệu.

**Yêu cầu chính xác.**

- Missing/stale input phải là business quality quan sát được, không tự thành process failure.
- Health/readiness phải riêng source/ignition status.


<a id="swe-pwr-031"></a>
### SWE-PWR-031 — Giữ API đọc hoạt động khi thiếu dependency

**Mục đích nghiệp vụ.** Cho phép điều tra lỗi ngay cả khi chưa có tín hiệu nguồn.

**Yêu cầu chính xác.**

- Local read không đòi live input sample hoặc Lifecycle/app có thể kết nối.
- Dependency chưa rõ phải thể hiện trong state.
- readiness fault chỉ rõ implementation resource thiếu.


<a id="swe-pwr-032"></a>
### SWE-PWR-032 — Giới hạn bản đầu ở đánh giá eligibility

**Mục đích nghiệp vụ.** Tránh việc có PowerMgr đồng nghĩa đã điều khiển nguồn thật.

**Yêu cầu chính xác.**

- PWR-SIM-1 chỉ công bố eligibility.
- Actual sleep/wake, voltage/battery policy, MCU board-power control và exact binding/thread/class design còn gated/deferred, không được suy ra từ SRS này.


<details>
<summary>Truy vết nguồn yêu cầu và hồ sơ kiểm chứng hiện có</summary>

| Mã yêu cầu | Parent | Planned verification |
|---|---|---|
| [SWE-PWR-001](#swe-pwr-001) | SYS-PWR-001 | VPWR-01/15 |
| [SWE-PWR-002](#swe-pwr-002) | SYS-PWR-001 | VPWR-01/04/05/10 |
| [SWE-PWR-003](#swe-pwr-003) | SYS-PWR-001 | VPWR-02 |
| [SWE-PWR-004](#swe-pwr-004) | SYS-PWR-001 | VPWR-02/03/04 |
| [SWE-PWR-005](#swe-pwr-005) | SYS-PWR-001/004 | VPWR-01/10 |
| [SWE-PWR-006](#swe-pwr-006) | SYS-PWR-001/002 | VPWR-03/04 |
| [SWE-PWR-007](#swe-pwr-007) | SYS-PWR-002/005 | VPWR-04/13 |
| [SWE-PWR-008](#swe-pwr-008) | SYS-PWR-002/007 | VPWR-04/10/16 |
| [SWE-PWR-009](#swe-pwr-009) | SYS-PWR-003 | VPWR-06/10 |
| [SWE-PWR-010](#swe-pwr-010) | SYS-PWR-003 | VPWR-06/08 |
| [SWE-PWR-011](#swe-pwr-011) | SYS-PWR-003/004 | VPWR-10 |
| [SWE-PWR-012](#swe-pwr-012) | SYS-PWR-004 | VPWR-07/15 |
| [SWE-PWR-013](#swe-pwr-013) | SYS-PWR-003/004/005 | VPWR-05/07/12 |
| [SWE-PWR-014](#swe-pwr-014) | SYS-PWR-003 | VPWR-07/08 |
| [SWE-PWR-015](#swe-pwr-015) | SYS-PWR-003/004 | VPWR-07/08 |
| [SWE-PWR-016](#swe-pwr-016) | SYS-PWR-004 | VPWR-05/07/11/16 |
| [SWE-PWR-017](#swe-pwr-017) | SYS-PWR-004 | VPWR-09 |
| [SWE-PWR-018](#swe-pwr-018) | SYS-PWR-004 | VPWR-11/15 |
| [SWE-PWR-019](#swe-pwr-019) | SYS-PWR-004 | VPWR-10/11/13 |
| [SWE-PWR-020](#swe-pwr-020) | SYS-PWR-004 | VPWR-11 |
| [SWE-PWR-021](#swe-pwr-021) | SYS-PWR-004/007 | VPWR-11/16 |
| [SWE-PWR-022](#swe-pwr-022) | SYS-PWR-004 | VPWR-10/11 |
| [SWE-PWR-023](#swe-pwr-023) | SYS-PWR-005 | VPWR-05/07/12 |
| [SWE-PWR-024](#swe-pwr-024) | SYS-PWR-001/005 | VPWR-02/05/12 |
| [SWE-PWR-025](#swe-pwr-025) | SYS-PWR-006 | VPWR-11/13 |
| [SWE-PWR-026](#swe-pwr-026) | SYS-PWR-006 | VPWR-13/14 |
| [SWE-PWR-027](#swe-pwr-027) | SYS-PWR-007 | VPWR-17 |
| [SWE-PWR-028](#swe-pwr-028) | SYS-PWR-007 | VPWR-01/12/15 |
| [SWE-PWR-029](#swe-pwr-029) | SYS-PWR-007 | VPWR-16 |
| [SWE-PWR-030](#swe-pwr-030) | SYS-PWR-001/007 | VPWR-01/05 |
| [SWE-PWR-031](#swe-pwr-031) | SYS-PWR-002/007 | VPWR-01/05 |
| [SWE-PWR-032](#swe-pwr-032) | SYS-PWR-008 | VPWR-14/17 |

</details>


## 6. Selected profile and decision details

| Parameter | PWR-SIM-1 value / authority |
|---|---|
| Ignition stale boundary | 3000 ms from existing signal catalog; comparison is >= |
| Shared parking epoch / per-grant TTL | 60000 ms / positive requested TTL <=15000 ms; proposed learning defaults |
| Hold capacity | 32 globally,8 per native owner session; owner-instance tracking must be bounded within implementation resource review |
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

Các VPWR cases dưới là full planned acceptance catalog tại thời điểm authoring. [Current verification](../verification/core-services-verification.md) ghi selected assertions đã chạy ở units/nativeIPC, không tự PASS toànVPWR case. Use controlled clocks/adapters for component tests và distinct target processes cho IPC/restart acceptance; UbuntuBBB/timing/resource/full-loss campaigns còn pending.
Normal ignition fixtures must continue valid samples at the catalog cadence when testing15/60-second hold boundaries; otherwise the3-second stale rule correctly blocks idle first.

| Case | Setup / action | Expected evidence |
|---|---|---|
| VPWR-01 | Start with no input; read; inject source AVAILABLE and ignition ON then OFF | Initial source UNKNOWN/value null/UNAVAILABLE/NONE; reads work; source and ignition remain independent; mode not written by PowerMgr |
| VPWR-02 | Valid OFF, then attributable invalid ignition; compare before/at3000ms; recover with valid OFF | Last good value/time unchanged, last-input INVALID blocks idle immediately; STALE at boundary; recovery refreshes quality without resetting epoch |
| VPWR-03 | Repeat equal valid values; stop input; change UTC both ways; project through delayed Vehicle Data | Age follows origin monotonic valid reception; no age reset at projection; UTC never moves deadlines |
| VPWR-04 | Subscribe/reconnect while input/hold changes; queue retired-generation and duplicate/out-of-order revision events; repeat an equal-value sample with a new revision; slow one reader | Native-session resync selects current generation, origin age preserved; retired/obsolete events have no effect and do not refresh freshness; genuinely new sample can refresh it; no mixed snapshot or unbounded history/owner blockage |
| VPWR-05 | Disconnect input adapter while last source AVAILABLE; lose Lifecycle gate; try release with valid owner/envelope/cache; reconnect same producer; separately latch LOST | Disconnect gives current UNKNOWN, not LOST; idle/acquire/renew blocked; release remains allowed without source/gate eligibility; explicit LOST distinct; authority restored only through valid resync |
| VPWR-06 | Startup OFF; then valid ON, input gap, valid OFF; repeated OFF and disconnect/reconnect | Startup has zero hold budget; observed active->OFF establishes one epoch at OFF reception; later repeats/gaps do not replenish it |
| VPWR-07 | At epoch start acquire15s; duplicate acquire; release; acquire with requested0/>15s; renew near expiry | At most one effective owner/work hold; duplicate acquire no extension; expiry clamped; invalid TTL rejected; release has no new grant |
| VPWR-08 | Maintain fresh OFF; renew/reacquire across15s and just before/at/after60s epoch end | Wall-time cap immutable; now>=expiry ends effect even if callback delayed; no post-cap grant; expiry alone does not command sleep |
| VPWR-09 | Kill a holding owner and omit disconnect notification | No automatic extension; resource becomes ineffective by its existing<=15s expiry, without a false immediate-crash-detection promise |
| VPWR-10 | Restart PowerMgr or input producer during OFF; replay old token and queued old-generation active/OFF; try acquire; then current-generation valid active->OFF | Old Power token/envelope rejected before cache lookup; retired input cannot alter state/open epoch; no recovered budget/hold; initial OFF cannot grant; legitimate new transition can open a new epoch |
| VPWR-11 | Lose grant reply; exact retry after token expiry, active ignition closes epoch, STOPPING and gate outage; retry after120s and Power restart; alter deadline keeping ID; intentional release with unavailable source/gate | One original effect; retained historical result returned with current ineffective token despite old epoch/gate; old Power generation always rejected; absent expired record is uncertainty, not proof of no send; deadline/content checks reject replay; valid new release does not reacquire |
| VPWR-12 | Independently remove each eligibility precondition; expire all holds with quality still bad | Precise blockers; invalid/stale never inferred OFF/LOST;60s cap does not force eligibility when authority remains missing |
| VPWR-13 | Race acquire with Lifecycle STOPPING; delay gate IPC; disconnect/replace gate generation; send queued retired-generation RUNNING and duplicate/lower current revisions; exact-retry retained pre-stop grant | Pre-observation grant cannot delay stop; new admission denied after STOPPING or while UNKNOWN; native-session resync required; old events cannot reopen admission; exact retry returns historical outcome without new effects; total Lifecycle deadline unchanged |
| VPWR-14 | Source LOST harness action kills workloads before notification/flush; restore model and restart | No final-event/durable-write guarantee; restart starts current signals unavailable; host BBB remains powered and no real suspend/reboot occurs |
| VPWR-15 | Credential-free input setter; other owner token; invalid generation/clock/content binding; compare owner-authorized reply with aggregate CLI/ListHolds/log output | Setter accepted; invalid/foreign-owner request rejected before effects; only owner API may return own opaque token; aggregate views use non-authorizing debug hold_id with no mutation token/credential; no invented UDS NRC |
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
| PP-003 | Architect + Developer, SWE.2: IPC/native session association, canonical content-bound envelope, clock-domain encoding, bounded owner/token history and retry representation |
| PP-004 | Developer + platform: Ubuntu/kernel inventory, finite byte/observer/log budgets, API/event latency and RSS/CPU allocation, measured verification; product tests NOT RUN |
| PP-005 | Future system change: physical sleep/wake, battery/voltage, board-power/MCU scope and action commit/recovery protocol; re-review OFF-after-restart tradeoff before any actual action |

Document review checks traceability, internal consistency and observable scenario coverage only.
Successful Markdown/PlantUML inspection is not evidence that runtime races, resource budgets, BBB behavior or automotive-standard compliance have passed.
