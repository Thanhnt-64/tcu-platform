# SYS.3 — TCU system architecture v0.2

Status: **Revised engineering design for review**, 2026-11-18; chưa baseline, chưa kiểm chứng trên BBB, không tuyên bố ASPICE compliance. Revision này thay phương án gom 7 process v0.1. User yêu cầu mỗi business service có process riêng, core tái sử dụng và app protocol tách rõ; thư viện/adapter không mặc định là daemon.

Inputs: [SYS.1](../sys1/stakeholder-requirements.md), [Vehicle Data](../sys2/vehicle-data.md), [platform requirements](../sys2/platform-requirements.md), [application requirements](../sys2/application-requirements.md). Catalogue chính: [business services](service-catalog.md). Các yêu cầu SYS.2 giữ nguyên; revision này đổi allocation, không âm thầm đổi behavior, timer hay quotas.

## 1. System boundary và hai loại layer

System of interest là **TCU learning system trên BBB/Ubuntu**, gồm TCU software và Linux runtime được cấu hình. Laptop/Ubuntu cung cấp broker/backend, CLI/test harness, ECU/vehicle/GNSS generators; receiver và source signals đều giả lập. External free caster là dịch vụ ngoài. Simulator đặt cùng BBB kernel để dùng vcan vẫn là external test equipment, không trở thành TCU business service.

Có hai khái niệm layer khác nhau:

- **Product architecture layers:** adaptation → platform/core → product applications.
- **OSI/application protocol layer:** UDS, MQTT, NTRIP, SOME/IP đều có semantics tầng application protocol, nhưng không vì thế mọi implementation phải nằm ở product app layer. Diagnostic Service có thể triển khai UDS như một năng lực platform tái sử dụng; Remote Diagnostic Service dùng nó cho workflow. NTRIP App là ứng dụng dùng Positioning Service, không gộp vào positioning.

Đã xác nhận: scope giả lập, route/interface Linux thật, CAN/SOME-IP độc lập, UDS subset và ECUReset response-only, power-loss không cleanup guarantee. Lựa chọn đề xuất: tên service/process, canonical interface operations, event delivery semantics và topology cụ thể dưới đây. Mọi process chuyên biệt cho business service theo hướng user yêu cầu; chi tiết class/thread/library/binding vẫn là SWE.2/SWE.3.

## 2. Functional decomposition

### Adaptation / OS boundary

Modules/adapter contracts: CAN raw signals, ISO-TP, DoIP endpoint, GNSS stream/correction sink, power-source simulator, Linux interface/route observation/control. Linux SocketCAN, UDP/TCP, routing và protocol packets chạy thật. Không mock toàn bộ protocol stack chỉ vì data giả lập. Không cần tự viết modem AT/QMI hoặc Wi-Fi driver khi chưa có thiết bị.

Adapter đặt trong process sở hữu tài nguyên và thay được implementation; privilege helper riêng chỉ khi cần giới hạn quyền. Một helper không tự thành business service mới. Không thêm daemon cho pointer wrapper, logger, serializer, SQLite hay time abstraction.

### Platform / Core — reusable services

Power, Lifecycle, Configuration, Health, Connectivity, Vehicle Data, Positioning, Diagnostic Execution và Remote Diagnostic Workflow. Mỗi service là một process chuyên biệt; API không phụ thuộc MQTT/NTRIP cloud layout.

Remote Diagnostic là business workflow **transport-independent**: CLI, MQTT ingress hoặc caller khác dùng cùng contract; owner job/dedup/result không đổi khi thay cloud protocol. Diagnostic Execution sở hữu UDS session/request timing và ISO-TP/DoIP exchange; không sở hữu durable remote job queue hoặc MQTT connection.

### Product applications

Telemetry App chọn snapshot/events và spool policy; Cloud MQTT App triển khai MQTT/TLS và bridge command/result; NTRIP App triển khai caster session/GGA/RTCM; SOME/IP App consume/expose fixture services riêng, không phụ thuộc CAN Vehicle Data.

Canonical process/API/event catalogue: [service-catalog.md](service-catalog.md). Hiện có **13 dedicated processes (9 platform business services + 4 applications)** trong allocation đề xuất; đây là kết quả các trách nhiệm được chọn, không phải giới hạn cứng. Không cần thêm daemon chỉ để khớp con số 15 ban đầu.

## 3. Service contracts và interaction rules

