# SYS.2 — Platform, lifecycle và connectivity requirements v0.1

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

Status: Proposed engineering specification, author: platform agent, 2026-11-18. Chưa baseline, chưa user review từng giá trị, chưa kiểm chứng trên BBB. Nguồn stakeholder: [SYS.1](../sys1/stakeholder-requirements.md). File này đặc tả hành vi bên ngoài; service/process/IPC và cơ chế Linux cụ thể thuộc SYS.3/SWE.2.

## 1. Agreement, engineering default và môi trường xác minh

**Agreement từ user:** ignition và nguồn độc lập; power loss không có thời gian cleanup; readiness/health tách biệt; Wi-Fi ưu tiên, cellular fallback; phải đổi interface/route Linux thật; lỗi endpoint riêng không đồng nghĩa lỗi mạng; CLI trước, config có validation/persistence; lỗi và tài nguyên có giới hạn. Không mua phần cứng bổ sung, không cắt điện BBB thật.

**Engineering defaults được chọn để hoàn thiện spec:** mọi con số bên dưới là đề xuất cho mô hình học tập. Chúng phải được đo và review trước khi tuyên bố đạt; nếu vượt budget, cập nhật requirement có rationale, không sửa ngầm hoặc ghi test Pass. Mốc thời gian dùng monotonic. Cấu hình test chuẩn chạy tối đa 4 ECU giả lập, 8 latest-state consumers, 3 vehicle signals hiện hành và các workload ứng dụng cấu hình trong spec tương ứng. Test normal không gồm fault injection/stress.

Các deadline chỉ áp dụng khi dependency và endpoint do test harness kiểm soát đang sẵn sàng. Không cam kết mạng Internet/caster ngoài có cùng latency hoặc availability. Môi trường thiếu quyền virtual networking phải báo test `BLOCKED`, không thay route thật bằng đổi nhãn trong test rồi gọi là Pass.

Implementation disposition tại `9d6f645`: Connectivity có scoped Linux adapter và explicit policy fixture; Power/Vehicle có source/read/Observe/expiry behavior. [SYS.3 allocation](../sys3/implementation-allocation.md), [core design](../swe2/core-services-architecture.md) và [verification](../verification/core-services-verification.md) chỉ rõ covered clauses. Actual Linux/UbuntuBBB acceptance BLOCKED, Config preference adoption và Lifecycle/Health runtime deferred. Các targets ở dưới giữ nguyên; SetPreference chưa có provider không được coi là SYS-NET-009 đã đạt.

## 2. Lifecycle, mode và nguồn

| ID | Yêu cầu hệ thống | STK | Verification |
|---|---|---|---|
| SYS-LC-001 | Khởi động phải có thể quan sát lifecycle `STARTING/RUNNING/STOPPING/STOPPED/FAILED`, readiness `READY/NOT_READY` kèm reason và health `UNKNOWN/OK/DEGRADED/FAULT` của từng capability; ba thuộc tính độc lập | 003/004/019 | V-LC-01 |
| SYS-LC-002 | Trong 10 giây từ khi start thành công workload OS, CLI local phải trả status/config error; dependency ngoài không sẵn sàng không được giữ toàn bộ local control interface im lặng. READY chỉ công bố sau validate config và thiết lập tài nguyên bắt buộc của capability | 004/019 | V-LC-01 |
| SYS-LC-003 | Chỉ chặn chức năng phụ thuộc dependency thiếu/lỗi. Vehicle Data read API có thể READY trước sample đầu; dữ liệu vẫn UNAVAILABLE. Mất broker/caster không ngăn CAN ingest hoặc diagnostic local có transport hợp lệ | 004/007 | V-LC-02 |
| SYS-LC-004 | Operating context công bố `INITIALIZING`, `ACTIVE`, `PARKED`, `STANDBY`, `PREPARING_STOP`, `STOPPED`. Sau init có ignition hợp lệ: OFF→PARKED, ACC/ON/START→ACTIVE. Chưa từng biết ignition→STANDBY | 003/004 | V-LC-03 |
| SYS-LC-005 | Nếu ignition từng biết rồi trở nên invalid/stale, giữ last-known operating mode cùng `ignition_authoritative=false` và reason; không tự chuyển toàn hệ thống STANDBY hoặc dừng workload. Từng capability áp dụng eligibility riêng theo SYS.2 của nó. Sample hợp lệ mới phục hồi authoritative state | 003/004 | V-LC-03 |
| SYS-LC-006 | Mỗi thay đổi ignition value/quality, operating mode, configuration-applied hoặc dependency readiness phải quan sát được; capability mới bắt đầu/reconnect lấy được context hiện tại, không chỉ sự kiện tương lai. Không yêu cầu mọi sample là event | 003/004/018 | V-LC-04 |
| SYS-LC-007 | Yêu cầu software stop khi còn nguồn: báo PREPARING_STOP, từ chối công việc mới cần execution, cho capability dừng và hoàn tất lưu bền vững theo nghiệp vụ trong tổng deadline 5 giây. Hết deadline báo forced-stop reason; không chờ mạng vô hạn. Chỉ kết quả lưu thành công mới được gọi durable | 003/004/014 | V-LC-05 |
| SYS-LC-008 | Power-loss injection là abrupt termination của TCU workloads, không graceful stop. Không bảo đảm flush, kết quả gửi cuối hoặc dữ liệu chưa committed. Khi restart, current operational signal không phục hồi như fresh; persisted records kiểm tra tính toàn vẹn và jobs xử lý theo diagnostic recovery spec | 003/014/020 | V-LC-06 |
| SYS-LC-009 | Source power `LOST` và ignition `OFF` là hai input độc lập. Test harness không cắt điện/reboot BBB; phục hồi power của mô hình có thể start lại workload. Test ECUReset không được trigger lifecycle reset của TCU | 001/003/012 | V-LC-06 |

