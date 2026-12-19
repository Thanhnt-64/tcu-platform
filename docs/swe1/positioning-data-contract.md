# POS-DATA-1 — Positioning semantic data contract

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

## Vai trò của tài liệu

Đây là quy ước dữ liệu giữa simulator, Positioning, NTRIP tương lai và receiver sink. Nó định nghĩa fix nào dùng được, tuổi dữ liệu và context/quota của correction frame.

Adapter đóng mốc ingress trước queue; Positioning đánh giá current/history; future NTRIP giữ frame validation và ingress correction; sink thực hiện handoff có thời hạn.

**Thuật ngữ cần biết.**

- **Current/history:** vị trí được phép dùng hiện tại / mẫu hợp lệ cũ giữ để tham khảo.
- **Stream/sink generation:** danh tính phiên caster và receiver; reconnect không cho phép mang frame cũ sang phiên mới.
- **ADMITTED/DELIVERED:** frame đã vào queue / frame đã handoff hoàn chỉnh trước deadline.
- **Staging/partial write:** các bytes đang giữ trước handoff / chỉ ghi được một phần frame và phải xử lý gián đoạn rõ ràng.

*Biên tập cách trình bày ngày 2026-12-06. Đọc [quy ước trình bày spec](reading-guide.md); các ID, giới hạn và trạng thái Proposed/deferred vẫn giữ phạm vi đã ghi.*

**Document:** ICD-POS-001. **Version:** 0.1. **Ngày:** 2026-12-05, Asia/Saigon. **Profile:** POS-SIM-1.
**Status:** Proposed; owner Positioning BA/Architect; chưa user baseline, binding hoặc runtime verification.
[Peer review tài liệu](../verification/core-data-services-review.md): CDR-001/002 được reviewer xác nhận CLARIFIED sau author corrections; không phải runtime verification.
Nguồn normative proposal: [SRS-POS-001](positioning-manager-requirements.md), [SYS.3 CorrectionSink](../sys3/system-architecture.md), [ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md).
Tên/type dưới là ngữ nghĩa; không chọn JSON/binary IDL, socket endpoint, class hoặc thread.

## 1. Ownership và clock identity

Positioning là canonical owner của accepted fix, local reception time, history, receiver adapter và sink context.
GNSS source observation time khác owner reception time; caster/RTCM ingress được future NTRIP đóng khi nhận đủ complete frame đầu tiên tại TCU.
`MonotonicInstant = {host_boot_id: OpaqueId, clock_domain: MONOTONIC, mono_ns: uint64}`.
OpaqueId có representation <=64 UTF-8 bytes; comparison chỉ equality, không có thứ tự theo lexical/PID/time.
Hai process phải được deployment xác nhận cùng host boot và Linux monotonic domain; source ở laptop không được gửi laptop monotonic như TCU origin.
Trusted Positioning adapter pin complete-report ingress tại TCU **trước queue/auth/schema validation**; future NTRIP đóng first-complete correction ingress; UTC/processing/IPC receipt không thay origin.
Timestamp từ boot/clock khác hoặc future `mono_ns > evaluated_at` phải reject; không offset/normalize ngầm.
Mọi duration dùng monotonic; `age_ms = floor((now_ns-origin_ns)/1000000)`, nhưng deadline so bằng ns để không nới boundary.
`now >= origin+3000ms/2000ms/5000ms` là stale/expired tương ứng; không đợi timer callback.
Frame/profile/clock fields là assertions đã validate, không phải credential; quyền lấy từ authenticated binding tại POS-DP-002.

## 2. GNSS source report và accepted fix