Canonical business contracts **technology-neutral**: operation/event names, typed data meaning, identity, errors, deadlines và ownership. **User decision 2026-12-05: tái sử dụng SocketDesignService làm middleware IPC giữa các service**, theo [ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md), mốc đã review `d057cda` trên nhánh `codex/reorganize-project-layers`. SWE.2 thiết kế service adapters/schema/deployment và chứng minh compatibility với requirements Ubuntu/BBB trên nền đã chọn. `CommonAPI/Franca` còn là tham khảo; Unix `SOCK_SEQPACKET` + JSON v0.1 không được tự coi là binding mặc định.

Refinement user 2026-12-14: code modules ở `sourceCode/services/<service>/{service,interface}`; IPC checkout nhánh `dev` tại `sourceCode/binderSocket` (085a152, cập nhật từ pin đầu ff7498a theo user). D057cda là historical review reference. [Template review v0](../verification/bindersocket-service-template-review.md) ghi kết quả upstream tests và các adaptation points; chưa là TCU native integration. Template implementation chung chuẩn hóa khi triển khai service cụ thể đầu tiên, không gộp business processes hoặc thay business contracts.

Topology tham chiếu dùng Driver router process cho registry/routing/session, là **middleware infrastructure**, không phải business service, MCU hoặc kernel driver. Mỗi business service vẫn giữ process riêng; số business processes trong allocation cũ không phải tổng runtime processes sau thêm infrastructure. Startup/stop/failure ordering và diagrams cần refine khi tích hợp; Lifecycle enforcer không được phụ thuộc Driver còn sống. Quyết định reuse không chứng minh đã tích hợp hoặc đã đạt auth/deadline/resource/resync requirements.

Common envelope semantics: major schema version, request/correlation ID khi có, producer instance/boot identity, applied config revision, typed result/error. Version không tương thích bị từ chối; limits nhỏ hơn theo từng operation; local-control payload tổng tối đa 64 KiB theo SYS.2. Event subscription phải resync current state sau connect/reconnect, nhận biết continuity loss; không mặc định lossless delivery.

| Contract | Owner → clients | Meaning / error handling |
|---|---|---|
| PowerState | Power → Lifecycle/Vehicle Data/Health | Supply AVAILABLE/LOST, authoritative ignition value/quality/receive context, origin revision; Vehicle Data chỉ chiếu read-only ignition; LOST không hứa ACK/flush |
| OperatingContext | Lifecycle → services/apps | mode, ignition value/quality, authoritative flag, stop generation/deadline; subscriber mới lấy current context |
| Configuration | Configuration ↔ owning business | desired/persisted/applied revision, validate/apply outcome; từng owner quyết định HOT/defer/restart/reject |
| Health | Each owner → Health/CLI | lifecycle/readiness/health + reason/progress; aggregation không tự sửa business state |
| NetworkStatus | Connectivity → cloud/NTRIP/Health | selected/effective path, actual interface/routes, generation; app sở hữu protocol reconnect |
| VehicleState | Vehicle Data → Telemetry/CLI | read/snapshot/observe, split value/input status và receive age; no mandatory SOME/IP fusion |
| Positioning | Positioning → NTRIP/Telemetry/CLI | current fix/GGA input, clock/fix quality, correction-sink availability; không sở hữu caster session |
| CorrectionSink | NTRIP → Positioning → receiver simulator | Complete validated RTCM frame + receive context; current stream only, bounded aggregate buffering |
| DiagnosticJob | CLI/Cloud bridge → Remote Diagnostic | authorization/admission/dedup/job state/result/ack; overload API error không tự map NRC |
| DiagnosticExecution | Remote Diagnostic → Diagnostic | acquire per-ECU execution context, execute explicit UDS sequence/step, timing/NRC/transport outcome, cancel/deadline; no MQTT |
| CloudTransport | Telemetry/App-side bridge ↔ Cloud MQTT | App-only publish envelope and broker receipts; Remote Diagnostic exposes neutral pending-result/observation API, never calls MQTT transport |
| SOME/IP fixture | External peer ↔ SOME/IP App | SD/method/event contracts riêng; CAN không là transport của SOME/IP |

Errors: invalid argument, incompatible version, permission denied, not ready, overload, deadline exceeded và transport failure phân biệt ECU NRC. Caller mất kết nối không tự hủy job đã accepted; cancellation chỉ theo owner contract. Owner kiểm tra quyền bằng channel-authenticated context, không tin trường principal từ payload tùy ý.

### Diagnostic workflow và ownership

`MQTT backend → Cloud MQTT App → Remote Diagnostic Service → Diagnostic Service → ECU responder`.

