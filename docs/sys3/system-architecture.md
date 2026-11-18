# SYS.3 — TCU system architecture v0.1

Status: **Proposed by agents for review**, 2026-11-18. Không phải baseline hoặc ASPICE assessment. User đã giao các agent hoàn thiện spec/design; các lựa chọn mới dưới đây không được ghi là user đã Accepted.

Inputs: [SYS.1](../sys1/stakeholder-requirements.md), [Vehicle Data](../sys2/vehicle-data.md), [platform requirements](../sys2/platform-requirements.md), [application requirements](../sys2/application-requirements.md). Tài liệu này thay vai trò kiến trúc hiện hành của [architecture inputs](architecture-inputs.md); giữ inputs để truy vết.

## 1. Boundary và allocation

**System of interest:** TCU learning system trên BBB/Ubuntu gồm application software và Linux runtime đã cấu hình. Laptop/Ubuntu cung cấp broker, consumer/CLI, ECU/GNSS generators và test orchestration; các simulator đặt cùng kernel BBB khi protocol đòi điều đó vẫn là external test equipment, không trở thành production capability.

Đã được user xác nhận: ba layer; external signal/data giả lập; Linux đổi route/interface thật; CAN và SOME/IP độc lập; ECUReset chỉ response simulation; caster test ngoài; không cắt điện/reboot BBB thật. Agent chọn: deployment/process sơ bộ, IPC profile, topology, quota allocation, recovery protocol. Lựa chọn này có thể thay sau đo và review impact, không làm thay stakeholder need.

| Element | Allocation / sở hữu | Ngoài trách nhiệm |
|---|---|---|
| TCU vehicle capability | CAN receive/decode, state và quality; latest-state API | Không hợp nhất CAN với SOME/IP |
| TCU SOME/IP capability | Consume ECU test method/events, expose service riêng | Không dùng CAN làm transport cho SOME/IP |
| TCU positioning capability | GNSS input parsing, fix state, NTRIP session, RTCM forwarding | Không tính nghiệm RTK, không điều khiển GNSS hardware thật |
| TCU diagnostic capability | Job/admission/dedup, UDS client và transport selection | Không mô phỏng reset vật lý ECU; không làm ECU firmware |
| TCU cloud capability | MQTT sessions, telemetry outbox, command routing, result transmission | Không sở hữu ECU session hoặc thực thi lại diagnostic jobs |
| TCU platform capability | Config registry, lifecycle policy, aggregated health | Không thay mọi business quyết định khi config/ignition thay đổi |
| TCU connectivity capability | Quan sát interface/path, lựa chọn route, generation event | Không proxy MQTT/NTRIP packet hoặc chọn route vì riêng một caster lỗi |
| Linux runtime | Netdev, route/socket, SocketCAN/ISO-TP, process supervision, journald/time sync | Không cung cấp nghiệp vụ UDS/MQTT |
| External test equipment | Scenarios, known vectors, faults, broker/caster fixture, observations | Không được tính là TCU feature chỉ để acceptance test pass |

Diagrams: [context/deployment](diagrams/context-deployment.puml), [logical components](diagrams/logical-allocation.puml), [network topology/failover](diagrams/network-failover.puml), [vehicle synchronization](diagrams/vehicle-synchronization.puml), [diagnostic job](diagrams/diagnostic-job.puml), [lifecycle](diagrams/lifecycle.puml).

## 2. Logical three-layer architecture

**Hardware-facing / adaptation:** CAN interface, GNSS byte input/correction sink, Linux netdev/routing observation/control, ignition/power simulation adapter. Vì thiết bị ngoài đều giả lập, không thêm modem AT/QMI hay Wi-Fi association implementation giả như có hardware. Contract capability giữ chỗ cho adapter thật sau này.

**Platform/Core:** signal state/quality, connection policy, lifecycle/health/config, diagnostic job state, persistent queue primitives và time abstractions. Persist/log/time primitives thường là libraries hoặc OS facility, không mặc định daemon.

**Application:** telemetry/command MQTT, NTRIP session, UDS client workflow, SOME/IP services. Một process có thể chứa module ở nhiều layer nhưng dependencies đi qua internal contracts; process boundary không thay thế layer.

