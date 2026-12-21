# Đặc tả yêu cầu phần mềm — Positioning

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

## Vai trò của tài liệu

Positioning cung cấp fix GNSS hiện tại, last-valid history và correction sink cho receiver giả lập. Nó phân biệt chất lượng vị trí, nguồn thời gian và dữ liệu correction.

Positioning giữ GNSS/receiver adapter; NTRIP app tương lai giữ caster/HTTP/RTCM stream parser và GGA sender. Core vẫn đọc được khi app chưa có.

**Thuật ngữ cần biết.**

- **Fix/NO_FIX:** vị trí được nguồn báo / report hợp lệ nói hiện không có vị trí dùng được.
- **RTCM/correction sink:** dữ liệu hiệu chỉnh / nơi nhận complete frame để chuyển cho receiver.
- **Ingress/expiry:** mốc đủ bytes lần đầu tại TCU / tuổi tối đa trước khi phải bỏ dữ liệu.
- **GGA inputs:** dữ liệu có kiểu để app dựng GGA sau này, chưa phải sentence hoặc sender đã triển khai.

*Biên tập cách trình bày ngày 2026-12-06. Đọc [quy ước trình bày spec](reading-guide.md); các ID, giới hạn và trạng thái Proposed/deferred vẫn giữ phạm vi đã ghi.*

**Document:** SRS-POS-001. **Version:** 0.1 engineering draft. **Ngày:** 2026-12-05, Asia/Saigon.
**Profile:** POS-SIM-1. **Owner/process:** Positioning / `positioning-service`, một business process riêng.
**Status:** Proposed; assistant BA/Software Architect soạn; scoped peer-agent document review xác nhận CDR-001/002 CLARIFIED; chưa user baseline.
**Evidence:** chưa implementation; toàn bộ product/integration/BBB scenarios **NOT RUN**.

## 1. Mục đích, nguồn và thẩm quyền

