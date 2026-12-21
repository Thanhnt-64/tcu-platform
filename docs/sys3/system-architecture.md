# SYS.3 — TCU system architecture v0.3

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

Status: engineering design for review, cập nhật2026-12-19 theo user diagnostic clarification và hai implementation commits `a6c1095`, `9d6f645`. Chưa baseline hoặc Ubuntu/BBB acceptance. Revision này thay allocation diagnostic và topology proposal cũ trong v0.2; lịch sử giữ trong Git.

Inputs: [SYS.1](../sys1/stakeholder-requirements.md), [SYS.2 index](../sys2/README.md), [diagnostic routing parents](../sys2/remote-diagnostic-addendum.md), [local server parents](../sys2/local-diagnostic-addendum.md), [MCU parents](../sys2/mcu-communication-addendum.md), [Power parents](../sys2/power-policy-addendum.md). [Catalog](service-catalog.md) giữ inventory; [allocation/coverage](implementation-allocation.md) liên kết SYS→SWE→code/evidence và gap.

## 1. Boundary và layers

Target là TCU learning system trên BBB/Ubuntu và Linux runtime được cấu hình. Laptop/Ubuntu cung cấp CLI, vehicle/ECU/GNSS generators, backend/probe/receiver fixtures. External caster vẫn ngoài system. External data giả lập không bỏ yêu cầu protocol hoặc Linux route effect thật. Cloud test host hiện Debian/Linux x86_64; không thay target Ubuntu của user.

- **Adaptation:** simulated MCU service cho PN/CAN/ISO-TP; raw signal input trong VehicleData; nguồn/ignition trong Power; GNSS/sink trong Positioning; scoped netlink/probe adapter trong Connectivity.
- **Platform/core:** mỗi business service/process riêng: Power, Lifecycle, Configuration, Health, Connectivity, VehicleData, Positioning, ADA, RemoteDiag, local Diagnostic.
- **Applications:** Telemetry, Cloud MQTT, NTRIP, SOME/IP là các process candidates riêng, user để sau. Chúng dùng core API; không gộp vào platform để giảm process count.

OSI application protocol khác product application layer: local Diagnostic có thể triển khai UDS ở platform; MCU xử lý transport, ADA điều phối tester policy. Libraries/adapters không tự thành daemon. MCU là adaptation service đã được user chọn riêng, không phải external ECU simulator hoặc Linux kernel driver.

## 2. Allocation và deployment state

Inventory hiện có11service SRS:10platform owners +1MCU adaptation;4application candidates chưa SWE.1. Đây là allocation hiện hành15service/app candidates, không tổng process đang chạy.7service có executable (ADA, RemoteDiag, Diagnostic, MCU, Power, Connectivity, VehicleData), Config declaration-only; Lifecycle/Health/Positioning chưa executable. Driver là middleware infrastructure process riêng; CLI/generators là test equipment. Không gọi7services+Driver là một platform monolith hoặc full-system acceptance.

[Logical diagram](diagrams/logical-allocation.puml) thể hiện ownership/layers; [deployment diagram](diagrams/context-deployment.puml) phân biệt executable, planned và fixture. Hai launcher diagnostic/core là các test compositions riêng, chưa chứng minh full deployment cả7services đồng thời hoặc systemd supervision.

<a id="3-service-contracts-và-interaction-rules"></a>
## 3. IPC và common contracts

User chọn SocketDesignService/binderSocket theo [ADR-002](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md). Pin hiện hành `085a152`; source ở `sourceCode/binderSocket`, service code ở `sourceCode/services/<name>/{interface,service}`. Current concrete native business Interface/Proxy/Stub và bounded binary payload nằm trong mỗi interface `.h/.cpp`, theo pattern ADA. Driver sở hữu registry/routing; auth/clock/codec helpers không thành RPC framework khác. Không generic JSON RPC, nlohmann hoặc SQLite runtime dependency trong current implementation.

[Diagnostic binding design](../swe3/diagnostic-design.md) ghi downstream native build-copy adaptation; [core SWE.2](../swe2/core-services-architecture.md) và [core ICD](../swe3/core-services-interface-contract.md) ghi current API IDs, deadlines, ownership và observation. Middleware reuse không tự đóng native queue/byte/RSS/reconnect/Ubuntu gates. Lifecycle enforcer tương lai phải sống độc lập với Driver; chưa có enforcer implementation.