Remote Diagnostic sở hữu admission/dedup, global queue, 8 MiB result store/reservations, job lifecycle và durable acceptance. Nó persist trước `accepted`, rồi điều phối Diagnostic Service. Diagnostic Service là **authoritative per-ECU execution arbiter** và sở hữu UDS/transport state; execution lease gắn owner/caller identity, execution/job ID và deadline. Mọi client kể cả local diagnostic CLI trực tiếp phải acquire cùng lease, không bypass Remote Diagnostic scheduler để interleave session cùng ECU. Remote Diagnostic sở hữu queue/scheduling job, không cấp quyền lock thay execution owner; lower service không tạo queue durable thứ hai. Remote Diagnostic không báo RUNNING cho job chưa được execution chấp nhận. Diagnostic Service crash giữa exchange tạo outcome không chắc chắn; Remote Diagnostic ghi INTERRUPTED/execution-lost và không tự retry thao tác. Không suy từ client/process crash rằng ECU chưa thực hiện.

ECU `0x11` chỉ kiểm thử request/response đã chọn; không mô phỏng real ECU reset/session-security-DID effects. Diagnostic Service vẫn xử lý timeout/NRC/malformed response đúng profile. Remote Diagnostic restart không tự chạy lại QUEUED/RUNNING durable jobs, đánh dấu INTERRUPTED theo SYS.2; Diagnostic Service nếu mất workflow owner không được tiếp tục mở-ended operations — deadline/cancel isolation, kết quả orphan không tự tạo job mới.

Result DB **chỉ Remote Diagnostic ghi**. Cloud MQTT chủ động subscribe/pull GetPendingResults/ObserveJob của Remote Diagnostic và truyền result với stable identity; ResultAvailable là platform event trung lập, không là lệnh gọi MQTT. PUBACK chỉ là broker handoff; authorized `(job_id,result_id)` app ACK hoặc retention expiry mới cho release theo SYS-CMD-008/SYS-DIAG-007; tombstone giữ theo dedup policy. Telemetry App không sở hữu diagnostic result và không xóa kết quả khi telemetry quota đầy.

### NTRIP và positioning

NTRIP App lấy current fix/GGA hoặc GGA-building inputs qua Positioning API, quản lý caster/auth/backoff và parse/validate RTCM stream; chuyển frame hợp lệ tới Positioning CorrectionSink. Positioning độc quyền GNSS input/correction sink adapter, báo sink health/fix state độc lập. Không hai process mở cùng PTY/receiver device.

Staging **aggregate across NTRIP + sink** không vượt SYS-POS-007 (64 KiB/2s), không nhân đôi quota 64 KiB ở mỗi process. Disconnect sink làm drop pending correction; reconnect chỉ forward stream mới. CorrectionSink envelope giữ `ingress_monotonic` ban đầu khi NTRIP nhận complete frame, caster-stream generation, sink generation và TCU boot identity; cả hai process trên BBB dùng cùng monotonic domain. Positioning kiểm tra **tuổi gốc** ngay trước write, không reset 2s khi IPC nhận frame. Sink restart/disconnect thay generation, NTRIP discard pending frames của generation cũ; boot khác không so monotonic trực tiếp. NTRIP crash không làm Positioning ngừng cung cấp fix; GNSS outage không bị giả thành caster failure. PARKED policy thuộc NTRIP App dùng context/config, không do Lifecycle trực tiếp điều khiển socket caster.

### Telemetry và cloud transport

Telemetry App sở hữu snapshot cadence, event definition và telemetry/event spools 16/8 MiB. Cloud MQTT App sở hữu protocol session/TLS/topic binding, short bounded transport queue, PUBACK và command/result-ack ingress. Persistent payload ownership không chuyển chỉ vì `publish()` đã gọi: Telemetry xóa/mark delivered theo broker receipt cho lớp telemetry, Remote Diagnostic giữ explicit app ACK semantics riêng. Nếu Cloud MQTT restart, owners tái gửi cùng message identity; không claim exactly once.

## 4. Snapshot/event consistency và recovery

Producer boot/instance identity thay khi current-state runtime tái khởi tạo; meaningful state revision hỗ trợ coherent snapshot và observation sau cùng boundary. Revision/boot là semantics, encoding/binding lựa chọn sau. Gộp same-state sample được phép nhưng receive time vẫn cập nhật; age không cần event liên tục. Subscriber chậm không chặn producer/consumer khác; bounded coalescing hoặc disconnect+resync, không present backlog như current.