| Field | Typed domain / semantics |
|---|---|
| contract_version | uint16, supported major1; reject incompatible version |
| source_instance / source_session | OpaqueId; current producer instance + sink-selected authenticated source session; restart/reconnect handshake lại |
| source_sequence | uint64 tăng nghiêm ngặt trong session; duplicate/lower không effect/time refresh; exhausted sequence đòi session mới |
| source_simulated | bool phải true trong POS-SIM-1; label không chứng minh GNSS/RTK hardware |
| fix_type | enum NO_FIX, STANDALONE, DGNSS, RTK_FLOAT, RTK_FIXED; unknown invalid |
| latitude_deg / longitude_deg | optional float64, finite [-90,90]/[-180,180]; usable report yêu cầu cả hai; NO_FIX được null cả hai |
| altitude_msl_m | optional float64 finite [-1000,20000]; usable report bắt buộc; altitude datum MSL của simulator, không chuyển ellipsoid ngầm |
| ground_speed_mps | optional float64 finite >=0; usable report bắt buộc, không suy speed từ tọa độ |
| source_utc | optional UTC sample `{unix_ms:int64, validity:VALID, synchronization:UNSYNCHRONIZED|SYNCHRONIZED}`; supported calendar1970..9999, không leap-second representation v1 |
| source_time_quality | enum NO_TIME, INVALID, VALID_UNSYNCHRONIZED, VALID_SYNCHRONIZED; matching optional UTC bắt buộc; sync là source-reported, không đặt system trust |
| satellites_used | optional uint8 [0,99], source-reported; không tự đặt theo fix type |
| hdop | optional float64 finite [0,99.9]; null nếu simulator không cung cấp |
| geoid_separation_m | optional float64 finite [-200,200]; null khi chưa biết; không lấy0 thay unknown |
| correction_age_s / station_id | optional float64 finite [0,999.9] / optional uint16 [0,4095]; source-reported auxiliary, không lấy local receive age thay correction age |
| source_observation_tag | optional UTF-8 <=64 bytes để reproducibility; không dùng làm freshness time |

Usable report là fix_type khác NO_FIX với required finite position/altitude/speed hợp lệ.
NO_FIX với optional numeric fields được cung cấp vẫn phải validate domains, nhưng current position/GGA luôn null; không tái dùng chúng như usable fix.
NO_FIX không có optional altitude/speed/UTC vẫn là valid source report. Null chỉ là missing, không đổi thành zero.
Malformed UTC/schema/numeric field làm toàn report INVALID; không cập nhật latest accepted report/last-valid time.
UTC `INVALID`/`NO_TIME` với source_utc=null là report hợp lệ; tọa độ vẫn usable nếu đủ điều kiện, GGA inputs không đủ UTC.
Trusted TCU adapter tự pin immutable `original_reception_at` khi report đã nhận đủ, trước queue/auth/session/sequence/schema validation; không nhận origin do caller/laptop payload tự khai.
Sau successful validation, owner chỉ accept report với mốc ingress đã pin; validation completion không tạo reception time mới.
Admission phải xảy ra khi `now < original_reception_at+1000ms`; tại/quá deadline reject DEADLINE_EXCEEDED, không thay accepted report/last-valid time, không gia hạn bằng dequeue/validation/retry.
Invalid input có counter/field error/last-input status và owner evaluation time riêng; không thành một accepted source sequence.
Mỗi accepted sequence chỉ có một reception time; retry duplicate không tạo origin mới.
Input adapter giữ tối đa hai encoded reports/2048 bytes; ingress-to-admission<1000 ms bao gồm queue/auth/validation; overflow/expiry drop có counter, không stamp accepted time mới.

## 3. Current, historical và observation snapshot