OS networking sockets được ứng dụng dùng trực tiếp. Connectivity là control plane; data plane là Linux routing. Event chỉ thông báo sự kiện có version/context; business owner tự quyết định apply/continue/reject và báo outcome.

## 3. Deployment view — candidate SWE.2 allocation

Đây là phương án để kiểm chứng SYS.3 allocation, **không tuyên bố software architecture SWE.2 đã review xong**. SYS.3 không bắt buộc 15 process; SYS.1 chưa chốt con số. Chọn 7 process nhẹ vì ownership/lifecycle/failure isolation rõ, tránh daemon wrapper cho từng thư viện.

| Candidate process | Owned modules/state | Local persistence | Privilege |
|---|---|---|---|
| `platformd` | Lifecycle/config/health aggregation, registry; CLI management | Config versions, applied/pending status | Không CAP_NET_ADMIN; không tùy ý kill systemd bằng API ngoài |
| `connectivityd` | Network policy, route generation và selected-path status | Policy/applied generation metadata nếu cần | CAP_NET_ADMIN chỉ trong test namespace được cấp; không chạy toàn bộ app root |
| `vehicled` | CAN adapter, decoder, CAN signal latest state | Không bắt buộc persist current values; history tách riêng | Quyền SocketCAN theo runtime |
| `someipd` | SOME/IP client/server, own signal state/subscriptions | Không chia sẻ DB với vehicled | Socket/multicast access trong vehicle test network |
| `positioningd` | GNSS parser/state, NTRIP client, correction sink modules | Config reference; không lưu RTCM backlog | GNSS test endpoint quyền riêng |
| `diagnosticd` | Admission/dedup, ECU sessions, UDS client, ISO-TP/DoIP adapters | Job/result store 8 MiB, bounded | CAN/TCP permissions, không API cắt nguồn |
| `telemetryd` | MQTT connection, telemetry/event outbox, command ingress | Telemetry 16 MiB, events 8 MiB | Outbound TLS credentials read-only |

Gom GNSS và NTRIP trong positioningd là isolation tradeoff: cùng positioning workload nhưng module API tách để sau này chia process nếu cần. Diagnostic transports không tạo gateway process trước khi có client thứ hai cần chia sẻ. CLI và test harness là tool ngoài, không daemon TCU thứ tám.

Systemd units restart từng process với backoff; dependencies readiness mềm qua interface, không dùng chuỗi `Requires=` khiến mất mạng dừng toàn hệ thống. OS supervisor khác product lifecycle. Supervisor và platformd nếu lỗi vẫn giữ journald + systemd status làm đường quan sát dự phòng.

## 4. Interfaces và ownership

Profile IPC agent chọn: Unix domain `SOCK_SEQPACKET` cho request/response và latest-state subscription. Envelope: `schema_major=1`, message type, request/correlation ID, producer boot ID, optional revision; response có status/reason. Payload UTF-8 JSON, giới hạn frame 64 KiB, decode validation trước dispatch. Unknown major bị từ chối; unknown optional field bỏ qua. Schema chính xác và code generation là SWE.2/interface design follow-up, không cần tự viết framework trước.