Power là authoritative owner của ignition value/quality/receive context và nguồn cấp mô hình. Power input adapter nhận simulated ignition source; Vehicle Data cung cấp **read-only projection** của ignition trong signal catalog, giữ nguyên origin identity/revision/receive time/quality từ Power, không reset tuổi khi IPC message tới và không chạy timer freshness thứ hai. Speed/fuel vẫn thuộc Vehicle Data. Lifecycle dùng Power context; không có hai service tự tuyên bố source-of-truth cho ignition. Shared signal-quality library có thể reuse nhưng không chia mutable state. Configuration giữ catalogue/revisions, business owner xác nhận applied; Health chỉ tổng hợp report.

Startup services song song theo dependencies mềm, management local quan sát được ≤10s trong reference load; không chain `Requires=` khiến broker/caster lỗi dừng local pipelines. Systemd quản lý process start/restart và crash loop limits, Lifecycle quản lý product mode. Software stop tổng ≤5s khi còn nguồn, job execution allowance theo SYS.2; Power-loss test abrupt termination, không ACK/flush guarantee.

Failure isolation: NTRIP lỗi không kéo Positioning; Cloud MQTT lỗi không mất Remote Diagnostic committed results; Configuration/Health lỗi không dừng ngay data plane đang dùng last applied config. Config admission/health có thể NOT_READY/UNKNOWN, owner report reason khi phục hồi. Restart lại chỉ capability theo systemd policy, không restart toàn TCU để chữa một endpoint fault.

## 5. Linux failover topology và quan sát

Tạo `tcu-ns` trên BBB: hai veth `wifi-sim0`, `cell-sim0`, mỗi interface nối một gateway namespace (`wifi-gw`, `cell-gw`). Một veth thứ ba `vehicle0` nối host để tới fixture in-vehicle, không chịu policy failover WAN. Gateway namespace forward/NAT qua host uplink để tới broker/caster hoặc laptop test server. Một rootless functional-test profile có thể dùng loopback/mock adapter nhưng **không đủ** thay acceptance route/interface failover.

### Topology chi tiết cho deployment fixture

| Link | TCU address | Peer/gateway | Route responsibility |
|---|---|---|---|
| wifi-sim0 ↔ wifi-gw | 172.22.10.2/30 | 172.22.10.1 | Table 101 default via .1, source rule for .2 |
| cell-sim0 ↔ cell-gw | 172.22.20.2/30 | 172.22.20.1 | Table 102 default via .1, source rule for .2 |
| vehicle0 ↔ vehicle-host0 | 172.22.30.2/30 | BBB host 172.22.30.1 | Fixed routes tới vehicle fixture prefixes qua .1, không bị WAN default replace |

Gateway namespaces có veth uplink riêng tới BBB host và forward/NAT theo topology fixture, host uplink tới laptop/Internet. Các subnet trên là đề xuất test, setup phải kiểm tra không xung đột mạng hiện có; không tự sửa host management default route. Destination fixture prefix thực tế được cung cấp qua config test, không giả định laptop đang dùng một subnet cố định.

Default main table trong tcu-ns chọn wifi/cell theo policy cho **new unbound outbound connections**. Per-source tables 101/102 giữ đường probe và connection source nhất quán; probe mỗi path bind local source tương ứng, không được để probe Wi-Fi tự đi qua cellular selected default. Script kiểm chứng `ip route get <probe> from <path-source>` trước run; có thể dùng per-path marks/rules thay source routing nếu semantics tương đương và có evidence.

`vcan0` được tạo **bên trong tcu-ns**; vehicle-data-service, diagnostic-service và external CAN/ISO-TP simulator cùng network namespace/kernel nhìn thấy bus đó. Simulator được harness khởi chạy vào namespace, vẫn là test equipment ngoài software boundary. Không giả định vcan trên laptop kết nối bus BBB.

SOME/IP/DoIP simulator trên laptop reachable qua vehicle0 và các specific routes, hoặc host fixture endpoint trên 172.22.30.1 làm gateway forwarding tới laptop. Multicast SD dùng vehicle test bridge/forwarding được fixture cấu hình; không giả định multicast tự đi qua router thường. Nếu chưa setup multicast forwarding, đặt SOME/IP ECU simulator trong vehicle network namespace cùng L2 bridge và điều khiển từ laptop; protocol thực vẫn chạy qua Ethernet veth, không đổi thành CAN. Fixture manifest ghi location và interface actual.

Quản lý BBB bằng SSH tới **host** trên physical network; local CLI dùng authenticated local IPC của TCU (Unix domain socket là một candidate binding, chưa mandate), không đi WAN default và không cần tạo remote unauthenticated API. Không mount network namespace như cơ chế bảo vệ secret filesystem; ACL vẫn riêng.