| Field | Typed domain / semantics |
|---|---|
| positioning_instance / state_revision | OpaqueId current runtime / uint64 strictly increasing within instance; wrap requires new instance |
| evaluated_at | MonotonicInstant; snapshot fields/reasons/ages tính nhất quán tại mốc này |
| active_profile_ref | `{store_id:OpaqueId, owner_target_revision:uint64, snapshot_digest:OpaqueId}`; actual runtime, không echo desired chưa apply |
| source_context | current source instance/session, source_link CONNECTED/DISCONNECTED/UNAVAILABLE, latest accepted sequence hoặc null |
| last_input_status / input_error | NONE/VALID/INVALID + optional typed code/field; malformed input không thay accepted fix |
| latest_report | nullable `{fix_type, source_simulated, source_time_quality, original_reception_at, accepted_at}`; accepted_at chỉ diagnostic processing time, không freshness; NO_FIX là valid report |
| position_freshness | UNAVAILABLE trước usable fix/current authority reset; FRESH khi last-valid age<3000ms; STALE khi age>=3000ms |
| position_usable | bool; true chỉ connected current source, latest accepted usable report và FRESH; false ngay khi NO_FIX/disconnect/reset |
| current_position | nullable usable fields + source context/original_reception_at; null khi position_usable=false; không nhúng history thay current |
| last_valid_position_age_ms | nullable uint64 origin age; retained same-boot history age có thể hiện khi current unusable, không cấp authority |
| reason | bounded enum NONE/NO_SOURCE/NO_USABLE_FIX/NO_FIX/STALE/SOURCE_DISCONNECTED/SOURCE_REPLACED/INVALID_LAST_INPUT/STOPPING |

`last_input_status=INVALID` có thể đi cùng current usable cũ trước hết3 s; accepted report/time không được refresh.
`latest_report.fix_type=NO_FIX`, `position_freshness=FRESH`, `position_usable=false` là hợp lệ: FRESH mô tả tuổi last-valid, không biến NO_FIX thành usable.
After source replacement, `position_freshness=UNAVAILABLE` tới usable sample mới; history vẫn có age nhưng là retired source.
`GetLastValidFix` trả `{historical:true, captured_positioning_instance, source_context, original_reception_at, age_ms?, fix}` hoặc HISTORY_UNAVAILABLE.
History tối đa một record RAM, không durable; Positioning restart xóa current/history. Source restart có thể giữ old history với retired marker.
Same-boot historical age không so với3 s để cấp current; khác boot thì age=null/CLOCK_DOMAIN_MISMATCH, không giả age0.
ObserveFix/SinkHealth phải dùng **atomic Get-and-Observe**: chọn full snapshot revisionR và cài successor fence cho current observation session tại cùng owner state-order boundary.
Mọi thay đổi liên quan tại boundary phải nằm trong snapshotR hoặc post-R successor, không có khoảng hở giữa Get riêng và Subscribe riêng.
Initial result chứa `{observation_session, positioning_instance, snapshot_revision:R, snapshot}`; mỗi full successor chứa cùng session/instance, `base_revision` và `state_revision:W>base_revision`.
Successor đầu có base_revision=R; sau đó base_revision bằng revision snapshot trước đã emit trên observation đó. Coalescing giữ base, chỉ thay full latest snapshot/W, vì vậy không cần replay từng intermediate change.
Client giữ applied revisionR: drop duplicate có W<=R; chỉ apply successor có base_revision=R. Sai base/session/generation hoặc không chứng minh được continuity phải explicit GAP/RESYNC_REQUIRED hoặc close, invalidate consumer cache authority và atomic resync.
Provider không được im lặng bỏ successor rồi tiếp tục như continuous; overload/transport uncertainty phải gap/close. Gap của Fix không tự đổi canonical source fix; gap của Sink không được giữ cached sink context như current authorization.
Initial response được charge vào <=8 in-flight read/Observe slots, mỗi response<=4096 bytes; một pending coalesced successor/observer<=4096 bytes giữ nguyên observer quota. Successor đến trước initial chỉ được hold trong bounded slot, không apply trước snapshot fence.
Cap8 observers tổng, mỗi người một snapshot<=4096 bytes; blocked>=1000 ms disconnect. Snapshot origin không đổi theo delivery/evaluation time.

## 4. GetGGAInputs — không tạo sentence trong slice này