| Interface | Producer/owner → consumers | Contract / failures |
|---|---|---|
| IF-CAN-SIGNAL | Scenario generator → vehicled | SocketCAN `vcan0`, mapping profile có version; malformed frame không sửa arbitrary signal |
| IF-VD-STATE | vehicled → telemetryd/CLI | Snapshot/read+subscribe, split quality, receive age, boot/revision, resync on gap; latest-state không lossless history |
| IF-SIP | ECU simulator ↔ someipd ↔ consumer simulator | UDP/TCP SOME/IP + SD; IDs/version/events thuộc app test profile; source namespace khác CAN |
| IF-GNSS | Generator → positioningd | PTY byte stream local hoặc explicit TCP test adapter; receive timestamp ghi ở TCU, no silent historical replay |
| IF-RTCM | positioningd → receiver sink simulator | Ordered byte stream, bounded forwarding, current correction only; sink failure không đẩy backlog cũ sau reconnect |
| IF-NTRIP | positioningd ↔ external test caster | Configured endpoint/mountpoint/auth/GGA; DNS/TLS/auth/stream failure báo riêng network state |
| IF-NET | connectivityd → apps/platformd | Availability, selected logical path, actual ifindex/routes, generation, reason; app owns session reconnect |
| IF-LIFECYCLE | platformd ↔ business capabilities | Mode/request generation, per-business outcome; no guaranteed ACK after power loss |
| IF-CONFIG | platformd ↔ config owner | Validate/stage/apply/result with version; owner báo actual version hoặc rejected/restart-required; owner-specific config policy ưu tiên generic examples, không ép global transaction |
| IF-DIAG-JOB | telemetryd/CLI → diagnosticd | Command/job identity + target/operation; auth context kiểm tra, bounded admission; busy là API error không tự gán NRC |
| IF-DIAG-RESULT | diagnosticd → telemetryd | Durable job/result identity, pending transmission, broker-handoff receipt và explicit application acknowledgement; PUBACK không giải phóng result |
| IF-UDS-CAN | diagnosticd ↔ ECU response simulator | UDS over Linux ISO-TP/SocketCAN; simulator cùng kernel khi dùng vcan |
| IF-UDS-IP | diagnosticd ↔ ECU response simulator | UDS over DoIP/TCP; target identity vs IP routing tách riêng |
| IF-MQTT | telemetryd ↔ broker/backend | MQTT 5 QoS1/TLS profile; reconnect/dedup/application semantics theo SYS.2 |
| IF-HEALTH | processes → platformd/CLI | Lifecycle/readiness/health + reason/generation/applied config, timestamps; no secrets |

CAN raw socket/filter riêng cho vehicled và ISO-TP socket cho diagnosticd là hợp lệ; không ép mọi frame qua vehicled. CAN socket ownership không đồng nghĩa độc quyền toàn bus. ECU simulator handles response scenarios, không tự reset process khi nhận `0x11`.

Stores chỉ một business owner ghi. Telemetryd không sửa DB diagnosticd; broker-handoff receipt và authorized application ack đi qua IF-DIAG-RESULT. PUBACK chỉ ghi sent-to-broker; explicit `(job_id,result_id)` ack từ backend/operator mới đánh dấu application-acknowledged cho phép release, hoặc hết TTL 7 ngày theo spec. Dedup tombstone vẫn giữ đến cuối retention. Diagnostic admission dành đủ dung lượng kết quả trước ACK accepted theo SYS.2; storage exhaustion trả error có context. Không share SQLite writable DB giữa process.

## 5. Snapshot/subscription và backpressure

Producer có `boot_id` mới khi runtime khởi tạo; revision tăng theo meaningful state change. Subscription handshake cấp snapshot tại revision R và stream sau R theo một operation logic nhất quán, tránh snapshot/subscribe gap. Không cần lưu mọi sample; repeated valid same-value chỉ refresh receive time, state age tính khi đọc.

Subscription buffer bounded/coalescing. Consumer quá chậm hoặc revision continuity không bảo đảm nhận `RESYNC_REQUIRED` nếu có thể gửi; nếu connection bị đóng thì reconnect tự là dấu hiệu resync. Không được làm ingest chờ consumer. Producer restart buộc consumer hủy assumptions/cache cũ và sync; stale signal data không được persist rồi quảng cáo FRESH.

Định dạng boot/revision và seqpacket là lựa chọn thiết kế đề xuất, không sửa semantic requirements. Notification latency và per-consumer limits lấy SYS.2 budgets; implementation phải đo dưới load có slow consumer.

## 6. Linux failover topology và quan sát

Tạo `tcu-ns` trên BBB: hai veth `wifi-sim0`, `cell-sim0`, mỗi interface nối một gateway namespace (`wifi-gw`, `cell-gw`). Một veth thứ ba `vehicle0` nối host để tới fixture in-vehicle, không chịu policy failover WAN. Gateway namespace forward/NAT qua host uplink để tới broker/caster hoặc laptop test server. Một rootless functional-test profile có thể dùng loopback/mock adapter nhưng **không đủ** thay acceptance route/interface failover.

### Topology chi tiết cho deployment fixture