`PREPARING_STOP` là tên được đề xuất để tránh nhầm power-off thực với cleanup khi còn nguồn. Trước baseline cần đồng bộ vocabulary này trong SYS.3; không diễn giải mode như một session UDS. SYS-LC-005 là engineering decision **thay thế proposal cũ stale→global STANDBY**, chưa có user acceptance riêng cho lựa chọn giữ last-known mode.

### Kịch bản lifecycle

- Normal: start → config hợp lệ → status local → ignition sample hợp lệ → ACTIVE/PARKED; capability readiness độc lập.
- Dependency lỗi: adapter nguồn unavailable → các signal chưa có/stale, capability nhận lỗi cụ thể; cloud mất không restart CAN pipeline.
- Software stop: admission đóng → in-flight work có deadline → durable ack nếu có → dừng; kết nối ngoài không giữ stop vô hạn.
- Power loss: kill workload không cleanup → restart → kiểm tra records; không suy diễn ECU chưa thực thi request đang dở.

## 3. Connectivity và route/interface Linux

| ID | Yêu cầu hệ thống | STK | Verification |
|---|---|---|---|
| SYS-NET-001 | Trong test phải có hai đường Linux phân biệt được, nhãn Wi-Fi/cellular giả lập, mỗi đường có interface/address/routing reachability thực. Báo selected path, interface, address, reason và connection generation. Không cần radio/modem thật | 001/005/006 | V-NET-01 |
| SYS-NET-002 | Interface link, IP/route readiness, path reachability và endpoint MQTT/NTRIP reachability là trạng thái riêng. `NETWORK_AVAILABLE` không đồng nghĩa broker/caster sẵn sàng | 004/006 | V-NET-02 |
| SYS-NET-003 | Path reachability kiểm tra tới hai probe targets do test harness kiểm soát: mỗi 1 giây, mỗi lần timeout 500 ms; ít nhất một target thành công là path reachable. Ba vòng liên tiếp cả hai thất bại đánh dấu path unhealthy; link-down/route mất đã quan sát được thì đánh dấu ngay | 005/006/020 | V-NET-02 |
| SYS-NET-004 | Mặc định chọn Wi-Fi reachable, fallback cellular khi Wi-Fi unhealthy. Nếu không path reachable thì selected path=NONE, báo unavailable; tiếp tục local workloads. Wi-Fi phục hồi cần 30 giây liên tục reachable mới chuyển lại từ cellular; thất bại trong khoảng này reset timer | 005/007 | V-NET-03 |
| SYS-NET-005 | Sau quyết định chọn path, route/interface effective dùng bởi outbound app traffic phải phản ánh path mới trong 2 giây trên mạng test. Thay đổi phải quan sát bằng route query cùng packet/connection trace, không chỉ log label | 006 | V-NET-01/03 |
| SYS-NET-006 | Route policy cho external MQTT/NTRIP không được phá route tới in-vehicle CAN/Ethernet/DoIP/SOME-IP peers hoặc đường quản lý BBB. Test thay đổi route trong phạm vi cô lập đã chuẩn bị, không sửa default route host tùy tiện | 006/011/017 | V-NET-04 |
| SYS-NET-007 | Khi effective path đổi, công bố generation mới và trạng thái hiện tại trong 500 ms sau route effective. Các app tự quản lý session reconnect; không cam kết giữ TCP session cũ hoặc packet không mất | 006/007 | V-NET-03 |
| SYS-NET-008 | Một broker/caster endpoint lỗi hoặc auth bị từ chối không tự trigger đổi default path nếu path probes vẫn healthy. Endpoint status thuộc app; app retry có backoff và báo reason | 006/007 | V-NET-05 |
| SYS-NET-009 | CLI được phép chọn preference `wifi-first` hoặc `cellular-first` qua config validated; path không usable vẫn không được chọn chỉ do preference. Forced-path test override phải phân biệt với normal policy và có audit | 005/018/019 | V-NET-06 |
| SYS-NET-010 | Sau resume/restart, selected/effective path phải được đối chiếu lại với OS; không lấy persisted selected-path làm sự thật. Không có mạng vẫn phải báo trạng thái local trong startup budget | 004/007/020 | V-NET-07 |
| SYS-NET-011 | Mỗi app có recovery deadline của chính nó; connectivity report phải chứa thời điểm failure detected, path decision, effective route và reason để tách thời gian network với protocol reconnect | 007/019 | V-NET-03 |