Positioning cung cấp current GNSS fix, last-valid history và CorrectionSink cho receiver giả lập.
Môi trường là Ubuntu BBB + laptop/external simulator; không giả định có GNSS radio, RTK receiver hoặc phần cứng mới.
Nguồn: [SYS-POS-001..010](../sys2/application-requirements.md#5-positioning-and-ntrip), [SYS.2 platform](../sys2/platform-requirements.md), [SYS.3](../sys3/system-architecture.md), [catalog](../sys3/service-catalog.md).
Contract: [POS-DATA-1](positioning-data-contract.md). PlantUML: [fix](diagrams/positioning-fix.puml), [correction](diagrams/positioning-correction.puml).
Dependencies: [Config owner contract](configuration-owner-contract.md), [Lifecycle SRS](lifecycle-manager-requirements.md), [Power SRS](power-manager-requirements.md).
IPC reuse: [ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md); business semantics không bị thay bằng framework defaults.

| Nguồn quyết định | Thẩm quyền / giới hạn |
|---|---|
| User constraints | Simulation trước; một business service/process; applications tách khỏi platform; không tác động phần cứng thật |
| SYS.2/SYS.3 hiện có | GNSS 1 Hz, stale 3 s; RTCM payload 1023 bytes, staging aggregate 64 KiB/2 s, forwarding 200 ms và correction stale 5 s là engineering targets chưa đo |
| User decision ADR-002 | Reuse SocketDesignService cho IPC đã được chọn; binding/authentication/resource integration còn mở |
| Đề xuất POS-SIM-1 | Bounds altitude, split staging, finite capacities, sink generation/handshake và timing allocation trong tài liệu này chờ review |
| Chưa được xác nhận | Runtime feasibility, protocol binding, authentication, receiver write/cancel capability và full NTRIP requirement coverage |

Fix label RTK_FLOAT/RTK_FIXED chỉ là báo cáo của simulator; không chứng minh Positioning giải RTK hoặc nhận correction có ích.
Spec review/static checks không phải product Pass, automotive compliance hoặc baseline acceptance.

## 2. Phạm vi, owner và điểm tích hợp

| Thành phần | Owned state / trách nhiệm |
|---|---|
| Positioning | Sole GNSS input adapter và sole receiver sink adapter; canonical accepted fix/age/history; current sink context, pending sink staging và counters |
| External GNSS simulator | Sinh source report có sequence/quality; source UTC không đặt system clock; quyền test control riêng |
| External receiver simulator | Nhận complete frame; discard incomplete transmission khi connection reset; không phải business process TCU |
| NTRIP App tương lai | Caster HTTP/TLS/auth/TCP, mountpoint/backoff/network recovery, RTCM framing/CRC24Q, GGA construction/send cadence, PARKED policy và sender staging |
| ConfigMgr | Durable desired snapshot; Positioning tự activate full-owner snapshot và report actual runtime |
| Lifecycle/Power/Health | Operating mode/stop, source/ignition, aggregate health; không sửa GNSS fix hoặc mở receiver adapter thay Positioning |

Không implement NTRIP/MQTT application trong slice này; future interface không được gọi là đã triển khai.
Positioning không mở caster session, không kiểm tra credential, không điều khiển route, không tính terrestrial RTK.
CorrectionSink nhận **một complete validated RTCM3 frame**, không nhận HTTP chunks hoặc luồng RTCM chưa phân khung.
Chỉ future NTRIP owner parse/resync stream và xác nhận CRC24Q; sink được defensive-check integrity nhưng không thành NTRIP engine thứ hai.
PARKED không mặc định dừng Positioning; policy pause caster/drop sender staging thuộc future NTRIP App.
Source/sink unavailable là business quality của capability, không tự làm toàn bộ local read/status API NOT_READY.

## 3. State model và semantic APIs

Các trạng thái độc lập: source connection, latest input validity, reported fix type, position freshness/usability, UTC quality, sink health và correction delivery freshness.
Current position chỉ có coordinates khi current source context hợp lệ, latest accepted report usable và position age <3000 ms.
NO_FIX là accepted report hợp lệ: current position null ngay, dù last-valid history mới 1 ms; report time không thay last-valid-position time.
Malformed report không thành NO_FIX: báo INVALID với typed cause, giữ accepted report/history/time; usability cũ chỉ còn tới mốc freshness vốn có.
Sau >=3000 ms không có usable update, position freshness STALE; trước usable fix đầu tiên hoặc sau authority reset là UNAVAILABLE.
NO_FIX có thể đi cùng freshness FRESH của last-valid history chưa hết 3 s nhưng luôn `position_usable=false`.
History có thể còn sau producer restart/disconnect nhưng chỉ đọc qua historical API, không được dùng làm current/GGA.

| API / event | Contract |
|---|---|
| IngestSimulatedFix | Trusted TCU adapter pin immutable complete-report ingress trước queue/auth/schema validation; accept chỉ sau validation, giữ nguyên origin và admission deadline |
| GetCurrentFix | Atomic latest snapshot; current position nullable, source report/quality/age/reasons, Positioning/source generation, revision/evaluated_at |
| GetLastValidFix | Historical snapshot hoặc HISTORY_UNAVAILABLE; giữ origin reception context, generation và `historical=true`; không cấp current eligibility |
| GetGGAInputs | Trả typed inputs khi current usable, age <3 s và source UTC valid; nếu không trả POSITION_UNUSABLE/UTC_UNAVAILABLE, không lấy history |
| ObserveFix | Atomic Get-and-Observe: snapshot tại revisionR và successor fence cùng state-order boundary; full successor/gap semantics theo POS-DATA-1, bounded coalescing |
| GetSinkStatus / ObserveSinkHealth | Current receiver/sink generation, health, staging/counters, last delivery/freshness; Observe dùng cùng atomic snapshot-to-successor fence; caster UNMANAGED |
| OpenCorrectionStream | Future NTRIP caller đã xác thực handshake current instance/profile/clock/sink; sink cấp stream admission context, không tin client nonce đơn lẻ |
| SubmitCorrectionFrame | Submit complete validated frame + immutable original ingress context; ACK là admission, chưa phải complete delivery |
| CloseCorrectionStream | Revoke current stream context, drop its pending frames; explicit outcome, không replay khi caller quay lại |

APIs là semantic names, không định nghĩa class/thread/wire IDL; binding vào SocketDesignService ở SWE.2.
Read timeout/disconnection khác business error; RPC request ID không thay source/frame identity hoặc stream/sink generation.
`GetSinkStatus.caster_session_state=UNMANAGED`; future consumer report phải ghi owner/time/confidence riêng, không giả current caster truth.
Admission không retry tự động sau timeout; resync current stream/sink context và counters, không replay frame có outcome không rõ.

| Error/result | Điều kiện / recovery |
|---|---|
| AUTH_DENIED / INVALID_REQUEST | Sai quyền hoặc type/range/version/length; không mutation, không allocation vượt cap |
| SOURCE_CONTEXT_STALE / DUPLICATE_OR_OBSOLETE | Source generation/session/sequence không hiện hành; không refresh reception age |
| POSITION_UNUSABLE / UTC_UNAVAILABLE / HISTORY_UNAVAILABLE | Business data chưa đủ; read API vẫn phục vụ được status |
| CLOCK_DOMAIN_MISMATCH / PROFILE_MISMATCH | Boot/monotonic domain hoặc active config không được xác nhận; không tự đổi timestamp/profile |
| STREAM_CONTEXT_STALE / SINK_CONTEXT_STALE | Retired/unknown current session, stream hoặc sink generation; handshake lại, bỏ backlog |
| FRAME_INVALID / FRAME_EXPIRED | Sai complete-frame envelope/integrity hoặc now >= ingress+2000 ms; drop/count, không write |
| SINK_UNAVAILABLE / STOPPING | Receiver chưa sẵn sàng hoặc owner đã thấy stop; không giữ frame chờ reconnect |
| RESOURCE_EXHAUSTED / DEADLINE_EXCEEDED | Không còn finite capacity hoặc không handoff được trong deadline; admission/delivery outcome được phân biệt |

## 4. Software requirements

Mỗi mục có mã bên dưới định nghĩa một yêu cầu duy nhất. Từ “phải” mô tả proposed engineering contract, chưa tự là user baseline.


<a id="swe-pos-001"></a>
### SWE-POS-001 — Giữ một nơi sở hữu GNSS và receiver sink

**Mục đích nghiệp vụ.** Cho phép đọc vị trí khi các app cloud hoặc NTRIP chưa chạy.

**Yêu cầu chính xác.**

- Positioning phải là process riêng, sở hữu duy nhất GNSS input và receiver sink adapter.
- Fix/read/status phải hoạt động khi NTRIP/Cloud app vắng mặt.


<a id="swe-pos-002"></a>
### SWE-POS-002 — Giữ fix label từ nguồn mô phỏng

**Mục đích nghiệp vụ.** Tránh nhận correction bị hiểu thành GNSS đã đạt RTK.

**Yêu cầu chính xác.**

- Phải nhận simulator report ở1 Hz, giữ source_simulated=true và source fix label.

**Giới hạn và xử lý lỗi.**

- Không suy RTK quality từ RTCM arrival.


<a id="swe-pos-003"></a>
### SWE-POS-003 — Kiểm tra miền dữ liệu vị trí

**Mục đích nghiệp vụ.** Tránh số vô nghĩa hoặc enum lạ thay vị trí hợp lệ.

**Yêu cầu chính xác.**

- Usable report cần finite latitude [-90,90], longitude [-180,180], altitude [-1000,20000] m và finite ground speed >=0.
- Invalid/unknown enum phải trả typed cause trước thay accepted position/time.


<a id="swe-pos-004"></a>
### SWE-POS-004 — Xử lý NO_FIX như báo cáo hợp lệ về mất fix

**Mục đích nghiệp vụ.** Giúp consumer ngừng dùng vị trí ngay dù history còn mới.

**Yêu cầu chính xác.**

- NO_FIX phải được nhận như valid source report, cho phép null position.
- Nó phải làm current position unusable ngay và không refresh last-valid-position time.


<a id="swe-pos-005"></a>
### SWE-POS-005 — Giữ last-valid fix khi report bị malformed

**Mục đích nghiệp vụ.** Tránh input lỗi bị biến thành NO_FIX hoặc làm mới tuổi.

**Yêu cầu chính xác.**

- Malformed input chỉ cập nhật last-input INVALID/counter riêng, giữ last accepted report và last-valid time.

**Giới hạn và xử lý lỗi.**

- Không tạo NO_FIX hoặc refresh usable age.


<a id="swe-pos-006"></a>
### SWE-POS-006 — Tính tuổi GNSS từ ingress trước queue

**Mục đích nghiệp vụ.** Tránh thời gian chờ xử lý làm vị trí trông mới hơn thực tế.

**Yêu cầu chính xác.**

- Current freshness phải STALE khi now-last-valid original complete-report TCU ingress >=3000 ms.
- Trusted adapter giữ mốc trước queue/auth/validation và giữ nguyên khi accept.
- UTC/IPC/processing/read/resync không reset age.


<a id="swe-pos-007"></a>
### SWE-POS-007 — Đặt current chưa xác nhận sau restart hoặc disconnect

**Mục đích nghiệp vụ.** Giữ history phục vụ điều tra mà không dùng nó như fix mới.

**Yêu cầu chính xác.**

- Startup/Positioning restart phải current UNAVAILABLE tới input mới.
- Source restart/disconnect invalidate current authority, giữ history riêng và không phục hồi historical fix thành fresh.


<a id="swe-pos-008"></a>
### SWE-POS-008 — Xác thực đúng nguồn và thứ tự report

**Mục đích nghiệp vụ.** Ngăn replay từ producer cũ thay current position.

**Yêu cầu chính xác.**

- Source selection phải liên kết authenticated producer instance/session và sequence tăng.
- Retired generation, duplicate hoặc obsolete input không đổi state/age.


<a id="swe-pos-009"></a>
### SWE-POS-009 — Giới hạn thời gian nhận report vào xử lý

**Mục đích nghiệp vụ.** Tránh report nằm lâu trong queue được nhận như mẫu vừa tới.

**Yêu cầu chính xác.**

- Accepted equal-value sample có sequence mới phải dùng origin ingress đã giữ của chính sample.
- Report được admission tại/quá ingress+1000 ms phải reject, không đổi accepted state.
- UTC validity/synchronization riêng coordinate usability/freshness clock.


<a id="swe-pos-010"></a>
### SWE-POS-010 — Đọc fix và history có ngữ cảnh rõ

**Mục đích nghiệp vụ.** Tránh consumer nhầm dữ liệu lịch sử với vị trí dùng được hiện tại.

**Yêu cầu chính xác.**

- Read phải trả atomic generation/revision/evaluation snapshot cùng current nullable position, quality/age/reasons.
- Historical read phải nêu history và origin context rõ.


<a id="swe-pos-011"></a>
### SWE-POS-011 — Giữ liên tục từ snapshot tới Observe

**Mục đích nghiệp vụ.** Tránh bỏ NO_FIX hoặc sink invalidation ở ranh giới đăng ký.

**Yêu cầu chính xác.**

- ObserveFix/SinkHealth phải atomic Get-and-Observe snapshotR cùng successor fence, initial/reconnect xác thực current generation.
- Full successor có base_revision để chứng minh continuity.
- bỏ duplicate<=applied revision.
- coalescing hữu hạn không chặn owner.

**Giới hạn và xử lý lỗi.**

- Không chứng minh được thì GAP/RESYNC_REQUIRED hoặc close rõ, không mất update ngầm.


<a id="swe-pos-012"></a>
### SWE-POS-012 — Chỉ cấp GGA inputs khi vị trí hiện tại dùng được

**Mục đích nghiệp vụ.** Tránh NTRIP dựng GGA từ tọa độ cũ hoặc UTC chưa hợp lệ.

**Yêu cầu chính xác.**

- GetGGAInputs chỉ trả current usable source data có valid UTC và position age <3000 ms.
- NO_FIX, stale hoặc source authority mất phải suppress ngay dù history còn mới.


<a id="swe-pos-013"></a>
### SWE-POS-013 — Giữ GGA sender thuộc app NTRIP

**Mục đích nghiệp vụ.** Tránh đánh dấu hoàn tất nghiệp vụ app khi mới có API dữ liệu.

**Yêu cầu chính xác.**

- POS-SIM-1 trả typed GGA inputs thay sentence.
- GGA builder/checksum/send5 s thuộc future NTRIP slice.
- không báo đã satisfy toàn SYS-POS-005.


<a id="swe-pos-014"></a>
### SWE-POS-014 — Nhận correction theo complete RTCM frame

**Mục đích nghiệp vụ.** Tránh coi ranh giới IPC read là ranh giới protocol.

**Yêu cầu chính xác.**

- CorrectionSink chỉ admit complete RTCM3 frame có payload <=1023, frame <=1029 bytes và upstream validation assertion từ authorized current NTRIP context.

**Giới hạn và xử lý lỗi.**

- Không lấy IPC/read boundary làm frame boundary.


<a id="swe-pos-015"></a>
### SWE-POS-015 — Kiểm tra frame envelope trước admission

**Mục đích nghiệp vụ.** Giữ sink an toàn mà không gộp HTTP stream parser vào core.

**Yêu cầu chính xác.**

- Sink phải validate envelope length/preamble/reserved bits/current context trước admission.
- Defensive CRC check nếu phát hiện lỗi phải reject/count.

**Giới hạn và xử lý lỗi.**

- Không mở HTTP/parser engine hoặc tin payload identity như authentication.


<a id="swe-pos-016"></a>
### SWE-POS-016 — Cấp stream context từ sink sau handshake

**Mục đích nghiệp vụ.** Tránh sender tự tạo generation để gửi frame cũ.

**Yêu cầu chính xác.**

- Stream admission chỉ được sink cấp sau authenticated handshake current sender/sink instance, active profile và shared boot/clock.
- Nonce/generation tùy ý từ caller không tự authorize.


<a id="swe-pos-017"></a>
### SWE-POS-017 — Giữ tuổi correction qua các lớp IPC

**Mục đích nghiệp vụ.** Tránh mỗi hop làm frame cũ có deadline mới.

**Yêu cầu chính xác.**

- Accepted frame phải giữ bất biến first-complete-frame ingress monotonic, host boot/clock, caster stream generation, sink generation và profile ref.
- IPC transit không reset hoặc thay origin age.


<a id="swe-pos-018"></a>
### SWE-POS-018 — Từ chối frame hết tuổi hoặc sai context

**Mục đích nghiệp vụ.** Tránh dữ liệu cũ đi vào receiver dưới generation mới.

**Yêu cầu chính xác.**

- Unknown clock/boot/generation/profile, future ingress hoặc frame age >=2000 ms phải reject trước write.

**Giới hạn và xử lý lỗi.**

- Không sửa envelope mismatch rồi replay.


<a id="swe-pos-019"></a>
### SWE-POS-019 — Giới hạn staging của sink

**Mục đích nghiệp vụ.** Giữ bộ nhớ hữu hạn mà không cắt ngang frame đang được truyền.

**Yêu cầu chính xác.**

- Sink tối đa 32 frames và32768 RTCM bytes, gồm queued/in-flight/partial-write copies.
- không evict active partial transmission.

**Giới hạn và xử lý lỗi.**

- Khi đầy phải drop oldest queued complete frames và count trước admission.


<a id="swe-pos-020"></a>
### SWE-POS-020 — Chia quota correction giữa sender và sink

**Mục đích nghiệp vụ.** Tránh mỗi process tự dùng toàn bộ64 KiB chung.

**Yêu cầu chính xác.**

- Shared contract reserve tối đa 32768 bytes phía future NTRIP/IPC và32768 phía sink, tổng <=65536 bytes và <=64 frame slots.
- Mọi userspace correction copy/fragment phải charge đúng bucket.
- không cấp64 KiB mỗi owner.


<a id="swe-pos-021"></a>
### SWE-POS-021 — Kiểm tra expiry trong suốt handoff

**Mục đích nghiệp vụ.** Tránh frame bắt đầu đúng hạn nhưng còn tiếp tục ghi sau tuổi cho phép.

**Yêu cầu chính xác.**

- Sink phải kiểm expiry lúc admission, dequeue và mỗi write progress.
- Complete handoff kết thúc trước original ingress+2000 ms.
- không start/continue write tại hoặc quá expiry.


<a id="swe-pos-022"></a>
### SWE-POS-022 — Dừng an toàn khi frame chỉ ghi được một phần

**Mục đích nghiệp vụ.** Tránh báo DELIVERED cho dữ liệu receiver chưa nhận đủ.

**Yêu cầu chính xác.**

- Handoff phải nonblocking hoặc cancellable với deadline hữu hạn.
- Timeout/partial interruption phải close/reset receiver context, count interruption, drop pending và không báo complete delivery.
- Cấm unbounded blocking write.


<a id="swe-pos-023"></a>
### SWE-POS-023 — Đổi sink generation khi receiver mất kết nối

**Mục đích nghiệp vụ.** Tránh chuyển queue cũ sang receiver vừa kết nối lại.

**Yêu cầu chính xác.**

- Receiver disconnect/reset phải revoke sink và bound stream generations, drop sink pending, báo invalidation để sender discard.
- Reconnect cần handshake mới.
- chỉ nhận stream data có ingress sau handshake.


<a id="swe-pos-024"></a>
### SWE-POS-024 — Giữ sự độc lập giữa sender và receiver

**Mục đích nghiệp vụ.** Tránh restart app làm thay danh tính receiver khỏe hoặc giữ frame cũ.

**Yêu cầu chính xác.**

- Sender restart/disconnect phải revoke stream của nó/drop pending, không tự đổi healthy physical sink identity.
- Positioning restart hoặc receiver reconnect phải tạo sink identity mới.
- Old frame/context phải reject.


<a id="swe-pos-025"></a>
### SWE-POS-025 — Đo forwarding từ ingress gốc

**Mục đích nghiệp vụ.** Giữ target latency phản ánh toàn đường đi controlled fixture.

**Yêu cầu chính xác.**

- Với ready sink/controlled load, admission-to-complete delivery <=100 ms khi ingress age lúc admission <=100 ms.
- Integration đo original ingress-to-complete <=200 ms.
- không thay mốc bằng IPC receipt.


<a id="swe-pos-026"></a>
### SWE-POS-026 — Báo riêng freshness của delivery

**Mục đích nghiệp vụ.** Tránh dùng thời gian ghi receiver như thời gian quan sát RTCM ở nguồn.

**Yêu cầu chính xác.**

- Delivery freshness là UNAVAILABLE trước delivery đầu, FRESH sau complete delivery và STALE tại >=5000 ms từ complete delivery cuối.
- Report original ingress age riêng.
- không coi là RTCM observation age.


<a id="swe-pos-027"></a>
### SWE-POS-027 — Tách fix, sink và caster state

**Mục đích nghiệp vụ.** Giúp consumer biết đúng nguyên nhân mất correction hoặc vị trí.

**Yêu cầu chính xác.**

- Fix validity/age, UTC quality, sink health, sink delivery freshness và caster-session state phải riêng.
- Caster thuộc future NTRIP nên Positioning trả UNMANAGED.
- caster lỗi không được tạo NO_FIX.


<a id="swe-pos-028"></a>
### SWE-POS-028 — Giữ correction là dữ liệu dùng ngay

**Mục đích nghiệp vụ.** Tránh gửi backlog cũ sau mất mạng hoặc mất reply.

**Yêu cầu chính xác.**

- Không persist/recover offline RTCM.
- Frame ACK phải phân biệt ADMITTED với DELIVERED/DROPPED.
- Timeout không được gây blind automatic replay.


<a id="swe-pos-029"></a>
### SWE-POS-029 — Áp dụng cấu hình endpoint theo restart policy

**Mục đích nghiệp vụ.** Giữ receiver đang chạy gắn đúng profile và instance.

**Yêu cầu chính xác.**

- Positioning phải adopt full-owner CONFIG-OWNER-1.
- GNSS profile/input endpoint/receiver endpoint khác actual làm WAIT_RESTART.
- Giữ active context.
- chỉ current authorized new instance activation rồi report actual ref.
- Desired mới không giả APPLIED.


<a id="swe-pos-030"></a>
### SWE-POS-030 — Báo lỗi cấu hình mà không thay nguồn ngầm

**Mục đích nghiệp vụ.** Tránh dùng endpoint dự phòng không được user chọn.

**Yêu cầu chính xác.**

- Config failure/missing endpoint phải báo per-capability reason và actual/desired riêng.
- Source unavailable không chặn status/read độc lập.

**Giới hạn và xử lý lỗi.**

- Không dùng endpoint/profile thay thế hoặc replay old correction dưới config mới.


<a id="swe-pos-031"></a>
### SWE-POS-031 — Dọn source và sink trong stop budget

**Mục đích nghiệp vụ.** Giữ stop hữu hạn dù write hoặc IPC đang chờ.

**Yêu cầu chính xác.**

- Sau observed STOPPING phải đóng source-control/stream/frame admission, cancel bounded writes/drop staging và release đúng adapters/subscriptions/timers trong cleanup <=1000 ms.

**Giới hạn và xử lý lỗi.**

- Không kéo dài Lifecycle deadline5 s hoặc điều khiển điện thật.


<a id="swe-pos-032"></a>
### SWE-POS-032 — Giữ read và health độc lập nguồn GNSS

**Mục đích nghiệp vụ.** Cho phép quan sát service còn chạy khi chưa có fix hoặc caster.

**Yêu cầu chính xác.**

- Local read/status phải trả <=1 s.
- progress/health report <=2 s ở tải chuẩn.
- Missing GNSS/caster không tự thành process failure hoặc global NOT_READY.


<a id="swe-pos-033"></a>
### SWE-POS-033 — Tách quyền đọc, giả lập nguồn và gửi correction

**Mục đích nghiệp vụ.** Ngăn caller tự khai label để trở thành nguồn đáng tin.

**Yêu cầu chính xác.**

- Read-only, source injection/profile control và correction submission cần authenticated roles riêng.
- Schema/source labels hoặc Driver endpoint ID không tự chứng minh quyền.


<a id="swe-pos-034"></a>
### SWE-POS-034 — Giới hạn payload, observer và trạng thái phụ

**Mục đích nghiệp vụ.** Ngăn consumer chậm hoặc flood làm ảnh hưởng owner khác.

**Yêu cầu chính xác.**

- Payloads/observers/in-flight calls/log state phải theo count/byte/time caps hữu hạn ở §5.
- Overflow phải reject/coalesce/drop có counter.
- không chặn owner hoặc dùng quota owner khác.


<a id="swe-pos-035"></a>
### SWE-POS-035 — Ghi metadata an toàn và dùng đúng clock

**Mục đích nghiệp vụ.** Giúp điều tra lỗi source/correction mà không lộ payload hoặc secret.

**Yêu cầu chính xác.**

- Logs/status phải có owner generation/revision/reason/time/counters.
- invalid flood phải rate-limit.

**Giới hạn và xử lý lỗi.**

- Không ghi raw correction payload/caster credential/secret hoặc dùng UTC jump đổi deadline.


<a id="swe-pos-036"></a>
### SWE-POS-036 — Giữ rõ phạm vi kiểm chứng Positioning

**Mục đích nghiệp vụ.** Tránh source review được coi như NTRIP end-to-end đã hoàn tất.

**Yêu cầu chính xác.**

- Verification phải lưu revision/profile/seed/environment/load/expected-actual và measured timing.
- Document checks không được gọi product Pass.
- Coverage NTRIP deferred phải công bố PARTIAL.


<details>
<summary>Truy vết nguồn yêu cầu và hồ sơ kiểm chứng hiện có</summary>

| Mã yêu cầu | Parent | Planned verification |
|---|---|---|
| [SWE-POS-001](#swe-pos-001) | SYS-POS-001/003; SYS-OPS-001 | VPOS-01/21 |
| [SWE-POS-002](#swe-pos-002) | SYS-POS-001/003/005 | VPOS-02/18 |
| [SWE-POS-003](#swe-pos-003) | SYS-POS-001/002 | VPOS-03/04 |
| [SWE-POS-004](#swe-pos-004) | SYS-POS-002/005 | VPOS-05 |
| [SWE-POS-005](#swe-pos-005) | SYS-POS-002/003 | VPOS-04/06 |
| [SWE-POS-006](#swe-pos-006) | SYS-POS-002; SYS-OPS-004/005 | VPOS-06/07/28 |
| [SWE-POS-007](#swe-pos-007) | SYS-POS-002; SYS-OPS-005 | VPOS-01/08 |
| [SWE-POS-008](#swe-pos-008) | SYS-POS-001/002; SYS-OPS-006 | VPOS-08/09 |
| [SWE-POS-009](#swe-pos-009) | SYS-POS-001/002; SYS-OPS-004/005 | VPOS-07/09/28 |
| [SWE-POS-010](#swe-pos-010) | SYS-POS-002/003; SYS-OPS-001 | VPOS-10 |
| [SWE-POS-011](#swe-pos-011) | SYS-POS-002/003; SYS-OPS-010 | VPOS-10/11/29 |
| [SWE-POS-012](#swe-pos-012) | SYS-POS-005 | VPOS-05/06/12 |
| [SWE-POS-013](#swe-pos-013) | SYS-POS-005 | VPOS-12/27 |
| [SWE-POS-014](#swe-pos-014) | SYS-POS-006; SYS-OPS-011 | VPOS-13/14 |
| [SWE-POS-015](#swe-pos-015) | SYS-POS-006; SYS-OPS-006 | VPOS-13/22 |
| [SWE-POS-016](#swe-pos-016) | SYS-POS-007; SYS-OPS-005/006 | VPOS-15/22 |
| [SWE-POS-017](#swe-pos-017) | SYS-POS-007; SYS-OPS-004/005 | VPOS-14/15 |
| [SWE-POS-018](#swe-pos-018) | SYS-POS-007; SYS-OPS-004/005 | VPOS-14/15/23 |
| [SWE-POS-019](#swe-pos-019) | SYS-POS-007; SYS-OPS-010/011 | VPOS-16 |
| [SWE-POS-020](#swe-pos-020) | SYS-POS-007; SYS-OPS-009/010 | VPOS-16/27 |
| [SWE-POS-021](#swe-pos-021) | SYS-POS-007 | VPOS-14/17 |
| [SWE-POS-022](#swe-pos-022) | SYS-POS-007/008; SYS-OPS-010 | VPOS-17 |
| [SWE-POS-023](#swe-pos-023) | SYS-POS-007 | VPOS-18/19 |
| [SWE-POS-024](#swe-pos-024) | SYS-POS-007; SYS-OPS-005 | VPOS-19 |
| [SWE-POS-025](#swe-pos-025) | SYS-POS-008 | VPOS-20/27 |
| [SWE-POS-026](#swe-pos-026) | SYS-POS-003/008; SYS-OPS-004 | VPOS-20 |
| [SWE-POS-027](#swe-pos-027) | SYS-POS-003 | VPOS-18/21 |
| [SWE-POS-028](#swe-pos-028) | SYS-POS-007; SYS-OPS-010 | VPOS-19/24 |
| [SWE-POS-029](#swe-pos-029) | SYS-CFG-001/002/004/005/007 | VPOS-23 |
| [SWE-POS-030](#swe-pos-030) | SYS-CFG-004/006/007; SYS-POS-003 | VPOS-01/23 |
| [SWE-POS-031](#swe-pos-031) | SYS-OPS-001/010; SYS-POS-007 | VPOS-24 |
| [SWE-POS-032](#swe-pos-032) | SYS-OPS-001/002; SYS-POS-003 | VPOS-01/20/21 |
| [SWE-POS-033](#swe-pos-033) | SYS-OPS-006/008; SYS-POS-001/007 | VPOS-22 |
| [SWE-POS-034](#swe-pos-034) | SYS-OPS-003/009/010/011 | VPOS-11/16/25 |
| [SWE-POS-035](#swe-pos-035) | SYS-OPS-003/004/005/008 | VPOS-07/25 |
| [SWE-POS-036](#swe-pos-036) | SYS-OPS-013; SYS-POS-004..010 | VPOS-26/27 |

</details>


## 5. POS-SIM-1 profile và finite budgets

Các con số mới là đề xuất, chưa đo BBB; count và byte cap áp dụng đồng thời, limit nào tới trước có hiệu lực.
Budget RTCM tính **application-controlled userspace staged bytes**, gồm transport/codec copies; socket/kernel buffering và metadata phải được inventory riêng tại POS-DP-003/004.

| Resource / policy | Proposed bound / overflow |
|---|---|
| Usable fix / report | Nominal 1 Hz; input encoded <=1024 bytes; một current accepted report + một last-valid history, tổng decoded state <=4096 bytes |
| Input adapter buffers | <=2 encoded reports /2048 bytes; immutable complete-report ingress trước queue/validation; admission chỉ khi now<ingress+1000ms, overflow/expiry reject/drop không refresh accepted time |
| Fix numeric/time | Altitude MSL [-1000,20000] m; finite speed >=0; stale >=3000 ms; UTC valid/sync tách riêng |
| Receiver topology | Một configured GNSS input, một receiver sink, một authorized active correction sender/stream; không multi-caster merge |
| Correction payload/envelope | RTCM <=1029 bytes; semantic envelope encoded <=1536 bytes; reject length trước allocate; metadata budget riêng <=16 KiB tại sink |
| Sink correction staging | <=32 frames và <=32768 RTCM bytes, age <2000 ms từ original ingress; executing frame có cùng quota |
| Future sender + IPC staging | <=32 frame slots và <=32768 correction bytes kể cả fragments/copies; integration gate trước future app code |
| Aggregate correction | <=64 frame slots và <=65536 correction bytes; fixed split không cho mượn quota, no offline disk backlog |
| In-flight IPC work | <=8 read/status/Observe-initial calls, mỗi response<=4096 bytes + <=4 correction submissions; request<=1536 bytes, residence<=1000ms; reject khi full |
| Observers | <=8 tổng; mỗi observer một coalesced snapshot <=4096 bytes, tổng <=32768 bytes; blocked delivery >=1000 ms disconnect+resync |
| Stream/source identities | Chỉ một current source session/stream; không unbounded retired-ID history: current-context equality + authenticated handshake reject IDs khác |
| Counters/logging | 24 named uint64 saturating counters; 32 KiB RAM log buffer; <=5 records/s burst10, record <=512 bytes; overflow aggregate counter |
| Snapshot/API status | <=4096 bytes; reads <=1000 ms, progress <=2000 ms; missing dependencies phải có typed reason |
| Handoff / correction freshness | Local sink <=100 ms; shared integration <=200 ms; original ingress expiry 2000 ms; delivery STALE >=5000 ms |
| Stop / persistence | Cleanup <=1000 ms trong existing system5s; zero durable correction records; abrupt kill không có flush/final-event guarantee |

Snapshot revision tăng khi accepted sample/context/status thay meaningful state; time-based freshness luôn evaluate tại read/decision dù timer callback chậm.
Counter saturation không wrap và không làm admission fail; metadata/Driver RSS/CPU không bị ẩn trong payload quota.
Roles semantic là `position-read`, `gnss-test-admin`, `correction-submit`; cấp nhiều role phải explicit trong deployment policy.
`gnss-test-admin` chỉ điều khiển fixture/profile qua authorized test path, không bypass validation hoặc ConfigMgr desired/actual policy.
Current source handshake không đợi NTRIP hoặc receiver READY; current sink handshake không tạo GNSS usable fix.
Heartbeat/progress của process không thay valid report reception hoặc complete correction delivery time.
Tối đa hai internal management subscriptions (Config/Lifecycle), mỗi subscription một latest snapshot <=4096 bytes; reconnect không tạo subscription trùng.
Stop cleanup release đúng một input adapter, một receiver adapter, tối đa một correction stream, hai management subscriptions và các timer/observer hiện hữu.
Không đóng resource của service/process khác; late callback sau generation/stop fence không được mở lại adapter hoặc admission.
Local read có thể trả final STOPPING snapshot trong cleanup; không hứa read tiếp sau process đã exit.
Under load là [SYS.2 application §8](../sys2/application-requirements.md#8-proposed-acceptance-load-and-cross-business-scenarios): GNSS1 Hz, <=8 latest-state consumers, controlled peers <=50 ms RTT và các business workload đã nêu.
Sink performance fixture thêm RTCM <=10 complete frames/s, mỗi frame <=1029 bytes; profile này cần integration review, không cam kết Internet caster timing.
Không suy từ split quota hoặc 100 ms allocation rằng shared NTRIP pipeline đã được xác minh.

## 6. Planned verification

Tất cả case dưới đây **NOT RUN**; component test dùng clock/adapter kiểm soát, integration dùng process riêng và real selected IPC.

| Case | Setup / action | Expected evidence |
|---|---|---|
| VPOS-01 | Startup không source/NTRIP, invalid source endpoint, query current/history/status | Current UNAVAILABLE, history unavailable; independent APIs trả reason <=1s, không fake READY cho adapter lỗi |
| VPOS-02 | Feed 1Hz từng usable fix type | Fields/source_simulated/quality giữ nguyên; không claim RTK calculation |
| VPOS-03 | Lat/lon endpoints, altitude endpoints, zero speed; vượt biên và nonfinite từng field | Boundary accepted; invalid rejected có field cause trước state/time change |
| VPOS-04 | Unknown enum, broken schema, NaN, oversized report sau good fix | INVALID/counter; last accepted position/time giữ nguyên; không NO_FIX giả |
| VPOS-05 | Good fix rồi NO_FIX ở age1ms và2999ms | Current position/GGA null ngay; last-valid time/history không refresh |
| VPOS-06 | Ngừng usable input; invalid/NO_FIX xen kẽ tại2999/3000/3001ms | Position freshness STALE tại3000; không dùng report time thay position time |
| VPOS-07 | UTC absent/invalid/unsync/sync và jump ±1h; delayed IPC/read/resync | Coordinate quality tách UTC; age/deadlines không đổi theo UTC/IPC |
| VPOS-08 | Restart Positioning, generator restart, same-generation disconnect | Current authority mất; history không fresh; new authenticated source session cần input mới |
| VPOS-09 | Equal valid values/new sequence; duplicate/lower sequence/retired session | Chỉ new accepted sample refresh; no unbounded retired-ID cache |
| VPOS-10 | Concurrent reads/events qua update/restart, resubscribe | Snapshot coherent; generation/revision/evaluated_at/origin history đúng |
| VPOS-11 | Tám observer chậm, observer thứ9, blocked1s và event flood | Coalesce finite; slow observer disconnect/resync; ingest còn tiến triển |
| VPOS-12 | GGAInputs with usable/NO_FIX/stale, UTC absent và optional GGA auxiliary absent | Typed candidate/reasons; không sentence/checksum/send implementation claim |
| VPOS-13 | Complete frame0/1023-byte payload, wrong length/preamble/reserved bits, corrupt defensive CRC | Correct boundary admit; invalid reject/count; no HTTP/framing engine |
| VPOS-14 | Transit delay; ingress age1999/2000ms, future timestamp và boot mismatch | Original age preserved; expired/unknown-clock no write; payload <=1029 |
| VPOS-15 | Forged stream nonce, retired sink/stream/profile, new authorized handshake | Only current sink-issued context accepted; no silent timestamp/gen reset |
| VPOS-16 | Fill count/byte caps with varied sizes, concurrent IPC copies và active partial write | Sink<=32/32768; aggregate<=64/65536; oldest queued complete drop counters; executing frame không evict |
| VPOS-17 | Sink backpressure/partial write sát2s và cancel timeout | No write tại/quá expiry; interruption/reset/drop count; incomplete receiver frame discarded, no DELIVERED |
| VPOS-18 | Disconnect receiver nhưng GNSS tiếp tục; caster loss consumer scenario | Sink/correction state đổi riêng; fix không thành NO_FIX; reconnect không backlog |
| VPOS-19 | Sender restart, sink restart, receiver reconnect; replay admitted/ambiguous old frame | Correct identities revoked; old frames rejected, only post-handshake ingress allowed |
| VPOS-20 | Controlled ready sink10fps + full reference load; stop valid frames5s | Local<=100ms with ingress<=100ms; delivery stale at5000ms, receive/observation age distinct |
| VPOS-21 | NTRIP/Cloud/Health absent; source unavailable; PARKED mode | Fix/status isolated; caster UNMANAGED; PARKED không tự stop Positioning |
| VPOS-22 | Read-only caller injection/submit; forged payload principal; unauthorized handshake/control | Typed AUTH_DENIED before effect; no implicit trust Driver/source label |
| VPOS-23 | Desired GNSS/sink profile change during queue, delayed old config reports | WAIT_RESTART/actual pinned; no old-frame replay into new profile; report current instance/target only |
| VPOS-24 | STOPPING while queued/partial write; abrupt kill and restart | Admission closed, cleanup<=1s trong5s; resources released; no RTCM persistence/replay/final-event promise |
| VPOS-25 | Oversized calls, in-flight caps, metadata/log flood, counters near max | Reject before allocation; byte/count/time caps; counters saturate; no secrets/raw RTCM log |
| VPOS-26 | Review reproducibility evidence manifest and proposed profile gates | Revision/environment/seed/load recorded; absent runtime evidence remains NOT RUN |
| VPOS-27 | Trace review + future NTRIP integration plan (chưa implement) | SYS-POS shared coverage PARTIAL; receive-age, framing/CRC, GGA cadence and end-to-end timing still require future app tests |
| VPOS-28 | Complete usable report ingress1000ms, queue/process1900ms, read4000ms; separately process at2000ms | Origin1000 giữ nguyên, age3000/STALE tại4000 (không age2100/FRESH); admission tại2000 rejected DEADLINE_EXCEEDED/no accepted-state/time effect |
| VPOS-29 | Inject NO_FIX và receiver invalidation đúng atomic snapshot/observe boundary; duplicate<=R, coalescing và mất continuity | Change nằm trong initial snapshot hoặc fenced successor; current unusable/sink revoked không silently miss; duplicate ignored; GAP/close buộc resync |

## 7. Traceability và cổng trước code

| System parent | Positioning allocation / coverage |
|---|---|
| SYS-POS-001/002 | SWE-POS-001..012: simulation input/current/history/quality; Positioning portion specified, implementation NOT RUN |
| SYS-POS-003 | SWE-POS-010/026/027/032: fix/sink status; **PARTIAL**, authoritative caster/receive status thuộc deferred NTRIP |
| SYS-POS-004 | **DEFERRED**, không Positioning allocation; NTRIP HTTP/TLS/auth/session chưa implement |
| SYS-POS-005 | SWE-POS-004/012/013: current GGA inputs; **PARTIAL**, builder/checksum/required send5s thuộc deferred NTRIP |
| SYS-POS-006 | SWE-POS-014/015: validated-frame boundary; **PARTIAL**, stream framing/CRC24Q thuộc deferred NTRIP |
| SYS-POS-007 | SWE-POS-016..024/028: sink constraints + future aggregate contract; **PARTIAL**, sender/IPC aggregate evidence chưa có |
| SYS-POS-008 | SWE-POS-025/026: sink allocation/delivery age; **PARTIAL**, original-ingress200ms và NTRIP last-valid-receive5s cần app integration |
| SYS-POS-009/010 | **DEFERRED**, PARKED/caster backoff/network recovery thuộc future NTRIP; Positioning không claim coverage |
| SYS-CFG-001/002/004..007 | SWE-POS-029/030: whole-owner desired/actual/restart adoption; Config persistence không thuộc Positioning |
| SYS-OPS-001..006/008..011/013 | SWE-POS-006..011/015..020/025/029..036: bounded local control/time/security/resources/evidence |

| Gate | Owner / bắt buộc trước affected code |
|---|---|
| POS-DP-001 | User + BA/Architect: review POS-SIM-1 altitude/fields, caps, 100ms allocation và partial parent coverage; draft không tự thành accepted profile |
| POS-DP-002 | Architect + IPC Developer: ADR-002 IPC-001/002/004 principal/roles, canonical schema, deadline mapping, session/source/sink fencing và authenticated resync |
| POS-DP-003 | Positioning + future NTRIP owner + IPC Integrator: xác nhận fixed32+32KiB counting mọi userspace copy/fragments, caller-loss invalidation và no replay; chốt future NTRIP SRS trước app code |
| POS-DP-004 | Developer + Verification: select receiver adapter hỗ trợ bounded nonblocking/cancel write, deadline guard/final-byte evidence và incomplete-frame discard; inventory kernel/IPC buffers, metadata/RSS/CPU trên Ubuntu/BBB |
| POS-DP-005 | Positioning + Config/Lifecycle owners: trusted deployed schema, actual/desired/restart fencing, stop subscription/admission và manifest/resource-release evidence; không tự restart hoặc kéo dài stop |
| POS-DP-006 | Verification + reviewer độc lập: run component/integration/load/fault cases với revision/environment; receive-age/GGA/NTRIP end-to-end tests còn deferred, không đánh Pass từ static checks |

[Peer-agent document review](../verification/core-data-services-review.md) xác nhận CDR-001/002 CLARIFIED sau khi đọc lại ingress/fence semantics, diagrams và vectors đã sửa; original findings và resolution được giữ trong review record.
Document peer review không phải runtime verification; product/integration scenarios vẫn NOT RUN.
Không gate nào được đóng chỉ vì đã có một draft hoặc cùng ý kiến giữa các agent.