| Link | TCU address | Peer/gateway | Route responsibility |
|---|---|---|---|
| wifi-sim0 ↔ wifi-gw | 172.22.10.2/30 | 172.22.10.1 | Table 101 default via .1, source rule for .2 |
| cell-sim0 ↔ cell-gw | 172.22.20.2/30 | 172.22.20.1 | Table 102 default via .1, source rule for .2 |
| vehicle0 ↔ vehicle-host0 | 172.22.30.2/30 | BBB host 172.22.30.1 | Fixed routes tới vehicle fixture prefixes qua .1, không bị WAN default replace |

Gateway namespaces có veth uplink riêng tới BBB host và forward/NAT theo topology fixture, host uplink tới laptop/Internet. Các subnet trên là đề xuất test, setup phải kiểm tra không xung đột mạng hiện có; không tự sửa host management default route. Destination fixture prefix thực tế được cung cấp qua config test, không giả định laptop đang dùng một subnet cố định.

Default main table trong tcu-ns chọn wifi/cell theo policy cho **new unbound outbound connections**. Per-source tables 101/102 giữ đường probe và connection source nhất quán; probe mỗi path bind local source tương ứng, không được để probe Wi-Fi tự đi qua cellular selected default. Script kiểm chứng `ip route get <probe> from <path-source>` trước run; có thể dùng per-path marks/rules thay source routing nếu semantics tương đương và có evidence.

`vcan0` được tạo **bên trong tcu-ns**; vehicled, diagnosticd và external CAN/ISO-TP simulator cùng network namespace/kernel nhìn thấy bus đó. Simulator được harness khởi chạy vào namespace, vẫn là test equipment ngoài software boundary. Không giả định vcan trên laptop kết nối bus BBB.

SOME/IP/DoIP simulator trên laptop reachable qua vehicle0 và các specific routes, hoặc host fixture endpoint trên 172.22.30.1 làm gateway forwarding tới laptop. Multicast SD dùng vehicle test bridge/forwarding được fixture cấu hình; không giả định multicast tự đi qua router thường. Nếu chưa setup multicast forwarding, đặt SOME/IP ECU simulator trong vehicle network namespace cùng L2 bridge và điều khiển từ laptop; protocol thực vẫn chạy qua Ethernet veth, không đổi thành CAN. Fixture manifest ghi location và interface actual.

Quản lý BBB bằng SSH tới **host** trên physical network; local CLI dùng Unix domain socket shared filesystem của TCU, không đi WAN default và không cần tạo remote unauthenticated API. Không mount network namespace như cơ chế bảo vệ secret filesystem; ACL vẫn riêng.

Chỉ script test setup có privilege tạo namespaces/veth/NAT; connectivityd được capability giới hạn ở tcu-ns. CAN `vcan0` tạo trong namespace/runtime tương thích; không giả định vcan trên laptop nối tự động vcan BBB. Traffic vehicle/SOME-IP tách khỏi selected external route để switching không vô cớ làm đứt mọi local bus.

Chuyển đường gồm validate candidate path, đổi default route/metric thực, xác minh route via `ip route get`, tăng generation/event. Apps phản ứng network generation bằng reconnect session cần thiết. Chỉ đổi route có thể không cắt TCP nếu endpoint/source route vẫn giữ được; test gây fault old path và quan sát actual packet flow, không dùng việc đổi nhãn hoặc app tự reconnect làm bằng chứng duy nhất.

Evidence tối thiểu: route/interface before/after, tcpdump trên cả hai veth, counters, app reconnect log cùng correlation/network generation, remote endpoint nhận lại dữ liệu. Probe route có thể kiểm tra DNS/independent endpoint; lỗi MQTT broker riêng không dùng làm bằng chứng Wi-Fi chết.

Timers/defaults theo SYS-NET: probe 1s, timeout 500ms, 3 failures, Wi-Fi stable 30s, route apply ≤2s sau quyết định. Đây không phải cam kết internet/caster reconnect trong 2s.

## 7. Lifecycle/failure behavior

Startup: processes khởi động song song khi được phép, load config và persistent stores, adapters initialize; capability READY không đồng nghĩa source đã có data hoặc internet available. Platformd tổng hợp, software startup target 10s tại môi trường tham chiếu. Ignition unavailable/stale được phát với quality; mode giữ last-known kèm authoritative=false theo SYS.2, không tự ép mọi capability STANDBY. Mỗi business dùng context/quality để áp dụng policy.