Probe targets là fixture, không tự chọn public DNS/caster bất kỳ làm chứng cứ Internet khỏe. Hai probe target cùng lỗi có thể là failure của fixture; test phải ghi fault domain. Default route đổi không buộc TCP cũ đổi local source address; test app recovery phải tạo kết nối mới khi cần. SYS.3 chọn cơ chế virtual networking, privilege boundary và quyền route owner duy nhất.

## 4. Configuration

| ID | Yêu cầu hệ thống | STK | Verification |
|---|---|---|---|
| SYS-CFG-001 | CLI đọc schema version, desired/persisted/applied revision, giá trị không nhạy cảm đang áp dụng, change status và reason. Secret chỉ hiển thị reference hoặc redaction, không echo plaintext | 018/019 | V-CFG-01 |
| SYS-CFG-002 | Mỗi parameter có type/range, owner capability, sensitivity và apply policy `HOT` hoặc `RESTART_REQUIRED`. Parameter không biết/sai type/range bị từ chối có lỗi trước khi áp dụng; không thay config hợp lệ trước | 018 | V-CFG-02 |
| SYS-CFG-003 | Update có request ID, expected revision và kết quả rõ. Expected revision không khớp trả `CONFIG_CONFLICT`; không âm thầm ghi đè thay đổi đồng thời. Validation đơn giản trả kết quả trong 1 giây ở tải chuẩn | 018/019 | V-CFG-03 |
| SYS-CFG-004 | Persist thành công mới báo `PERSISTED`; apply thành công mới báo `APPLIED`. Storage/apply lỗi giữ last-known applied revision, báo desired/persisted có thể khác applied. Restart-required không được giả báo đã hot-apply | 018/020 | V-CFG-04 |
| SYS-CFG-005 | Một change set chỉ áp dụng phạm vi owner/business được công bố. Nếu nhiều owner, trả outcome riêng từng owner và trạng thái PARTIAL khi có; không cam kết transaction toàn hệ thống. Owner mô tả cách xử lý job đang chạy và config event trong spec của nó | 018 | V-CFG-05 |
| SYS-CFG-006 | Khi startup không có config user, dùng versioned safe defaults và ghi rõ nguồn. File/config invalid không âm thầm dùng endpoint khác; báo NOT_READY cho capability bị ảnh hưởng. Persisted revision hợp lệ trước được giữ để operator phục hồi | 004/018 | V-CFG-06 |
| SYS-CFG-007 | Endpoint/auth/transport settings mặc định `RESTART_REQUIRED` cho capability sở hữu; sampling/publish period và preference mặc định HOT nếu owner spec cho phép. Thay đổi không tự restart toàn TCU | 018/020 | V-CFG-04 |