Request chỉ read current context; optional expected instance/revision dùng phát hiện stale context, không lock source.
Result `READY` trả `{source_context, state_revision, source_simulated, original_reception_at, evaluated_at, latitude_deg, longitude_deg, altitude_msl_m, source_utc, reported_fix_type, satellites_used?, hdop?, geoid_separation_m?, correction_age_s?, station_id?}`.
READY chỉ khi current usable, same source context, age<3000 ms và source UTC validity VALID; UTC synchronization được giữ, không tự nâng trust.
Result `POSITION_UNUSABLE` hoặc `UTC_UNAVAILABLE` không có candidate; NO_FIX suppress ngay, kể cả history mới dưới3 s.
Optional auxiliary null được giữ nguyên; future builder phải có declared policy cho thiếu satellite/HDOP/geoid, không tự tạo giá trị.
Current source label được giữ; RTCM reception không được nâng reported_fix_type hoặc tự chọn GGA quality RTK.
Không có GGA sentence, checksum, talker ID, rounding/hemisphere codec hay5 s sender tại POS-SIM-1; các phần này gated future NTRIP SRS.
Vì chưa xây sentence, không có checksum golden vectors giả; vectors §8 chỉ kiểm tra typed API semantics.

## 5. CorrectionSink stream handshake và frame envelope

NTRIP App chưa implement; contract này là interface proposal cần POS-DP-003 và future NTRIP SRS adopt trước app code.
Future NTRIP giữ HTTP/chunking/RTCM parser + CRC24Q; Positioning sole owner receiver adapter, không hai process mở chung endpoint.

| Field / operation | Typed domain / validation |
|---|---|
| OpenCorrectionStream request | authenticated sender instance, supported contract, expected active profile, expected sink generation và shared clock/boot |
| OpenCorrectionStream result | sink-issued stream_context_id, authoritative current sender instance, caster_stream_generation, sink_generation, profile_ref, bound clock/boot, handshake_at |
| caster_stream_generation | New context được cấp/bind khi source caster stream/session bắt đầu lại; không đơn thuần client tự đổi nonce để reuse old data |
| stream_context_id | OpaqueId do sink cấp sau handshake; quyền vẫn dựa authenticated caller hiện hành; một active context |
| sink_generation | OpaqueId thay khi receiver disconnect/reset/reconnect, adapter reinitialize hoặc Positioning restart; không phải fd/PID |
| frame_id | uint64 strictly increasing trong stream; reject duplicate/obsolete; gaps được phép, không giữ unbounded dedup history |
| first_complete_ingress_at | Immutable MonotonicInstant do future NTRIP đóng khi frame đầu tiên đủ bytes tại local TCU; parser/IPC/retry không reset |
| frame_bytes | byte vector length6..1029; RTCM3 preamble0xD3, reserved6bits=0, 10-bit payload length0..1023 và total=payload+6 |
| upstream_validation | typed `{framing:VALID, crc24q:VALID, validator_instance:OpaqueId}` asserted by authenticated bound NTRIP; chưa là implementation chứng nhận CRC |
| frame context | Exact stream_context_id/caster_stream_generation/sink_generation/profile_ref/host_boot_id; mismatch reject, không rebind frame cũ |
| SubmitCorrectionFrame result | ADMITTED hoặc typed rejection; admission không là delivery receipt; queued frame có thể expiry/drop sau ACK |
| delivery report | Bounded latest status/counters, last delivered frame_id/origin/completed_at; DELIVERED chỉ khi complete handoff thành công trước deadline |

Payload body trống0 bytes được envelope validate ở boundary; nó không tự là valid RTCM message semantics hoặc correction có ích.
Sink validate preamble/reserved/declared length/context. Defensive CRC24Q check được phép nhưng stream parser/resync chỉ có future NTRIP owner.
Admit chỉ khi ingress>=handshake_at, same clock/boot, ingress<=now và now<ingress+2000 ms; ingress trước handshake phải drop dù frame mới được submit.
Frame identity/timestamp giữ immutable; unknown/timeout outcome không được client đổi ID/timestamp để tự replay.
Transport failure trả outcome ambiguous nếu đã submit; không replay. Correction là ephemeral, mất frame an toàn hơn gửi old backlog.
Sink sender-disconnect detection và revocation cần finite authenticated IPC session policy tại POS-DP-002; chưa phát hiện crash tức thì là giới hạn phải đo.
Khi disconnect được quan sát, revoke ngay/drop; trước phát hiện vẫn chịu original2 s expiry, không bảo đảm zero-latency crash detection.