| Contract / owner | Consumers và trách nhiệm |
|---|---|
| Power context / Power | Canonical supply UNKNOWN/AVAILABLE/LOST, ignition last-valid/quality/origin, epoch/hold/eligibility. Vehicle chỉ projection; Lifecycle mode là owner khác |
| Vehicle snapshot / VehicleData | Own speed/fuel; giữ exact Power last-known/current confidence, coherent read/Observe cho CLI/app tương lai |
| Network status / Connectivity | Layered readiness/health, selected/simulated/verified effect, generation/reasons/timing. App tự quản lý protocol reconnect |
| Diagnostic request / ADA | CLI admission/validation/queue/target/preparation/session/functional policy; một final result với raw source responses và platform error |
| Transport bridge / RemoteDiag | Execute/ContinueReceive/Cancel; local→Diagnostic, external→MCU; assemble API chunks, giữ partial/outcome/absolute budget |
| Local UDS / Diagnostic | CURRENT_TCU SID/DID/DTC/dynamic DID server; không CAN client hoặc external session arbiter |
| PN/transfer / MCU | Shared PN leases, configured channels/addressing, wire/source correlation, ISO-TP, bounded records/chunks/ACK/cancel/guard |
| Configuration / ConfigMgr | Durable desired state và owner activation độc lập. Current declaration-only, fixed core profiles chưa owner adoption |
| Operating context / Lifecycle | Mode/software stop contract và supervisor phối hợp; current core dùng explicit TEST_ADMIN gate fixture, chưa real lifecycle orchestration |
| Health / HealthMgr | Aggregate owner report, không ghi canonical business state; chưa current runtime |
| Positioning / Positioning | Own GNSS/fix/sink, NTRIP own caster/session; chưa implementation |

Caller identity/role phải được kiểm bằng authenticated channel context; không tin principal trong payload. Deadline/age dùng monotonic cùng host boot, process generation khác host boot. Wire incompatibility, role denied, resource limit, RPC failure và ECU NRC có semantics khác nhau. HMAC binding hiện có không là TLS hoặc production secret provisioning acceptance.

## 4. Diagnostic allocation hiện hành

[Sequence](diagrams/diagnostic-job.puml) thay durable-job sequence cũ bằng hai luồng user đã chốt:

1. CLI → ADA validate/classify → RemoteDiag → local Diagnostic → RemoteDiag → ADA validate → CLI; không PN/CAN/MCU cho CURRENT_TCU.
2. CLI → ADA validate/classify; ADA gọi MCU PN API trực tiếp và chuẩn bị session nếu operation cần; ADA → RemoteDiag → MCU → external ECU simulator; response về theo chiều ngược lại.

ADA giữ FIFO/admission, ECU/profile lookup và operation policy. Remote nhận route/configuration từ ADA, không tự mở PN hoặc quyết định service nào cần extended session. MCU giữ PN và ISO-TP/source matching. Remote chỉ ghép MCU API chunks; partial bytes không trở thành complete UDS PDU. Session10/TesterPresent là request tới external ECU, không là operating mode của TCU. Local server scope22/19(01/02/03)/2C theo [catalog](../swe1/diagnostic-data-catalog.md); external simulator là profile riêng.0x11 chỉ scripted response, không reset ECU/TCU thật.

[SYS-RD](../sys2/remote-diagnostic-addendum.md), [SYS-LD](../sys2/local-diagnostic-addendum.md), [SYS-MCU](../sys2/mcu-communication-addendum.md) có ưu tiên cho allocation đã đổi. Các SYS-CMD/SYS-DIAG cloud-job durability/ACK/restart requirements trong [application SYS.2](../sys2/application-requirements.md) vẫn giữ ID và intent, nhưng **deferred ngoài synchronous CLI increment**. Không gán durable8MiB job store cho RemoteDiag hoặc coi bounded RAM transfer contexts là durable acceptance. Owner của future durable workflow cần quyết định khi mở app/diagnostic extension; không tự tạo thêm daemon. [DP-013 disposition](../proposals/diagnostic/open-points.md) theo dõi phần đã reconcile và phần còn mở.

Timer tester, ADA–Remote receive window và từng Remote–MCU RPC là các budget riêng, nested remaining deadline. Queue/preparation/UDS service policy được refine trong SWE.1/2/3; không một timeout chung thay tất cả. Timeout/cancel/disconnect không chứng minh ECU chưa thực thi, không auto resend main UDS. Multi-independentcaller/Ethernet/DoIP vẫn deferred DP-015, không giả current MCU đã hỗ trợ.

## 5. Vehicle, Power và current-state consistency

Power là writer duy nhất của source/ignition. `OFF` khác power `LOST`; nguồn chưa biết/disconnect là UNKNOWN. Hold/idle là advisory trong power-service; PARKED thuộc Lifecycle, không physical sleep. StartupOFF không có parking budget mới. Gate UNKNOWN chặn hold/idle eligibility; không chặn source read.

VehicleData owns speed/fuel từ original CAN profile; ignition lấy typed current read từ Power, giữ owner boot/generation/revision/origin. Current confidence hết cache phải UNCONFIRMED, giữ last-known owner fact; không tự tạo canonical ignition STALE/OFF. Current CAN input là authenticated IPC frame fixture, chưa SocketCAN raw ingest. MCU diagnostic bus và Vehicle raw signal subscription là hai nghiệp vụ khác nhau, không ép mọi signal đi RemoteDiag.

