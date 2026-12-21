# NET-SIM-1 — Connectivity network / adapter profile

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

## Vai trò của tài liệu

Profile này mô tả topology Linux cô lập và giới hạn thao tác để thử failover thật bằng virtual interfaces. Nó giúp đổi route TCU mà vẫn giữ đường SSH, IPC và mạng vehicle.

Harness tạo namespaces/veth/địa chỉ và controlled targets. Connectivity chỉ quan sát và sửa owned route entries trong phạm vi đã cấp; Linux adapter thực hiện thao tác có đặc quyền giới hạn.

**Thuật ngữ cần biết.**

- **Namespace:** phạm vi mạng Linux riêng, tách route test khỏi mạng host.
- **Source-bound probe:** probe bị buộc đi đúng interface/source của path đang kiểm tra.
- **Canary:** traffic kiểm chứng có thể quan sát để xác nhận route effect, tách khỏi lỗi tài khoản app.
- **Conservative lower-bound:** mốc không muộn hơn lúc hiệu ứng có thể xảy ra, dùng tránh tính timing Pass sai.

*Biên tập cách trình bày ngày 2026-12-06. Đọc [quy ước trình bày spec](reading-guide.md); các ID, giới hạn và trạng thái Proposed/deferred vẫn giữ phạm vi đã ghi.*