## 6. Staging, handoff và generation transitions

Fixed split: future sender/parser/IPC<=32768 staged correction bytes, sink<=32768; tổng<=65536, không cấp65536 cho mỗi process.
Mỗi bucket <=32 frame slots; count fragments/in-flight encoded copies trong sender slots/budget, không tạo extra unbounded recv/Driver queue.
Mọi application-controlled userspace copy tính vào bucket sở hữu copy; sender reservation chỉ release khi byte copy của sender/IPC thật sự được release.
Sink deserialize copy phải reserve sink bytes trước allocate; sender copy chưa release và sink copy cùng tồn tại được charge cả hai bucket.
RTCM frame bytes count theo actual vector length; metadata/envelope overhead có budget riêng, không bị gọi miễn phí trong total RSS.
Overflow sink drop oldest **queued complete** frames tới đủ bytes/slot, count drop; không cắt ngang active frame chỉ để lấy quota.
Nếu executing frame/copies vẫn chiếm hết quota thì reject incoming RESOURCE_EXHAUSTED; active frame vẫn có deadline độc lập.
Every pending frame phải age<2000 ms; expiry/drop trước enqueue/dequeue/write progress. Không frame được ghi tiếp tại/quá expiry.
Complete handoff deadline là min(admission+100 ms, ingress+2000 ms) cho ready-sink profile; integration target ingress-to-complete<=200 ms với admission ingress age<=100 ms.
Adapter phải nonblocking/cancellable và dự trữ measured completion guard trước expiry; SWE.2 phải chứng minh final-byte bound, không bọc blocking write vô hạn bằng timer.
Nếu partial transmission không thể hoàn tất trong deadline: abort/close receiver connection, increment partial_interruption, revoke sink+stream và drop pending.
Receiver simulator phải discard incomplete frame khi connection reset; đã ghi một phần bytes không được report DELIVERED hoặc replay tail/frame.
No write tại/quá 2 s là acceptance criterion cần adapter evidence POS-DP-004; nếu không chứng minh được thì integration BLOCKED, không nới tuổi bằng IPC receipt.
No offline correction persistence; disk/RAM history/debug dump không được trở thành replay backlog.

| Transition | Identity invalidation / allowed next input |
|---|---|
| GNSS producer restart/disconnect | Source session/current fix authority invalid; receiver sink context không đổi chỉ vì GNSS source mất |
| Future NTRIP sender restart/disconnect | Revoke stream, drop sink pending; healthy receiver sink_generation giữ nguyên; new sender instance phải handshake, use only post-handshake ingress |
| Caster stream reconnect | Future NTRIP drop old parser/staging và close/reopen bound stream; sink assigns new stream generation, no old frame migration |
| Receiver disconnect/reset/reconnect | Revoke sink generation + bound stream, drop pending cả sender/sink theo contract; fresh sink + stream handshake, chỉ ingress mới |
| Positioning restart | New positioning/sink/source sessions; no current fix/RTCM recovery; new source report và correction handshake cần thiết |
| Active GNSS/sink config change | WAIT_RESTART; old runtime pinned tới authorized restart; new actual instance/profile không nhận queued old-profile frames |
| Observed STOPPING | Close mutation/admission, abort bounded handoff/drop pending, close exact adapters/cancel timers/subscriptions; no actual board power action |

Receiver invalidation notification là latest state có revision; lost event được phát hiện qua stream context reject/resync, không tin socket reconnect tự giữ generation.
Future sender phải discard pending khi sink context unknown/disconnected; không đợi old data hết hạn rồi migrate sang context mới.