Quy tắc owner-specific ưu tiên hơn ví dụ generic ở SYS-CFG-007. No global apply transaction được chọn để không áp một policy lên mọi business; thay đổi qua event là khả năng quan sát, không phải bằng chứng owner đã apply.

## 5. Observability, time, security và resource envelope

| ID | Yêu cầu hệ thống | STK | Verification |
|---|---|---|---|
| SYS-OPS-001 | CLI status query trả trong 1 giây ở tải chuẩn, bao gồm version build/config, lifecycle/readiness/health+reason, network path và capability-specific counters. Một capability chưa đáp ứng phải báo unknown/timeout thay vì treo query vô hạn | 004/019 | V-OPS-01 |
| SYS-OPS-002 | Mỗi capability báo heartbeat/progress tối đa mỗi 2 giây; sau 6 giây không có report, health aggregator báo UNKNOWN/UNRESPONSIVE. Heartbeat không thay readiness hoặc bằng chứng xử lý nghiệp vụ đúng | 004/019/020 | V-OPS-02 |
| SYS-OPS-003 | Logs có UTC nếu sẵn sàng, monotonic-relative time, capability, severity, reason và correlation/request ID khi có. Payload/password/token/private key/seed-key secret không xuất plaintext; invalid-input floods phải được rate-limit, giữ counter tổng | 010/019 | V-OPS-03 |
| SYS-OPS-004 | Mọi deadline/backoff/age dùng monotonic; UTC chỉ phục vụ external timestamps, kèm `UNSYNCHRONIZED/SYNCHRONIZED` theo trạng thái time source được tin cậy. Không suy từ timestamp trông hợp lệ thành synchronized | 020 | V-OPS-04 |
| SYS-OPS-005 | Clock UTC nhảy ±1 giờ không đổi kết quả timeout/freshness/retry deadline đang chạy. Sau restart monotonic epoch mới phải được phân biệt, không so trực tiếp age với epoch cũ | 002/020 | V-OPS-04 |
| SYS-OPS-006 | Internal control/fault injection dùng typed API không authentication/role ACL theo user IPC profile; native owner-session, schema/size/deadline/generation/domain checks vẫn bắt buộc. External remote-command source/device/auth policy là scope riêng khi triển khai app | 010/019 | V-SEC-01 |
| SYS-OPS-007 | MQTT ngoài isolated test profile phải dùng TLS với server identity validation; không tự fallback plaintext hoặc bỏ certificate check. Caster secret chỉ gửi trên encrypted transport; nếu caster không hỗ trợ TLS thì dùng mountpoint anonymous hoặc báo unsupported secure-auth, không tự gửi credential plaintext | 010/015/019 | V-SEC-02 |
| SYS-OPS-008 | External secrets dùng reference/runtime secret file ngoài tracked config, không ghi vào Git/log. Internal IPC không yêu cầu secret/credential; simulation profile phải tách fake input/effect khỏi verified Linux route, không tự đổi external TLS policy | 010/019 | V-SEC-03 |
| SYS-OPS-009 | Proposed envelope tải chuẩn trên BBB: tổng RSS workloads TCU ≤256 MiB, CPU trung bình ≤60% một core trong cửa sổ 60 giây, excluding OS/laptop simulators; log persistent quota 32 MiB, business-data quota tổng 128 MiB. Đo thực tế ghi version và tải | 020 | V-RES-01 |
| SYS-OPS-010 | Mỗi business có quota/admission/drop behavior riêng trong budget tổng; diagnostic request quá tải bị reject với lỗi, không tự map sang NRC. Chạm quota không làm disk host đầy hoặc app khác mất quota đã cấp; lỗi ghi phải quan sát được | 009/013/020 | V-RES-02 |
| SYS-OPS-011 | Consumer/request payload quá giới hạn phải bị reject trước unbounded allocation. Default local control payload tối đa 64 KiB; app-specific protocol payload limits nhỏ hơn hoặc lớn hơn phải công bố trong app spec và nằm trong tổng budget | 010/020 | V-RES-03 |
| SYS-OPS-012 | Crash recovery tối đa 3 automatic restart trong 60 giây cho cùng capability, sau đó giữ failed và báo local operator; không restart liên tục tiêu CPU/log. Dependency phục hồi cho phép operator explicit retry | 004/020 | V-OPS-05 |
| SYS-OPS-013 | Test harness tạo/reset known scenario state, config revision và faults; lưu seed/input, expected/actual, build/config revision, clock/network fixture và artifact logs để tái lập. Reset xóa dữ liệu chỉ được phép trong sandbox test có xác nhận phạm vi | 001/019/020 | V-TEST-01 |