Software stop: admission mới đóng, dependency owners giữ network tới app stop deadline; bounded best-effort flush, target 5s; receipt/timeouts được ghi khi còn chạy. Không force job retry để cứu shutdown. Power-loss test kết thúc TCU execution đột ngột bởi harness, không có shutdown handshake/flush guarantee; next boot phục hồi committed state và mark in-flight jobs interrupted.

NTRIP default paused PARKED nhưng configurable; telemetry interval mode-specific; diagnostic không tự hủy vì ignition OFF nếu điều kiện business vẫn hợp lệ. Config event mang candidate/applied version; từng owner quyết định apply-now/defer/reject. Platformd không ghi `applied` thay owner.

Failure isolation: positioningd lỗi không dừng vehicle/MQTT; connectivity down không dừng local CAN/UDS; telemetryd lỗi không mất diagnostic committed result; platformd lỗi tạm ngừng management/config admission nhưng data owners giữ last applied config và tiếp tục bounded operation. Khi lifecycle policy không biết, capability áp dụng conservative own policy, không tự tạo OFF/ON.

## 8. Resources, security và alternatives

Candidate allocation cho RSS ≤256 MiB toàn TCU: platformd 24, connectivityd 16, vehicled 24, someipd 40, positioningd 32, diagnosticd 40, telemetryd 48 MiB (224 MiB +32 margin). Đây là budget đề xuất để đo trên BBB, không phải benchmark đã đạt. Tổng data 128 MiB, logs 32 MiB; tel16/event8/diag8 nằm trong data budget chứ không cộng ngoài. Queue/thread/file descriptors bounded theo SYS.2, tránh unbounded thread per client/job.

Run non-root per-service users, UDS socket directory ACL, no unauthenticated remote management; cloud TLS credential mounted local read-only, never Git/log. Diagnostic `0x27` test algorithm không thay TLS/authorization. Namespace setup/firewall là test deployment artifact được review, không thay host routes production một cách ngầm.

Alternatives: 15 daemons tăng process/IPC/operational burden; một monolith tiết kiệm IPC nhưng giảm fault isolation. 7 candidates là balance có thể đổi qua SWE.2 measurements. Một custom message broker trung tâm bị loại ở bản đầu để tránh SPOF/framework scope; direct UDS contracts đủ. Real modem/Wi-Fi driver không cần cho scope simulation; adapters có thể thay khi mở rộng. Storage daemon chung không chọn vì transaction/business ownership khác nhau.

## 9. Verification allocation và completion limits

| Need group | Allocated elements | Evidence cần ở implementation |
|---|---|---|
| STK-001/002 | Generator + vehicled + IF-VD | Known vectors, quality boundaries, restart/sync/slow-consumer |
| STK-003/004 | platformd + individual owners + systemd | Software stop vs abrupt-kill distinct, restart/health isolation |
| STK-005..007 | connectivityd + Linux topology + app sessions | Actual route/tcpdump/counters, path faults, broker-only failure |
| STK-008..010 | telemetryd + diagnosticd API/result | QoS duplicate, outbox quotas, auth/admission/dedup |
| STK-011..014 | diagnosticd + response simulators | ISO-TP/DoIP captures, NRC/timeout/session/test-security profiles, 0x11 response-only |
| STK-015/016 | positioningd + GNSS/sink + caster | NMEA/fix/reconnect, correction age and sink fault, no RTK claim |
| STK-017 | someipd + ECU/client simulators | SD/method/event/subscription recovery independent of CAN |
| STK-018..020 | platform owners + OS tooling | Config outcomes, clock jump, privilege/log review, RAM/disk/load tests |

Architecture coverage is not test Pass. SYS.3 artifact is complete for review at learning-project granularity, not finalized SWE.2/SWE.3. Follow-ups: exact wire schemas, DBC/frame layout, xác nhận SOME/IP fixture IDs đã chọn trong SYS.2, units/package dependencies and chosen library compatibility; these must be concretized before coding affected interface, not invented as tested behavior. Ubuntu kernel namespace/SocketCAN/ISO-TP support and actual resources require feasibility measurement, with alternatives preserving observable requirements.