Chỉ script test setup có privilege tạo namespaces/veth/NAT; connectivity-service được capability giới hạn ở tcu-ns. CAN `vcan0` tạo trong namespace/runtime tương thích; không giả định vcan trên laptop nối tự động vcan BBB. Traffic vehicle/SOME-IP tách khỏi selected external route để switching không vô cớ làm đứt mọi local bus.

Chuyển đường gồm validate candidate path, đổi default route/metric thực, xác minh route via `ip route get`, tăng generation/event. Apps phản ứng network generation bằng reconnect session cần thiết. Chỉ đổi route có thể không cắt TCP nếu endpoint/source route vẫn giữ được; test gây fault old path và quan sát actual packet flow, không dùng việc đổi nhãn hoặc app tự reconnect làm bằng chứng duy nhất.

Evidence tối thiểu: route/interface before/after, tcpdump trên cả hai veth, counters, app reconnect log cùng correlation/network generation, remote endpoint nhận lại dữ liệu. Probe route có thể kiểm tra DNS/independent endpoint; lỗi MQTT broker riêng không dùng làm bằng chứng Wi-Fi chết.

Timers/defaults theo SYS-NET: probe 1s, timeout 500ms, 3 failures, Wi-Fi stable 30s, route apply ≤2s sau quyết định. Đây không phải cam kết internet/caster reconnect trong 2s.


## 6. Resource/security impact và alternatives

13 dedicated processes (9 platform business services + 4 apps) tăng base RSS, IPC edges và deployment units so với phương án 7-process đã thay thế. **RSS target ≤256 MiB, CPU normal ≤60%, data≤128 MiB/log≤32 MiB vẫn là proposed SYS.2 envelope, chưa đạt bằng phép đo**; không chia con số mỗi daemon để tạo cảm giác khả thi. SWE.2/feasibility phải đo empty-process/library costs, reference workload và stress; nếu target không đạt, review optimizations/budget hoặc requirement change với rationale, không ngầm gộp business services trái direction user.

Libraries được dùng chung ở source/build nhưng không đồng nghĩa shared mutable state. Cùng một library SQLite/logging/time/codec có thể dùng bởi nhiều process với DB/ownership riêng. Config desired-store, Remote Diagnostic job store, Telemetry spool và application cache tách writable ownership.

Chạy per-service user/group và least privilege; chỉ Connectivity/privileged adapter helper có quyền route ở namespace cần thiết. Diagnostic grants không cho cloud process arbitrary CAN/control access. Cloud/NTRIP credential file ngoài Git, scope read tối thiểu; test `0x27` không là production security. IPC transport chưa chọn nhưng channel identity/authorization và bounded input là requirement không bỏ qua.

Rejected v0.1 allocation: `platformd` gom Power/Lifecycle/Config/Health, `positioningd` gom NTRIP, `diagnosticd` gom remote workflow, `telemetryd` gom cloud. Việc gộp thuận tiện RAM nhưng che reusable boundaries và failure ownership, không phù hợp hướng user hiện tại. Direct contracts hoặc common middleware là alternative SWE.2; không chọn centralized event broker như yêu cầu sản phẩm khi chưa có rationale.

## 7. Traceability, verification và SWE.2 follow-up

[Service catalogue](service-catalog.md) phân bổ requirement IDs tới owner. Implementation evidence cần: executable/process identity riêng cho từng business; route/interface packet traces; known vectors/fault scenarios; result durability/ACK; subscriber race/slow consumer; NTRIP sink isolation và process crash recovery. Spec/diagram không phải test Pass.

SYS.3 chốt decomposition/allocation/interfaces ở mức hệ thống đề xuất. Candidate process labels thỏa architectural direction nhưng SWE.2 vẫn cần: canonical IDL/types và error signatures, IPC/middleware/binding decision (có thể tham khảo CommonAPI/Franca), code modules/classes/thread models, privilege/unit manifests, dependency/library compatibility, exact security/authorization implementation, end-to-end resource measurement. Wire protocol profiles SYS.2 hiện hành không bị đổi bởi việc chuyển layer/process.

Source diagrams: [deployment](diagrams/context-deployment.puml), [logical layers](diagrams/logical-allocation.puml), [network](diagrams/network-failover.puml), [Vehicle Data sync](diagrams/vehicle-synchronization.puml), [Remote Diagnostic](diagrams/diagnostic-job.puml), [lifecycle](diagrams/lifecycle.puml).