## 7. Sink status và freshness authorities

`SinkStatus = {positioning_instance, state_revision, evaluated_at, profile_ref, sink_generation?, stream_context?, receiver_health, reason, pending_frames, pending_rtcm_bytes, counters, last_complete_delivery?, delivery_freshness, caster_session_state:UNMANAGED}`.
receiver_health: UNAVAILABLE/CONNECTING/READY/DEGRADED/STOPPING; healthy receiver không chứng minh fresh correction hoặc GNSS fix.
`last_complete_delivery={frame_id, first_complete_ingress_at, completed_at}`; delivery_freshness UNAVAILABLE trước delivery đầu, FRESH khi now-completed_at<5000 ms, STALE khi>=5000 ms.
Stream/sink authority loss invalidate current delivery freshness thành UNAVAILABLE; last delivery giữ historical để debug, không current proof sau reconnect.
`last_accepted_origin_age` nếu có chỉ mô tả frame envelope sink đã nhận; không chứng minh mọi valid RTCM đã được NTRIP nhận.
Future NTRIP authoritative `correction_receive_freshness` phải dựa local first-complete ingress của CRC-valid frame cuối và stale>=5000 ms; **khác** sink-delivery freshness.
Correction local receive/delivery age không phải RTCM GNSS observation epoch, không chứng minh correction còn hợp lệ về mặt RTK.
Caster session health do future NTRIP owner, Positioning luôn UNMANAGED; optional consumer-provided projection sau này phải ghi owner/evaluated_at/confidence và không thay canonical fix/sink fields.
Counters có24 tên cố định trong profile: accepted_reports, invalid_reports, duplicate_reports, source_resets, stale_transitions, fix_resyncs, admitted_frames, delivered_frames, invalid_frames, expired_frames, stale_context_frames, duplicate_frames, overflow_drops, disconnect_drops, stop_drops, partial_interruptions, stream_resets, sink_resets, auth_denials, oversize_rejections, observer_disconnects, overload_rejections, suppressed_logs, transport_failures.
Tất cả uint64 saturating, không wrap; không giữ per-frame unbounded results. Last frame status/counters không chứng minh exactly-once delivery khi reply loss.

## 8. Original typed vectors — planned NOT RUN

Vectors tự tạo cho dự án, không sao chép ISO/NMEA examples; numbers là test fixtures, không chỉ vị trí xe thật.
Mọi timeline dùng same boot B1/clock MONOTONIC, time tính ms; source S1/session Q1; valid source_sequence tăng trừ khi nêu khác.
Usable base U: simulated=true, STANDALONE, lat=10.125, lon=106.75, altitude_msl=12.5, speed=0, UTC unix_ms=1796467200000/VALID_UNSYNCHRONIZED; auxiliary=null.
Expected là specification vectors, chưa có code/parser/checksum execution evidence.