**Document:** PROF-NET-001. **Version:** 0.1 Proposed. **Ngày:** 2026-12-05, Asia/Saigon.
Author: Connectivity owner agent / Software Architect; current sync main self-review. Profile phục vụ [Connectivity SRS](connectivity-manager-requirements.md). `9d6f645` có scoped Linux implementation và policy/native tests; [SWE.2](../swe2/core-services-architecture.md), [ICD](../swe3/core-services-interface-contract.md) và [report](../verification/core-services-verification.md) ghi exact scope. Actual privileged Linux run BLOCKED, không tự là deployed/accepted NET-SIM-1.
Nguồn topology: [SYS.3 Linux failover](../sys3/system-architecture.md#6-linux-failover-scope); authority/defaults và NET-DP gates ở SRS.
Ubuntu BBB là TCU test host, laptop là external fixture/control host; exact distro/kernel/build chưa inventory. Không cần modem, SIM hoặc network credentials.

## 1. Fixture boundary và control plane

Hai nhãn WIFI/CELLULAR dùng virtual Linux netdev có IP/routing/packet path thật; không đo Wi-Fi association, RF hoặc 4G/5G registration.
Harness có privilege tạo topology trước service startup; current fixed scope là pinned `/run/netns/tcu-core` (`tcu-ns` là tên proposal cũ), không tạo/xóa namespace hoặc sửa BBB host uplink. Current namespace/path constants thuộc adapter+runner trusted profile, không writable policy request; đổi values cần version/design/test impact.
Tables dưới đây giữ manifest/semantic intent. [Host runner](../../tools/check_connectivity_linux.py) provision isolated topology; [NetworkAdapter](../../sourceCode/services/connectivity/service/src/NetworkAdapter.cpp) thực hiện inspect/probe/route/FIB/canary thật khi đủ capability. Cloud run chỉ preflight và trả BLOCKED77 trước mutation. Semantic commands mục3 không là một public generic RPC API thứ hai; actual private methods ở SWE.3/ICD.

| Domain | Proposed placement / invariant |
|---|---|
| BBB management | Physical host interface/default route giữ nguyên; SSH tới BBB host tiếp tục sống khi cả2 simulated WAN paths down |
| TCU external plane | `tcu-core`: `wifi-sim0`, `cell-sim0`; app-equivalent new unbound sockets dùng selected default trong namespace này |
| Wi-Fi test gateway | `tcu-wifi-gw` namespace, peer veth và forwarding tới `tcu-endpoints`; có fault injection độc lập |
| Cellular test gateway | `tcu-cell-gw` namespace, peer veth và forwarding tới `tcu-endpoints`; không dùng selected Wi-Fi default để giả cellular path |
| Vehicle plane | `vehicle0` + fixed fixture-prefix routes; vcan0 trong đúng namespace chạy CAN clients/simulators; không chịu WAN policy |
| IPC/control plane | Driver SocketDesignService + service TCP endpoints trên namespace loopback theo binding proposed; loopback routes không bị switch; local CLI qua authorized namespace attachment từ BBB SSH |
| External simulators | Controlled probe responders/canary sink, broker/caster và vehicle peers trên laptop hoặc fixture namespaces; server location ghi actual manifest |

Nếu Driver placement đổi, integrator phải cung cấp fixed management route/interface được bảo vệ tương đương; không đặt control endpoint sau selected WAN default.
Loopback/netns không tự xác thực principal hoặc bảo vệ secret filesystem; IPC identity/ACL vẫn bắt buộc theo ADR-002 và NET-DP-004.
Gateway uplink/forwarding do harness sở hữu; có thể chỉ nối laptop controlled subnet, không bắt buộc Internet/NAT hoặc dùng public DNS.
Nếu dùng NAT cho fixture, harness phải pin NAT rules/counters riêng và giữ host management/in-vehicle routes; Connectivity không quản lý host NAT.

## 2. Address / route manifest proposal

Các addresses sau kế thừa SYS.3 cho **isolated test only**, không production IP, không lệnh được phép chạy trên host thật.
Harness phải kiểm tra subnet overlap với BBB/laptop hiện hữu trước setup; đổi fixture addresses cần manifest revision và evidence, không hardcode trong policy.

| Owned object | Proposed fixture value | Owner / mutation scope |
|---|---|---|
| WIFI interface/source/next-hop | wifi-sim0,172.22.10.2/30,172.22.10.1 | Harness tạo link/address; Connectivity quan sát, không association/radio control |
| CELLULAR interface/source/next-hop | cell-sim0,172.22.20.2/30,172.22.20.1 | Harness tạo link/address; Connectivity quan sát |
| WIFI probe policy | table101, source172.22.10.2 → WIFI gateway | Harness provision; route adapter validate readiness, không đổi qua selected default |
| CELLULAR probe policy | table102, source172.22.20.2 → CELLULAR gateway | Harness provision; route adapter validate readiness |
| App external default | Exactly one owned main default protocol186/metric4242 in tcu-core selected by Connectivity | Sole serialized writer; source-specific probe policies và protected entries không bị flush |
| Vehicle source/peer | vehicle0,172.22.30.2/30,host peer172.22.30.1 | Harness fixed specific routes tới manifest vehicle prefixes, không WAN default |
| Probe targets A/B | Two numeric fixture addresses + responder port/protocol in deployment manifest | Controlled server identities; no `.invalid`, broker auth hoặc arbitrary public host as health evidence |
| Canary sink | Controlled numeric destination in external fixture prefix; may share responder infrastructure but distinct nonce/transaction metadata | New unbound app-equivalent socket validates chosen route/egress; not MQTT/NTRIP |
| Protected set | Host namespace all routes; tcu loopback/local/address/probe source policies, vehicle prefixes and management/IPC routes | Non-owned entries immutable to Connectivity; conflict → audit/reconcile gate |

Probe target protocol proposal là bounded UDP nonce/echo tới fixture responder, ≤256B mỗi request/response; response phải match target/nonce/round/path.
ICMP hoặc TCP alternative chỉ dùng sau profile review nếu giữ timeout/byte/path semantics; không lẫn DNS resolution hoặc TLS/auth failure vào path health.
Hai targets phải có manifest fault-domain labels. Cả hai chết có thể là fixture failure, không đủ kết luận radio hoặc Internet toàn cục hỏng.
Source-bound probes và app-unbound canary kiểm hai điều khác nhau: path reachability và selected route effect; không thay bằng nhau.
App socket đã bind source/interface hoặc TCP session cũ có thể tiếp tục path cũ; test app recovery dùng new unbound connections và report riêng.

Current controlled responders:172.22.99.10/.11:37001, canary.12:37002 ở tcu-endpoints; gateway-endpoint links172.22.40.0/30 và172.22.50.0/30. Vehicle peer172.22.30.1 nằm endpoint namespace, không host default. Basic runner không host/Internet uplink/NAT; future broker/caster fixture là deployment extension cần review riêng. CAP_SYS_ADMIN chỉ harness tạo netns; service chỉ giữ NET_ADMIN/NET_RAW trong pinned scope trước worker threads.

## 3. Linux adapter / privilege semantic contract

Adapter có authenticated caller scope, supported schema, boot/netns/adapter instance và immutable operation/transaction identity.
Input là typed path ID + trusted manifest ref + bounded transaction fields, không shell command, arbitrary namespace/PID/interface/address/table hoặc route text.
Namespace identity phải là pinned kernel namespace handle/inode + deployment identity, không chỉ tên string có thể bị đổi/reuse.
Only one local route transaction active. Helper restart không tạo writer mới trước re-read/ownership reconcile; no two writers trên owned route set.
Kernel không có CAS cho mọi chuỗi route mutations; compare/recheck giúp phát hiện drift nhưng không tạo guarantee transaction nguyên tử với operator ngoài hệ thống.

| Semantic command | Required precondition / result |
|---|---|
| `InspectNetwork(scope)` | Read-only bounded snapshot link/address/path tables/protected entries/app route lookup; trả assessed_at và observed kernel fingerprint |
| `ProbePath(path,round,target,deadline)` | Bound source + expected interface/table; scheduled_start_at và deadline cố định; response≤256B, correlation exact; late reply không current hoặc kéo dài evidence age |
| `PrepareRoute(tx,candidate,expected_fingerprint)` | Verify scope, current protected set/fingerprint, candidate evidence/config fence; no mutation; trả plan hoặc CONFLICT/NOT_USABLE |
| `ApplyRoute(tx,plan,not_after)` | Same scope/owner/current plan; trước potential kernel write lưu monotonic effect_not_before_at; chỉ mutate owned external default/metric, giữ protected policies; uncertain retry không reset earliest effect window |
| `VerifyRoute(tx)` | Fresh OS lookup + app-equivalent new unbound canary proof; trả effect_observed_at và verification_completed_at riêng, route_effective_at chỉ khi có exact kernel marker; không dùng verify completion làm actual effect |
| `ReconcileRoute(tx)` | Re-read actual state after ack loss/partial apply/conflict; report actual current/historical/unknown; không blind replay hoặc destructive rollback |
| `CancelPending(tx)` | Stop new queued work, bound outstanding helper/probe lifetime; effect đã tới kernel phải inspect/reconcile, không coi cancel ACK là no effect |

SWE.2 có thể dùng netlink hoặc helper executable; phải chốt CAP_NET_ADMIN scope, dropped privileges, read/probe/canary rights và exit/cancel handling tại NET-DP-002/005.
Không cấp service quyền host-wide network administration; helper không được chấp nhận request chạy `ip route flush`, set global host default hoặc execute arbitrary shell.
Observed out-of-band foreign/default change làm ROUTE_OWNER_CONFLICT nếu không thể chứng minh safe owned state; freeze new mutations và tiếp tục status/probe read-only.
Explicit authorized reconcile/adopt hành vi cần NET-DP-002 decision; draft không cho phép silently delete operator state để đạt timing.
On apply timeout, đầu tiên query current tx + OS. Nếu chưa biết effect, không issue next write dựa vào giả định thất bại; hết2 s báo miss/UNKNOWN.
Nếu OS chứng minh old route healthy chưa đổi, được giữ verified old effective; nếu chứng minh candidate đã effective muộn, publish actual nhưng giữ original deadline miss.
Conservative publication deadline=earliest unresolved effect_not_before_at+500 ms; marker được chụp trước kernel write nên không muộn hơn actual effect, giữ nguyên parent SYS-NET-007.
Apply/verify/publication phải chung bound500 ms này đồng thời với decision+2 s; verify muộn không khởi tạo500 ms mới. Chỉ certified no-effect outcome được retire attempt window, không suy no-effect từ ack timeout hoặc late lookup.
Không có exact effect marker thì giữ interval [effect_not_before_at,effect_observed_at]; publication vượt conservative bound không được Pass parent nhờ publish ngay sau verify. Missing effect evidence trả timing UNPROVEN/MISS.
Profile conservative-bound miss phải tách parent verdict: chưa biết exact actual effect thì parent timing UNPROVEN; không ghi đã đo actual500 ms miss nếu chỉ lower-bound bị vượt.
UNKNOWN notification trước deadline không thay verified effective generation theo parent; late verified publication vẫn giữ miss/unproven. OOB effect không bound được cũng không tính discovery time thành effect time để Pass.

## 4. Policy, timers và configuration

| Parameter / semantic key | Proposed value / apply class / provenance |
|---|---|
| `preference` | wifi-first default; enum wifi-first/cellular-first; HOT; SYS-NET-004/009 |
| `probe.targets` | Exactly2 per path, controlled numeric endpoint refs; RESTART_REQUIRED; SYS-NET-003 |
| `probe.interval_ms` / `probe.timeout_ms` | 1000 /500, monotonic; RESTART_REQUIRED; existing SYS-NET target |
| `probe.failure_rounds` | 3 all-fail rounds; observed link/address/per-path route loss immediate unusable; RESTART_REQUIRED |
| `probe.evidence_validity_ms` | Latest on-time completed round valid trước scheduled_start_at+1500ms; next missing/unclosed slot at +1000+500ms → UNKNOWN/unusable, reset stability/streak; new proposed finite knowledge ceiling |
| `recovery_stability_ms` | 30000 continuous reachable before preferred-path preemption; Wi-Fi existing SYS target, cellular symmetry/HOT-change semantics new proposal |
| `route.deadline_ms` | 2000 from decision; ≤3 attempts, ≤500ms each apply+verify, ≤100ms each of2 backoffs, remaining300ms margin; no retry extends absolute deadline |
| `observe.effect_publish_ms` | 500 from actual effect, conservatively measured from pre-mutation effect_not_before_at; includes verification delay, never500ms after verification; independent of app reconnect |
| `scope` / interfaces / source routes / privilege | Trusted static manifest, RESTART_REQUIRED; values cannot widen caller privilege through ordinary config mutation |
| `override.max_ttl_ms` | 60000, test-admin only; monotonic expiry and same-ID immutable payload; new proposal, not durable preference |

Timers/scope/profile are fixed profile defaults, không arbitrary writable hot tuning knobs; catalogue adoption phải validate cross-field timing feasibility.
All changes except preference are RESTART_REQUIRED trong v1. Full owner target chứa restart difference giữ whole-owner WAIT_RESTART theo CONFIG-OWNER-1.
Existing catalog `fixture.connectivity.preference` chỉ là fixture ConfigMgr; actual `connectivity` catalogue/schema cần CP-006 + NET-DP-003 review.
Policy APPLIED khi full active policy snapshot installed; usable path, selected/effective route, app protocol và config receipt là observations riêng.
Startup UNKNOWN → first reachable evidence được chọn ngay; không đợi30 s khi chưa có healthy effective alternate. Current path unhealthy fallback cũng không đợi30 s.
Healthy alternate vẫn dùng trong preferred recovery; bất kỳ all-fail round reset stable_since ngay cả chưa đủ3 rounds đánh dấu path UNHEALTHY.
Rounds có monotonic scheduled_start_at mỗi 1000 ms, original deadline+500 ms; accept on-time boundary outcomes trước evaluate expiry. Missing/late slot không được fabricated thành success/failure, phải UNKNOWN/unusable tại evidence ceiling.
Completed all-fail slot refresh assessment age nhưng dùng threshold3 riêng; success history không bắt buộc còn mới qua hai fail rounds hợp lệ. Missing slot reset failure streak và stable_since vì continuity không được chứng minh.
Sau scheduler/adapter gap, fresh current-slot success bắt đầu HEALTHY/stability mới; skipped slots/late receipts không nối30 s. Mọi status/selection/apply phải kiểm now<evidence_valid_until trước dùng cached health.
Consumer cached AVAILABLE cũng hết confidence tại ceiling; thiếu owner assessment mới chỉ là cached knowledge unconfirmed, không tạo canonical UNHEALTHY fact ở consumer.
Observe dùng logical atomic Get-and-Observe fence: pin owner_instance/subscription/revision R và install successor latest slot dưới cùng publication authority; initial R precedes delivery newest R'>R.
Update R+1 giữa fence và initial delivery phải còn trong latest slot và được giao sau R dù đó là final update. Separate Get rồi subscribe không thay fenced current snapshot; không prove continuity thì gap/close+resync.
Binding có thể serialized atomic operation hoặc subscribe-first + bounded catch-up tương đương; schema encoding riêng mỗi service được phép, semantics và finite allocation phải giữ nguyên.
Proposal cellular-first/HOT newly preferred preemption cần30 s healthy evidence trong current owner instance; default Wi-Fi behavior không được sửa khi gate chưa review.
Override chọn healthy target trong approved paths; candidate down từ chối, không force fake AVAILABLE. Expiry/clear re-evaluate normal policy với evidence hiện hành.
Restart không restore volatile override; báo prior operation knowledge UNKNOWN nếu receipts mất, normal policy sau OS reconcile; exact retry từ old instance không tạo lại override.
Expiry không kéo dài vì Driver outage/retry; helper transaction phải pin expiry. Hết hạn trước activation thì reject/cancel; effect đã có phải reconcile và quay normal policy an toàn.

## 5. Finite budgets và overflow

Tất cả ceilings mới là Proposed, NET-DP-004/005 phải đo/confirm trước implementation; bytes bao gồm metadata/decoded payload theo bounded accounting.

| Resource | Count + byte/time ceiling | Admission / overflow |
|---|---|---|
| Probe targets/pending | 2 paths ×2 targets;4 in-flight total,1 round/path;≤256B/request/response;slot1000ms,deadline500ms,evidence ceiling1500ms from original slot | Không overlap/catch-up; missing slot→UNKNOWN/unusable và reset streak/stability, không duy trì HEALTHY bằng old result |
| Probe evidence retention | 8 completed rounds/path ×2 target records;≤256B/record, tổng≤8KiB | Ring overwrite oldest; stale result counter, không unbounded dedup list |
| OS inspection | 1 active sweep,≤16KiB snapshot,≤1000ms sweep cadence;1 latest pending sweep | Coalesce; oversized manifest/state → error, không allocate theo kernel flood vô hạn |
| Route work | 1 active tx +1 latest reevaluation; plan/result≤4KiB;1 canary/attempt≤200ms,≤256B request/response;decision→verify≤2000ms và effect lower-bound→publish≤500ms | Retry≤3 phải thỏa cả hai deadlines; uncertain effect giữ earliest marker, no extra writers hoặc verify-time deadline reset |
| Read/override/Observe IPC | ≤4KiB/request,≤16KiB/response;8 pending calls,≤32KiB aggregate request bytes,≤128KiB response bytes;≤1000ms status/initial Observe handshake | Config-owner full-target8KiB allocation riêng; reject OVERLOADED/oversize; failed initial handshake close/reject và release allocations |
| Observer | 8 consumers;1 latest-successor slot/consumer≤16KiB, aggregate≤128KiB; initial reply≤16KiB charge existing pending responses≤128KiB | Reject before registration nếu thiếu capacity; fenced initial-before-successor, coalesce final state; unknown continuity gap/close+resync |
| Config targets | 1 active +1 newest pending full snapshot≤8KiB each | Newer target replaces pending; fence rejects retired attempts, no arbitrary target history |
| Override receipt/history | 16 receipts≤1KiB each;120s monotonic retained history in instance;1 override≤60s | Full history reject new mutation before effect; exact retained retry returns same expiry/outcome |
| Internal control/audit | Queue32 items/32KiB; audit ring128 items/128KiB; reason rate5/s burst10 | Coalesce state work; reject commands requiring receipts; audit counters preserve drops |
| Owner resource target | RSS≤16MiB,CPU≤5% one core/60s, persistent log allocation≤1MiB | Measure owner+adapter share and Driver allocation separately; overrun requires profile/budget review |
| Stop target | Cleanup≤500ms and never beyond remaining Lifecycle cleanup deadline | Cancel new work; status of partial OS effect remains unknown unless inspected; no Internet wait |

Global RSS≤256 MiB/CPU≤60% one core/log32 MiB targets are inherited, unmeasured. Per-service budgets không chứng minh tổng deployment vừa BBB.
Manifest hỗ trợ đúng 2 paths, tối đa 4 addresses/path và32 protected route/rule entries, encoded OS snapshot≤16 KiB; vượt bound trả PROFILE_LIMIT/UNKNOWN, không silently truncate.
Frame/Stub/Looper/Driver queues, codec buffers, helper process/capture overhead phải accounted một lần đúng owner; source framework default không tự thay profile limit.
Out-of-band route flood, helper unresponsive và observer disconnect phải giữ local control bounded; không dùng unlimited retry để che lỗi môi trường.

## 6. Verification artifacts và implementation gates

Fixture manifest phải ghi kernel/Ubuntu versions, boot/namespace identities, actual interfaces/addresses/routes/rules, forwarding/NAT, target fault domains và privilege scope.
Scenario record cần test ID/build/config/profile/seed; expected/actual state; scheduled probe start/deadline/evidence expiry; decision/effect lower-bound/actual nếu biết/observation/verification/publication times; captures hai paths + route lookups + canary evidence.
Packet trace là verification artifact có byte quota riêng do harness pin; không bật persistent unbounded capture trong production owner.
Management SSH heartbeat, Driver loopback calls và vehicle flows phải chạy đồng thời với route switching để chứng minh protected scope giữ nguyên.
VNET-01..31 là planned full-case catalog; current state/native evidence trong [verification](../verification/core-services-verification.md) chỉ supports declared clauses, không tự PASS toàncase. Initial/final handoff, state scheduling-gap và delayed-proof behavior có selected tests; actual Linux route/netdev/packet/timing vẫn BLOCKED trên Cloud.
NET-DP-001 policy authority;002 kernel/privilege/ownership/egress;003 config adoption;004 IPC binding;005 timing/resource evidence;006 Lifecycle/override recovery có working disposition trong [SWE.2](../swe2/core-services-architecture.md). Native binding/scope code đã có; real Config/Lifecycle integration, aggregate resources và BBB/kernel acceptance chưa closed. Không đổi status mọi gate thành Done chỉ vì compile hoặc policy mock PASS.