[Vehicle sequence](diagrams/vehicle-synchronization.puml) mô tả observation hiện hành: Observe captureR+slot atomically → replyR → callerActivate → newestR'>R. Bounded latest state, không lossless history; callbacks chậm đóng logical stream, valid_until/CheckObservation giúp consumer biết continuity loss rồi resync. Original receive time vẫn refresh trên same-value valid input, age tăng không cần event liên tục. Restart process thay generation, host boot không đổi nếu host chưa reboot.

<a id="5-linux-failover-topology-và-quan-sát"></a>
## 6. Linux failover scope

[Network sequence](diagrams/network-failover.puml) và [NET-SIM-1](../swe1/connectivity-network-profile.md) giữ requirement actual route/packet effect. Current adapter chỉ làm việc trong pinned `/run/netns/tcu-core`, process namespace trùng pinned inode và khác PID1 network namespace. Harness provision; Connectivity không tạo namespace/link/address/rule, không đổi host default/NAT.

| Fixed current fixture | Placement / role |
|---|---|
| tcu-core | wifi-sim0:172.22.10.2/30, cell-sim0:172.22.20.2/30; tables101/102 +source rules; Driver/client ở namespace loopback trong Linux runner |
| tcu-wifi-gw / tcu-cell-gw | Gateways172.22.10.1/20.1 và controlled links172.22.40.0/30,172.22.50.0/30 tới endpoint namespace |
| tcu-endpoints | Probe172.22.99.10/.11:37001, canary.12:37002; vehicle0 peer172.22.30.1/30, không host/Internet uplink |
| Protected control/vehicle plane | Host management namespace giữ nguyên; tcu loopback, source policies và vehicle routes giữ nguyên. Only owned main default protocol186/metric4242 được replace |

Hai bearer là veth, không modem/RF. Two source/device-bound probes/path kiểm reachability; new unbound UDP canary kiểm selected data-plane effect, cùng route dump và kernel FIB lookup. Lỗi riêng broker/caster không là path failure. Unknown ACK giữ original decision/effect marker, reconcile read-only; không blind replay hoặc reset deadline lúc verify muộn.

`fixture` backend chỉ policy simulation: simulated_effective có thể đổi nhưng verified_effective UNKNOWN, NETWORK_AVAILABLE=false. `linux` backend có implementation; Cloud thiếu capabilities nên actual topology/route/capture test BLOCKED, không lấy fixture PASS thay STK-006/SYS-NET-005/007. Future MQTT/NTRIP integration qua controlled gateway/uplink cần deployment manifest/privilege review riêng; Internet/NAT không là prerequisite của current test.

Default1000ms probe slots,500ms timeout,3failed rounds,1500ms evidence ceiling,30s preferred recovery, decision2s và effect-to-publish500ms giữ theo SYS/SWE requirements. State units không chứng minh actual timing. Full protected traffic/ACK-loss/drift/restart tests, aggregate native queues/CPU/RSS/log và Ubuntu/BBB acceptance còn mở.

## 7. Failure isolation, applications và verification

[Lifecycle target sequence](diagrams/lifecycle.puml) mô tả proposed supervisor/gate/stop coordination; chưa executable Lifecycle hoặc systemd profile.

Power unavailable không làm Vehicle local speed/fuel read ngừng. Missing Config provider giữ fixed profile và `SetPreference` trả dependency unavailable; không giả desired đã persisted/applied. Missing Lifecycle/Health runtime được ghi rõ, không gọi fixture gate hay local status là full management implementation. Stop/join từng executable không thay supervisor/global5s stop proof. Abrupt power loss không hứa flush/ACK.

Target app responsibilities giữ riêng: Telemetry owns16/8MiB spools; CloudMQTT owns MQTT/TLS/session/receipts; NTRIP owns caster/GGA/RTCM, Positioning owns receiver sink; SOME/IP independent CAN. Correction aggregate64KiB/2s phải giữ origin ingress, không cấp quota lại ở mỗi process. Broker PUBACK khác application ACK cho durable results; các app và workflow ACK chưa implementation.

[Verification strategy](../verification/strategy.md) phân biệt unit/integration/software/system objectives, existing evidence và planned runs.7executables không tự hoàn tất SYS.4/5 hoặc SWE.4/5/6. [Diagnostic verification](../verification/ipc-correction-verification.md), [core verification](../verification/core-services-verification.md) và [backlog](../project/backlog.md) giữ exact scope, source hashes và blockers. Numeric/default constraints vẫn engineering proposals chưa user baseline; không sửa chúng để hợp thức hóa thiếu behavior trong code.