| Vector | Input / timeline | Expected typed result |
|---|---|---|
| PF-01 | Start t0 chưa report | Current position=null, freshness UNAVAILABLE, history unavailable, caster UNMANAGED |
| PF-02 | U seq1 accepted t1000; read t1500 | position_usable=true, age500, source UTC UNSYNCHRONIZED, original_reception1000; GetGGAInputs READY typed data |
| PF-03 | U seq2 lat=-90, lon=180, altitude=-1000, speed=0 at2000 | Accepted boundary, source marker unchanged; không claim physical GNSS/RTK |
| PF-04 | U seq3 lat=90.0001 hoặc speed=-0.1 tại2100 | INVALID_REQUEST field cause; last-valid reception2000 không đổi |
| PF-05 | U seq3 altitude=NaN hoặc longitude=Infinity | Invalid; không finite coercion/null fallback hoặc time refresh |
| PF-06 | NO_FIX seq3, position/altitude/speed=null tại2001 | Valid report; position=null immediately, freshness FRESH vì history age1, GGA POSITION_UNUSABLE, history origin2000 |
| PF-07 | Read t4999 rồi5000 sau PF-06 | History age2999 rồi3000; freshness FRESH rồi STALE, position_usable=false cả hai |
| PF-08 | U with UTC=null/time_quality=NO_TIME seq4 at5100 | Current usable; GGA UTC_UNAVAILABLE; UTC absence không NO_FIX |
| PF-09 | Equal U seq5 t6100 rồi duplicate seq5 t6200 | First refresh origin6100; duplicate error, origin6100 giữ nguyên |
| PF-10 | Replace source S2/Q2 t6201 rồi replay S1/Q1 | Current UNAVAILABLE; old history historical; old input rejected; new context cần fresh sample |
| PF-11 | U fully received tại TCU1000, queue/auth/validate/accept1900, read4000 | original_reception=1000, age3000, STALE/current unusable; không origin1900/age2100/FRESH |
| PF-12 | U fully received1000, admission tại2000 hoặc muộn hơn | DEADLINE_EXCEEDED; accepted report/time/history không đổi; dequeue không gia hạn1000ms window |
| PF-13 | ObserveFix boundary snapshotR khi NO_FIX commit, successor bị duplicate hoặc continuity mất | NO_FIX nằm trong initialR hoặc full successor baseR/W; position unusable không silently miss; duplicate W<=R ignored; unproven base GAP/close+resync |
| PC-01 | Current handshake t1000, complete length6 payload0 frame id1 ingress1001 submit1010 | Envelope structural boundary accepted nếu CRC assertion/integrity hợp lệ; không claim meaningful RTCM message |
| PC-02 | Complete frame length1029 declared payload1023, ingress1001 submit1010 | Maximum frame admitted nếu current context/capacity hợp lệ |
| PC-03 | Bytes length1030 hoặc header payload1023 nhưng bytes1028 | FRAME_INVALID/oversize before allocate/write |
| PC-04 | Frame ingress1001; submit3000 rồi3001 | Age1999 vượt admission guard nếu không đủ bounded completion time: DEADLINE_EXCEEDED/no write; age2000 FRAME_EXPIRED; không reset tại submit |
| PC-05 | Ingress trước handshake999; bootB2; future ingress1011 tại1010 | Từng trường hợp reject context/clock; no normalization |
| PC-06 | Receiver disconnect1020; reconnect1100; old frame ingress1015 với new sink ID tự sửa | Reject; old frame không được migrate; new handshake yêu cầu ingress>=handshake |
| PC-07 | Incomplete write sát ingress+2s hoặc hết local100ms | Abort/reset generation, partial_interruptions++, drop pending, no DELIVERED/replay |
| PC-08 | Last complete delivery t1100, read6099/6100 | FRESH tại4999ms, STALE tại5000ms; receiver có thể READY, fix type không đổi |
| PC-09 | Sink32KiB full bởi queued complete frames và một executing frame | Drop oldest queued complete/count để fit; executing không evict; nếu vẫn thiếu reject |
| PC-10 | Sender32768 + sink32768 staged bytes, request thêm1byte copy | Aggregate cap reached; reject/drop before allocation; không cho mỗi bên64KiB |
| PC-11 | ObserveSinkHealth snapshotR đúng lúc receiver disconnect/revoke sink generation | Invalidation nằm trong snapshotR hoặc fenced successor baseR/W; cached old sink context không được giữ như current |
| PC-12 | Coalesce receiver READY->UNAVAILABLE trong pending full successor; mất base revision hoặc session đổi | Latest full UNAVAILABLE được apply khi base khớp; nếu không chứng minh continuity thì GAP/RESYNC_REQUIRED hoặc close, không silent continuation |

Raw RTCM CRC golden vectors và GGA sentence/checksum vectors thuộc future parser/builder implementation slice; không dùng opaque placeholder làm “known good” byte vector.
Vectors complete-frame ở trên validate typed length/context/age, không thay CRC24Q algorithm verification của future NTRIP.