Resource envelope là **target được chọn, chưa được đo trên BBB**, không phải bằng chứng feasibility. HDD/SD endurance chưa được tối ưu trong scope học tập; kiểm thử mất nguồn dùng process termination và storage fault injection, không tuyên bố tương đương cắt điện vật lý. Nếu app data quotas cộng lại vượt 128 MiB, integrator phải điều chỉnh allocation/spec trước baseline thay vì gọi tổng budget đạt.

## 6. Verification catalogue

| Scenario | Procedure / expected outcome |
|---|---|
| V-LC-01 | Start healthy và invalid-config profiles; status trả trong 10s, readiness/reason đúng, không fake READY |
| V-LC-02 | Kill broker/caster/adapter từng cái; local independent capability vẫn phục vụ, dependency lỗi quan sát được |
| V-LC-03 | Startup không ignition; gửi ON, invalid, ngừng tới stale, gửi OFF; mode/authoritative state đúng, không global stop do stale |
| V-LC-04 | Subscriber theo dõi context, reconnect lúc mode/config đổi; lấy current context, không giữ snapshot cũ mãi |
| V-LC-05 | Software stop khi job hoạt động và network mất; admission đóng, stop ≤5s, timeout/forced reason rõ |
| V-LC-06 | Abrupt kill ở các điểm commit; restart không có fresh cache giả, durable records hợp lệ, không cleanup guarantee |
| V-NET-01 | Hai interface Linux/paths thật; trace outbound connections trước/sau đổi route chứng minh path thay đổi |
| V-NET-02 | Link up nhưng route mất; một probe target lỗi; cả hai lỗi; broker-only failure: các trạng thái không bị gộp |
| V-NET-03 | Wi-Fi fail→cellular; Wi-Fi flap; stable 30s→return; đo failure/decision/effective-route và app reconnect riêng |
| V-NET-04 | Trong lúc failover, management connection và in-vehicle Ethernet peers vẫn reachable |
| V-NET-05 | Broker down/caster auth denied nhưng probes good: default route không đổi vì endpoint đó |
| V-NET-06 | Đổi preference qua validated config; invalid preference reject; forced test path được audit |
| V-NET-07 | Restart với persisted path không còn tồn tại; đối chiếu OS và chọn path usable, local status vẫn trả |
| V-CFG-01..06 | Read/redaction; invalid fields; stale expected revision; persistence/apply failure; multi-owner partial; invalid startup config; mọi outcome theo từng requirement |
| V-OPS-01..05 | Slow capability status, heartbeat loss, log flood/secret pattern scan, UTC jump, crash loop; không treo toàn CLI hoặc unbounded retry |
| V-SEC-01..03 | Internal CLI không cần credential; wrong owner/schema/deadline reject. External certificate/TLS/secret tests chờ app increment, không đổi thành internal auth tests |
| V-RES-01..03 | Chạy tải chuẩn ≥10 phút đo RSS/CPU; từng queue/disk quota đầy; malformed/oversized input; admission/drop outcome đúng business |
| V-TEST-01 | Chạy hai lần cùng seed/config/fault schedule; business outcomes xác định, thời gian so bằng tolerance đã cấu hình |

Catalog trên là system verification intent, chưa có full-campaign acceptance cho từng V-case. Scoped native/state results đã có ở [core verification](../verification/core-services-verification.md), [diagnostic verification](../verification/ipc-correction-verification.md) và [strategy](../verification/strategy.md). Không gán PASS cho cả system case từ vài unit/IPC assertions; actual Linux proof và target resource/timing campaigns còn BLOCKED/planned. Runs phải lưu exact revision/environment/số đo; external caster integration không thay deterministic evidence.
