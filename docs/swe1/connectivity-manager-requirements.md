# SWE.1 — Connectivity Manager Software Requirements

**Document:** SRS-NET-001. **Version:** 0.1 DRAFT / Proposed. **Ngày:** 2026-12-05, Asia/Saigon.
**Profile:** NET-SIM-1 Proposed, Ubuntu trên BBB và laptop; chưa implementation, product verification hoặc baseline.
**Author:** Connectivity owner agent, vai trò BA / Software Architect. Scoped peer-agent review/disposition theo [platform review](../verification/core-platform-services-review.md); self-check không thay peer review.
Nguồn: [SYS.2](../sys2/platform-requirements.md#3-connectivity-và-routeinterface-linux), [SYS.3](../sys3/system-architecture.md#5-linux-failover-topology-và-quan-sát), [service catalogue](../sys3/service-catalog.md).
Contracts dùng chung: [CONFIG-OWNER-1](configuration-owner-contract.md), [Lifecycle SRS](lifecycle-manager-requirements.md), [ADR-002 IPC](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md).
Companion: [NET-SIM-1 network profile](connectivity-network-profile.md); diagrams [failover](diagrams/connectivity-failover.puml), [recovery](diagrams/connectivity-recovery.puml).

## 1. Authority, mục tiêu và phạm vi

User đã chốt mỗi business service một process độc lập; Wi-Fi ưu tiên, cellular fallback; phải đổi Linux interface/route thật; endpoint fault riêng không đồng nghĩa network fault.
User đã chốt phạm vi giả lập, BBB + laptop Ubuntu, không mua modem/radio, và tái sử dụng SocketDesignService cho IPC.
Không suy từ các agreement đó rằng mọi timer, quota, syscall, process placement hoặc policy dưới đây đã được user accept.

| Nhóm | Nguồn / authority | Trạng thái trong draft |
|---|---|---|
| Hai đường thật, bảo toàn management/in-vehicle, endpoint separation | User agreement ghi tại SYS.2/SYS.3 | Ràng buộc phải giữ |
| Probe 2 targets / 1s / 500ms / 3 rounds, Wi-Fi recovery 30s, route 2s, event 500ms | Engineering targets hiện có SYS-NET-003..007 | Kế thừa Proposed; không đổi ngầm |
| RSS tổng ≤256 MiB và CPU tổng ≤60% một core / 60s | SYS-OPS-009, chưa đo | Target toàn TCU, chưa chứng minh feasibility |
| Cellular-first recovery đối xứng, evidence ceiling1500ms, conservative effect marker, retry split, override expiry, quotas, schema | Đề xuất mới của author NET-SIM-1 | NET-DP-001..006 phải resolve trước affected code; không đổi parent500ms |
| Driver router và framework tại `d057cda` | User decision ADR-002 | Reuse accepted; binding/auth/deadline/runtime evidence còn mở |

Connectivity sở hữu path health, policy decision, một serialized route writer, OS reconciliation và NetworkStatus.
Linux adapter/helper thực hiện lệnh bị giới hạn phạm vi; helper không tự chọn policy và không thành business owner thứ hai.
Harness tạo namespace/veth/gateway, controlled probe targets và fault injection; đây là test equipment ngoài TCU business boundary.
Cloud MQTT App và NTRIP App sở hữu endpoint DNS/TLS/auth/session/reconnect; Connectivity không triển khai MQTT, NTRIP hoặc credential storage.
Wi-Fi / cellular chỉ là nhãn hai virtual Linux paths, không chứng minh association Wi-Fi, SIM registration, 4G/5G hoặc radio quality.
Không có modem AT/QMI, mua thiết bị, physical power cut, Internet availability guarantee hoặc migration TCP session liền mạch trong scope.

## 2. Ownership và data contract

`path_id = WIFI | CELLULAR`; `NONE` chỉ biểu diễn không có usable path; `UNKNOWN` biểu diễn knowledge chưa xác nhận.
`desired_preference`, `selected_path` và `verified_effective_path` là ba sự thật khác nhau; pending decision không xóa effective path còn healthy.
`NETWORK_AVAILABLE` cần current verified route tới usable path; service `READY` chỉ cần valid config và local control/OS adapter initialized.
Một service có thể READY, health DEGRADED và network UNAVAILABLE; mất Internet không tự làm local API NOT_READY.

| Field group / owner | Nội dung và semantics |
|---|---|
| Identity / Connectivity | schema/profile version, boot_id, clock_id, owner_instance, status_revision; revision tăng trong instance; IDs không có thứ tự từ điển |
| Configuration / owner + ConfigMgr | desired target_ref, actual_ref, preference đang active, config confidence và activation state; không biến receipt thành owner evidence |
| Policy / Connectivity | desired preference, selected_path, selection reason, policy mode NORMAL/TEST_OVERRIDE, override expiry, decision_id và pending transaction |
| Current effect / OS assessment | UNKNOWN/NONE/WIFI/CELLULAR, actual interface/address, scoped route fingerprint, verification state, network_generation và assessed_at |
| Mỗi path / Linux + probes | link UP/DOWN/UNKNOWN; address readiness; per-path route readiness; reachability UNKNOWN/HEALTHY/UNHEALTHY; failure streak; stable_since; evidence_valid_until; missing-round reason |
| Probe evidence / Connectivity | target IDs, round_id, scheduled_start_at, round_deadline, candidate_generation, result, sent_at/completed_at, last_success_at; late/duplicate/stale counters |
| Timing / Connectivity | failure_detected_at, decision_at, effect_not_before_at, route_effective_at nếu exact marker có evidence, effect_observed_at, verification_completed_at, published_at, last_progress_at; unknown dùng null/reason |
| Operational state / owner | lifecycle, readiness, health + reason; retry/route conflict/queue/drop counters; last-known effect chỉ là HISTORICAL khi current UNKNOWN |
| Endpoint / applications | Broker/caster reachability và auth là owner facts của app; NetworkStatus không phát minh trạng thái endpoint từ path probes |

Effect identity gồm path, interface/source và scoped route fingerprint; đổi địa chỉ hoặc route làm traffic path đổi cũng là effective change dù path label giữ nguyên.
`network_generation` là counter trong `owner_instance`; consumer so pair instance/generation, không so counter qua restart.
Sau restart current effect UNKNOWN tới khi re-read/verify OS; initial verified assessment có generation mới của instance, không tiếp nối persisted selected path.
`status_revision` có thể đổi vì health/probe/config trong khi network_generation giữ nguyên; selection chưa effect không được phát giả effective generation.
Snapshot trả timestamp gốc cùng snapshot_evaluated_at và UTC quality; receiver không reset age khi nhận IPC.
Consumer không được tiếp tục dùng cached AVAILABLE qua evidence_valid_until; thiếu current owner assessment thì cached health là unconfirmed/historical, không tự gán canonical UNHEALTHY.

| Observation | Selection / availability / effect interpretation |
|---|---|
| Startup, chưa có OS/probe evidence | selected UNKNOWN, current effect UNKNOWN; chỉ local status sẵn sàng |
| WIFI healthy, CELLULAR healthy, normal default | Chọn WIFI; chỉ báo effect WIFI sau route/egress verification |
| WIFI unhealthy, CELLULAR healthy, đang apply | selected CELLULAR; effect cũ còn được báo nếu verified, kèm usability hiện hành; không phát fake success |
| Healthy alternate, preferred đang recovery | Giữ alternate; stable_since chỉ phản ánh continuous reachable evidence của preferred |
| Missing scheduled round hoặc evidence hết hạn | Path UNKNOWN/unusable + PROBE_EVIDENCE_EXPIRED; reset stability, không suy completed all-fail hoặc tiếp tục cộng30s qua gap |
| Không path usable, assessment đã hoàn tất | selected NONE, network UNAVAILABLE; installed route có thể còn trong OS facts nhưng không được gọi available |
| Apply partial hoặc adapter knowledge mất | Current effect UNKNOWN + explicit reason; last-known route giữ HISTORICAL, không dùng như current proof |

`NONE` không yêu cầu destructive route removal: nó là policy result không có usable path, không phải permission flush routes.
Route lookup có thể vẫn trả installed old route trong outage; snapshot phải giữ route observation và usability riêng để consumer không suy connectivity từ route existence.

## 3. Semantic APIs và error model

Binding lên SocketDesignService Proxy/Stub/RPC/Driver là SWE.2; tên dưới đây là business semantics, chưa là wire IDL.
Driver giữ registry/routing/session/correlation; service vẫn kiểm tra authenticated operation scope. Caller payload `principal` không tự cấp quyền.
Driver TCP loopback và local CLI thuộc control plane cố định trong fixture; không đi selected external default route.

| Operation | Input / outcome | Deadline và ownership |
|---|---|---|
| `GetNetworkStatus` | Supported schema + request ID → coherent latest full snapshot, kể cả UNKNOWN/UNAVAILABLE; không đợi probe hoặc route switch hoàn tất | Trả ≤1s ở tải chuẩn khi local provider/IPC sống; Driver/provider mất trả typed timeout/unavailable qua client budget |
| `ObservePathChange` | Atomic Get-and-Observe semantics: subscription fence pin current snapshot R và register successor/latest slot trước publication tiếp theo; initial R rồi latest R'>R | Subscription/owner instance + fence revision xác nhận handoff; bounded coalescing, không lossless journal; continuity unknown phải gap/close + resync |
| `SetPreference` | CLI convenience chuyển vào ConfigMgr `ProposeChange(expectedRevision)` cùng request ID và full owner target | Không direct route RPC bypass config; persist outcome khác activation, timeout cần query cùng identity |
| Config owner reconcile/report | CONFIG-OWNER-1 full target + session/fence → actual_ref và activation outcome của policy | Không self-register schema; static deployed catalogue/defaults sẵn trước startup |
| `SetTestOverride` / `ClearTestOverride` | Authorized test-admin, operation ID, expected override revision, target, immutable expiry → bounded explicit outcome | Chỉ test profile; không sửa desired preference hoặc durable config; exact retry không gia hạn expiry |
| `GetOverrideResult(operation_id)` | Authorized caller trong cùng scope → retained immutable outcome + current validity, hoặc UNKNOWN/HISTORY_EXPIRED | Read-only, ≤1s; absent record không chứng minh no effect, old-instance mutation không tự replay |
| Lifecycle / Health integration | Consume accepted stop/context; publish progress/state với source instance/time | Ignition OFF không tự tắt network; Health không là dependency để khởi tạo read API |

`ObservePathChange` là tên canonical từ SYS.3; trong tài liệu, ObserveNetworkStatus chỉ là mô tả cùng latest-state contract, không thêm stream lossless thứ hai.
Supported errors: `INVALID_ARGUMENT`, `UNSUPPORTED_VERSION`, `PERMISSION_DENIED`, `NOT_READY`, `OVERLOADED`, `DEADLINE_EXCEEDED`, `DEPENDENCY_UNAVAILABLE`.
Owner-specific reasons: `CONFIG_CONFLICT`, `PENDING_RECONCILE`, `ROUTE_APPLY_FAILED`, `ROUTE_VERIFY_FAILED`, `ROUTE_STATE_UNKNOWN`, `ROUTE_OWNER_CONFLICT`, `NO_USABLE_PATH`, `OVERRIDE_CONFLICT`, `PROFILE_LIMIT`, `PROBE_EVIDENCE_EXPIRED`.
Không có usable path vẫn là successful status response kèm unavailable reason; không dùng RPC transport error thay business state.
Timeout mutation không chứng minh no effect. Query current override/config/OS transaction trước retry; không tự tạo operation ID mới để lặp effect.

Override envelope phải bind authenticated caller/scope, current boot/clock và owner_instance, operation ID, expected override revision, target cùng immutable expires_at/not_after.
Retained exact retry trong instance trả historical operation outcome cùng current override validity; retry khác payload cùng ID trả OVERRIDE_CONFLICT.
Lookup exact retained operation đi trước checks cho new mutation; receipt history đầy phải reject trước effect, không evict receipt còn trong retention để nhận mutation mới.
Unknown/expired hoặc old-instance operation không được tự admit lại; operator phải đọc current state và dùng request mới nếu vẫn cần override.
Observe không có durable acknowledgement cho mọi generation; mất continuity cho phép consumer thấy current generation sau nhiều lần switch đã coalesced.
Control deadlines vẫn áp dụng khi Internet vắng mặt; khi Driver/provider mất, client phải kết thúc local request bằng typed unavailable/timeout theo budget, không hứa provider chết tự trả reply.
Observe initial snapshot và registration phải có một logical linearization point cùng owner publication authority; không cho read R rồi install observer sau R+1 mà bỏ current R+1.
Tại fence: pin owner_instance/subscription identity và status_revision R, register bounded latest slot trước release authority; initial R phải precede successor delivery, mọi update sau fence coalesce vào slot revision>R.
Nếu R+1 là update cuối giữa fence và initial delivery, observer vẫn phải nhận latest R+1 sau initial R dù không còn update kích hoạt nào khác; không đòi nhận mọi intermediate revision.
SWE.2 có thể dùng serialized atomic Get-and-Observe hoặc subscribe-first với bounded catch-up/current-state fence tương đương; không bắt chung binary schema hay shared memory giữa services.
Separate GetNetworkStatus rồi subscribe không tự có continuity; Observe phải trả current fenced snapshot riêng. Driver/instance change, overflow hoặc không chứng minh fence thì báo gap/close + resync, không silently activate stream.
Initial Observe handshake có deadline≤1s ở healthy local IPC; nếu không hoàn tất phải close/reject với reason và release allocations, không giữ initial queue chờ vô hạn.

## 4. Software requirements

Mọi requirement bên dưới là Proposed refinement; cột parent dùng IDs tồn tại trong SYS.2, verification VNET là kế hoạch tại mục 7.

| ID | Yêu cầu có thể kiểm chứng | Parent | Planned verification |
|---|---|---|---|
| SWE-NET-001 | Connectivity phải là process business độc lập, sole policy/route-control owner của phạm vi external routes được manifest cấp; adapter/helper chỉ thực hiện scoped transaction, không sửa route ngoài manifest. | SYS-NET-001/006; SYS-OPS-006 | VNET-01/09/21 |
| SWE-NET-002 | Phải biểu diễn độc lập link, address/per-path route readiness, path reachability, desired preference, selected và verified-effective; không suy endpoint healthy hoặc readiness từ process running. | SYS-NET-001/002; SYS-OPS-001 | VNET-02/03 |
| SWE-NET-003 | Phải vận hành hai netdev có address và path-specific routing thật trong isolated fixture; probe mỗi path phải bind source/path để không thoát qua selected default của path kia. | SYS-NET-001/003 | VNET-01/04 |
| SWE-NET-004 | Observed link-down hoặc missing required path address/route phải làm path unusable ngay trong lần xử lý observation, không đợi ba probe rounds; detection latency khác reaction latency và phải ghi riêng. | SYS-NET-002/003/011 | VNET-05 |
| SWE-NET-005 | Mỗi path phải probe đúng hai controlled targets mỗi 1000ms, timeout từng target 500ms; hai targets chạy trong cùng round, ít nhất một success là round reachable; không dùng broker/caster auth để đánh giá round. | SYS-NET-003/008 | VNET-04/06 |
| SWE-NET-006 | Ba on-time completed rounds liên tiếp cả hai targets fail phải đánh dấu UNHEALTHY; success reset failure streak. Evidence chỉ current trước validity ceiling của mục6; missed/unclosed round làm UNKNOWN/unusable và reset streak/stability, không tính như all-fail. Startup/gap recovery cần fresh success trước chọn. | SYS-NET-003/004/010 | VNET-06/07/29 |
| SWE-NET-007 | Probe completion phải khớp owner_instance/path incarnation/scheduled round/target/candidate generation và original round deadline; duplicate, late hoặc stale results phải drop. Receipt time không gia hạn evidence; round mới sau gap không được nối old stability hoặc resurrect historical health. | SYS-NET-003/010; SYS-OPS-010 | VNET-08/16/29 |
| SWE-NET-008 | Default wifi-first phải chọn healthy Wi-Fi, fallback healthy cellular khi Wi-Fi unusable; NONE chỉ khi không path usable. Đang staging candidate không được báo NONE hoặc bỏ route healthy hiện tại. | SYS-NET-004/009 | VNET-07/10 |
| SWE-NET-009 | Từ cellular về Wi-Fi phải có 30s liên tục reachable với fresh evidence ở mọi scheduled round; all-fail, missing/expired round hoặc link/address/route loss reset stability. Không cộng wall elapsed qua evidence gap. Cellular-first đối xứng là proposal NET-DP-001, không đổi default. | SYS-NET-003/004/009 | VNET-11/12/29 |
| SWE-NET-010 | Decision phải pin reason, decision_at, config/override revision, candidate generation và current evidence; revalidate candidate/scope/fence trước apply. Candidate mất usable trước apply phải cancel/reselect mà giữ healthy effective path nếu còn. | SYS-NET-004/005/011; SYS-CFG-005 | VNET-10/13 |
| SWE-NET-011 | Trên controlled healthy fixture, verified effective route phải đạt ≤2000ms từ decision_at. Tối đa ba attempts chia cùng deadline; mỗi apply+verify attempt ≤500ms, hai backoffs ≤100ms/lần; không tạo deadline mới cho retry. | SYS-NET-005; SYS-OPS-004/010 | VNET-13/14 |
| SWE-NET-012 | Chỉ xác nhận effective sau scoped OS route lookup cho new unbound app-equivalent traffic khớp interface/source/policy và egress canary evidence. Verification phải giữ route query + packet trace trên cả paths; ack/lệnh/log label riêng không đủ. | SYS-NET-005/007 | VNET-01/14 |
| SWE-NET-013 | Mọi switch phải bảo toàn host BBB SSH/default, namespace loopback/Driver IPC, vehicle-specific routes và CAN/Ethernet/DoIP/SOME-IP fixture; không flush host/main tables ngoài owned entries. | SYS-NET-006; SYS-OPS-006 | VNET-09/21 |
| SWE-NET-014 | Apply/verify failure phải re-read OS trước báo effect. Nếu partial state chưa xác định thì current effect UNKNOWN, old fact HISTORICAL; chỉ giữ old effective khi OS evidence xác nhận. Không blind rollback ghi đè route operator hoặc phát false success. | SYS-NET-005/010; SYS-CFG-004 | VNET-14/15 |
| SWE-NET-015 | Phải phát hiện/reconcile manual out-of-band change trong owned scope; không tự xóa foreign entry. Khi ownership ambiguous, dừng mutation, báo ROUTE_OWNER_CONFLICT và audit; operator/harness giải quyết hoặc explicit adopt qua reviewed gate. | SYS-NET-006/010; SYS-OPS-003/006 | VNET-15/21 |
| SWE-NET-016 | Mỗi actual effective identity change phải có verified generation/snapshot published≤500ms từ actual effect theo SYS-NET-007. Dùng conservative effect_not_before_at trước kernel mutation làm immutable deadline lower-bound; verification_completed_at không bắt đầu500ms mới. Unknown/late verification phải báo uncertainty/miss, không false Pass hoặc false effective generation. | SYS-NET-007/011 | VNET-10/14/17/30 |
| SWE-NET-017 | Initial/reconnect Observe phải atomically pin full snapshot R và register successor/latest publication fence; final update R+1 giữa snapshot và delivery không được mất dù không có update sau. Không prove handoff continuity thì gap/close+resync; old-instance/duplicate/lùi snapshots không thay truth. | SYS-NET-007/010; SYS-OPS-010 | VNET-17/18/31 |
| SWE-NET-018 | Broker/caster DNS/TLS/auth/session failures riêng không trigger route flip khi path probes healthy. Apps tự reconnect theo generation; Connectivity không hứa TCP source migration, zero loss hoặc app recovery trong route budget. | SYS-NET-002/007/008/011 | VNET-19 |
| SWE-NET-019 | GetNetworkStatus phải trả coherent current/unknown snapshot ≤1s ở standard load, kể cả cả hai paths down, Health/Power/cloud absent; không block chờ Internet hoặc probe round hoàn tất. | SYS-NET-010; SYS-OPS-001 | VNET-02/20 |
| SWE-NET-020 | Observe dùng bounded latest slot với initial→successor ordering và origin timestamps; coalesce không được mất final current state qua registration/handoff. Initial reply có finite response allocation riêng; overflow/fence failure/disconnect phải gap/close+resync, không chặn control deadlines. | SYS-NET-007; SYS-OPS-010/011 | VNET-17/23/31 |
| SWE-NET-021 | Mọi API/config/report phải validate schema/size và channel-authenticated identity/role; Driver route/session ID hoặc caller principal field không là authorization. Read-only, config-modify, owner-report và test-admin phải tách quyền. | SYS-OPS-006/008/011; SYS-CFG-003 | VNET-21/23 |
| SWE-NET-022 | Probe/stability/retry/expiry/age/deadline phải dùng monotonic cùng boot/clock domain. UTC ±1h không đổi kết quả; restart tạo epoch mới, không dùng old stable_since như 30s evidence hiện tại. | SYS-OPS-004/005; SYS-NET-010 | VNET-11/16/22 |
| SWE-NET-023 | Startup phải validate static config và initialize local control/OS assessment trong SYS-LC-002 startup budget; network bắt đầu UNKNOWN. Không đợi Health, Power, apps hoặc runtime schema registration để bootstrap. | SYS-NET-010; SYS-CFG-006; SYS-OPS-001 | VNET-02/20 |
| SWE-NET-024 | Sau service/Driver/adapter restart hoặc resume phải resync current identities, config và OS; persisted selected path chỉ dùng debug. Probe/stability evidence phải lấy mới, và reconnect không tự replay route mutation đã timeout. | SYS-NET-010; SYS-OPS-012 | VNET-16/18 |
| SWE-NET-025 | Phải adopt CONFIG-OWNER-1 qua static owner catalogue, full immutable owner snapshots, expectedRevision/CAS ở ConfigMgr, session/fence và actual report; fixture.connectivity key trong catalog cũ không tự thành real owner registration. | SYS-CFG-001..006/007 | VNET-24/25 |
| SWE-NET-026 | Preference là HOT; full target có bất kỳ RESTART_REQUIRED difference phải WAIT_RESTART toàn owner. Activation chỉ sau validated policy/resources và current fence; unknown baseline PENDING_RECONCILE, cold NOT_INITIALIZED được full bootstrap. | SYS-CFG-002/004/005/007 | VNET-24/25 |
| SWE-NET-027 | APPLIED chỉ xác nhận actual full policy snapshot đã installed; không chứng minh usable path, route switch thành công hoặc endpoint reachable. Partial policy activation không rõ phải actual UNKNOWN, không echo desired như actual; route status vẫn riêng. | SYS-CFG-001/004/005; SYS-NET-002 | VNET-14/25 |
| SWE-NET-028 | Test override phải có authenticated test-admin, audit, same-ID dedup và expiry monotonic ≤60s; chỉ chọn usable path, không bypass protected-route/verify gate. Expiry/clear về normal policy, không reset expiry do retry hoặc restart. | SYS-NET-009; SYS-OPS-006 | VNET-26 |
| SWE-NET-029 | Invalid/oversized/unauthorized/conflicting requests phải reject trước effect và unbounded allocation; route outcome unknown phải tách typed transport timeout với business uncertainty, query trước new mutation. | SYS-OPS-001/006/011; SYS-CFG-003 | VNET-14/21/23/26 |
| SWE-NET-030 | Phải tuân finite count/byte/time budgets NET-SIM-1; không overlap probe rounds trên một path, không retry route/probe vô hạn, không queue mọi observer event. Saturation reject/drop/coalesce theo profile và tăng counter. | SYS-OPS-009..011 | VNET-06/23 |
| SWE-NET-031 | Ignition OFF/PARKED không tự disable path. Sau khi quan sát accepted stop hoặc stop authority UNKNOWN, chặn admission route/config/override mới; stop phải cancel probes và drain bounded, không đợi Internet, không xóa global host route hoặc kéo dài Lifecycle deadline. | SYS-NET-006/010; SYS-OPS-004; SYS-CFG-005 | VNET-20/27 |
| SWE-NET-032 | Phải report lifecycle/readiness/health độc lập và progress ít nhất mỗi2s khi owner sống; Health outage không dừng data/control plane. Report health không thay OS effect hoặc chứng minh process exit. | SYS-OPS-001/002 | VNET-02/20 |
| SWE-NET-033 | Logs/audit phải có owner/boot/clock, monotonic time, UTC quality, reason và correlation; rate-limit invalid floods, giữ counters; không log password/token/key hoặc application payload. | SYS-OPS-003/008 | VNET-21/23 |
| SWE-NET-034 | Chỉ scoped Linux adapter có privilege cần thiết trong tcu namespace; path service không được nhận arbitrary shell/route strings. Privilege loss trả explicit error, giữ local read API và không sửa host để chữa lỗi. | SYS-NET-006; SYS-OPS-006 | VNET-09/21 |
| SWE-NET-035 | Deployment phải giới hạn automatic restart cùng capability ≤3 trong60s, sau đó FAILED + operator retry; Driver failure không tự restart mọi app/service và không làm historical route thành current verified. | SYS-OPS-012; SYS-NET-010 | VNET-18/28 |
| SWE-NET-036 | Harness/evidence phải pin build/config/profile/fixture/fault domain, actual route/interface và packet trace, origin decision/effect times cùng expected/actual; thiếu Linux privilege phải BLOCKED, không thay label mock rồi Pass. | SYS-NET-001/005/011; SYS-OPS-009/013 | VNET-01/13/28 |

## 5. Configuration adoption và policy activation

Real owner đề xuất `connectivity`; catalog version/schema/binding phải chốt ở NET-DP-003 cùng CP-006, không sửa catalog fixture hiện hữu trong draft này.
Các tên key ở profile là semantic proposal; static deployment ship schema/defaults trước runtime, không phụ thuộc Health/Power/cloud.
`preference` enum wifi-first/cellular-first là HOT; interface/scope/probe targets/timing/profile/adapter privilege parameters là RESTART_REQUIRED trong v1.
ConfigMgr chịu CAS/persist; Connectivity không ghi desired store và không cung cấp parallel preference write path.
Whole-owner actual_ref chỉ đổi khi full policy snapshot được local serialized authority cài đặt, fence/session vẫn hợp lệ; việc route transaction theo policy có trạng thái riêng.
Ví dụ preference cellular-first đã APPLIED trong khi hai paths down: config active, network UNAVAILABLE; không giả APPLY_FAILED vì Internet vắng mặt.
Nếu policy prepare thất bại trước switch và xác nhận old policy còn active thì actual cũ LIVE; lỗi partial policy switch thì UNKNOWN/PENDING_RECONCILE.
Nếu chỉ route apply thất bại sau policy đã installed, actual policy vẫn có thể APPLIED; NetworkStatus phải báo route failure/UNKNOWN tách biệt, không rollback config receipt.
HOT preference re-evaluate current evidence; có path healthy hiện tại thì giữ đến khi candidate eligible; không chọn unusable path chỉ vì mới đổi preference.
Recovery/preemption 30s cho cellular-first và HOT preference đã đổi là đề xuất NET-DP-001; chưa được dùng để sửa SYS-NET-004 im lặng.
NET-SIM-1 đề xuất candidate newly preferred phải có 30s evidence trong instance hiện hành trước preempt healthy alternate; startup và unhealthy-current fallback chọn usable candidate ngay.

## 6. Finite resource / timing envelope

Chi tiết admission/drop nằm trong [profile](connectivity-network-profile.md#5-finite-budgets-và-overflow); các số mới là proposal, chưa đo.

| Resource | NET-SIM-1 proposed ceiling / behavior |
|---|---|
| Paths / targets / pending probes | 2 paths ×2 targets; tối đa4 in-flight probes tổng,1 round/path; per-target request/response ≤256B; timeout500ms; no unbounded catch-up |
| Probe/OS work | Probe evidence tối đa8 completed rounds/path;1 active route transaction +1 coalesced reevaluation;1 canary/attempt ≤200ms,≤256B request/response; ≤3 attempts chung2s; OS observation sweep ≤1s |
| Read/override/Observe IPC | Request ≤4KiB, snapshot ≤16KiB;8 pending calls /32KiB request bytes; config-owner full target có budget8KiB riêng; reject OVERLOADED; lower limits trước SYS64KiB |
| Observe | ≤8 consumers;1 latest slot/consumer ≤16KiB, tổng128KiB; coalesce +counter, disconnect lỗi bound; không journal |
| Config / override | Full owner snapshot ≤8KiB,1 active +1 latest target;16 override receipts,≤1KiB/receipt,retention120s; expiry≤60s,history full reject mutation |
| Logs / internal queue | Control queue≤32 items/32KiB; audit memory ring≤128 items/128KiB; per-reason log≤5/s burst10; system persistent log share≤1MiB proposal |
| Stop / process budgets | Owner cleanup target≤500ms trong remaining Lifecycle cleanup budget; RSS≤16MiB, CPU≤5% một core/60s proposal, bao gồm owner adapter share |

Limits là aggregate byte ceilings, không chỉ item count; decoder/chunks/Driver queues/helper lifetime phải nằm trong cùng charge, không nhân vô hạn ngoài bảng.
Tổng TCU RSS≤256MiB, CPU≤60% và log≤32MiB vẫn là SYS-OPS target chưa đo; allocation16MiB không chứng minh các service cộng lại khả thi.
Runtime adapter/kernel/Driver overhead và canary/capture costs phải đo ở NET-DP-005; quá budget cần review thay đổi có rationale, không gộp business process.
Route deadline2s bắt đầu decision_at; actual-effect-to-publish500ms riêng và bao gồm thời gian verify. Detection bằng ba rounds, 30s stability và app reconnect không nằm trong2s route budget.
Attempt chưa rõ kernel effect không được phát attempt kế tiếp như chưa xảy ra; re-read/reconcile trong remaining deadline hoặc kết thúc UNKNOWN/failure.
Deadline miss phải ghi miss, không đổi decision_at hoặc gọi late success là đạt timing; late OS observation vẫn cập nhật current state với timestamp riêng.

OS evidence list phải được bounded bởi manifest: đúng 2 external paths, tối đa 4 addresses/path và 32 protected route/rule entries, tổng encoded OS snapshot ≤16KiB.
State vượt supported manifest limit phải báo PROFILE_LIMIT/ROUTE_STATE_UNKNOWN, không truncate rồi tuyên bố protected routes đã được verify đủ.
Tối đa 8 pending responses ×16KiB =128KiB response bytes riêng với 32KiB request bytes và128KiB observer slots; Driver/transport phải charge cùng limits.
Observe initial reply dùng existing pending-response allocation≤16KiB; trong lúc delivery, observer có đúng1 latest-successor slot≤16KiB. Hết response/observer capacity phải reject subscription trước registration, không thêm hidden snapshot queue.
Round slots neo vào monotonic scheduled_start_at mỗi1000ms; cả hai target outcomes phải đóng round chậm nhất scheduled_start_at+500ms; scheduler không catch-up burst.
Latest on-time completed round chỉ giữ assessment current khi now<evidence_valid_until=scheduled_start_at+1500ms, tức deadline của next slot; origin mốc không đổi vì receipt/processing trễ.
Tại missing/unclosed round deadline, path thành UNKNOWN/unusable, reset stable_since và failure streak, tăng missing-round counter; không fabricate all-fail round hoặc giữ HEALTHY qua gap.
On-time outcomes của slot đóng đúng boundary được xét trước freshness của snapshot tại boundary; nếu không có complete slot hợp lệ thì expiry áp dụng khi now>=evidence_valid_until.
Fresh completed all-fail rounds vẫn refresh assessment age và dùng threshold3 hiện có; một/hai all-fail không bị đổi thành UNKNOWN chỉ vì last_success cũ, nhưng reset recovery stability ngay.
Sau gap chỉ fresh current-slot success mở HEALTHY/stable_since mới; late old-slot result không gia hạn ceiling. Mọi query/decision/apply re-evaluate expiry trước dùng cached health, kể cả owner vừa hết stall.
Failure detection_at là lúc owner có đủ evidence, không backdate tới lúc harness inject fault; harness giữ fault_at riêng để đo end-to-end detection.
effect_not_before_at được lấy ngay trước first potentially effective kernel mutation: lower bound≤actual effect; effect_observed_at là fresh OS observation, verification_completed_at là lúc đủ route+egress proof, published_at là publication riêng.
route_effective_at chỉ có giá trị khi exact kernel/trace marker đáng tin cậy; nếu không biết exact, giữ null và interval [effect_not_before_at,effect_observed_at], không gán verification time thành actual effect.
Publication deadline cố định effect_not_before_at+500ms, đủ bảo thủ để giữ parent actual-effect+500ms; apply/verify/retry/publication phải cùng thỏa deadline này và decision+2s, không cộng hai budgets tuần tự.
Conservative-bound miss là profile miss; nếu exact actual-effect time thiếu thì parent timing UNPROVEN, không khẳng định đã đo actual parent miss hoặc Pass chỉ bằng verification timestamp.
Earliest unresolved mutation lower-bound giữ nguyên qua timeout/partial apply/retry. Chỉ certified no-effect kernel outcome mới loại attempt khỏi effect window; OS lookup muộn không tự chứng minh chưa từng có transient effect.
Nếu verify chưa xong trước publication deadline: báo UNKNOWN/timing uncertainty nếu có thể, nhưng notification đó không đạt yêu cầu verified-generation của SYS-NET-007; late verified result phải giữ timing miss/unproven, không reset marker.
Out-of-band change dùng last verified-old OS observation làm conservative lower-bound nếu biết; không bound được actual effect thì parent timing UNPROVEN, không lấy discovery/verification time rồi Pass.
Explicit stop được adopted qua Lifecycle contract/manifest; new route/override activation phải đóng khi observed STOPPING hoặc stop authority chưa xác nhận.
Read/status và bounded reconciliation được phép trong stop cho tới process exit; cleanup không đợi Health ACK hoặc app protocol reconnect.
Stop khi transaction effect chưa rõ phải report unknown nếu còn kênh, nhưng không giữ process vô hạn để chờ inspect; outside enforcer chịu deadline cuối.
Lifecycle/Driver outage không tự tắt interface hoặc rollback host; khi authority UNKNOWN, retain existing data plane và chặn new external mutation cần gate.

## 7. Planned verification — tất cả NOT RUN

Đây là acceptance design, không test execution. Test harness cần scoped privilege; không chạy `ip`/network mutation trên host trong task tài liệu.

| Case | Procedure / expected evidence |
|---|---|
| VNET-01 | Tạo2 isolated paths, đổi default thật; route lookups + captures cả hai netdev + canary receiver chứng minh path/source đổi; mock label không đủ |
| VNET-02 | READY nhưng0 paths usable; link/IP/route/probe/endpoint states độc lập; status UNKNOWN khi chưa assess, không bịa endpoint state |
| VNET-03 | Link UP nhưng thiếu IP, missing path route rồi probe fault; từng layer có reason riêng, không gộp NETWORK_AVAILABLE |
| VNET-04 | Mỗi path2 targets, target A success/B fail; source-bind/captures chứng minh không probe Wi-Fi qua cellular default |
| VNET-05 | Inject link down/missing address/per-path route; ghi observed_at→unusable tức reaction, detection latency riêng, không đợi3 rounds |
| VNET-06 | Hai targets timeout500ms trong3 rounds1s; healthy→unhealthy đúng threshold;1 success reset; no overlap/catch-up flood |
| VNET-07 | Startup cả hai unknown, Wi-Fi healthy, rồi Wi-Fi unhealthy/cellular healthy; không chọn unknown, fallback đúng; cả hai unusable mới NONE |
| VNET-08 | Delay/replay old round/target/candidate replies và duplicate success sau deadline/expiry; receipt không refresh validity/stability, counters tăng |
| VNET-09 | Switch dưới SSH host + Driver loopback + vehicle TCP/DoIP/SOME-IP/vcan workload; compare protected routes/packets, host route unchanged |
| VNET-10 | Candidate staging giữ healthy effective path; candidate mất usable trước commit; cancel/reselect, không transient NONE hoặc false generation |
| VNET-11 | Wi-Fi recover29.999s/30s; xen một all-fail round trước30s, UTC nhảy; switchback chỉ sau continuous evidence mới đủ30s |
| VNET-12 | Cellular-first/HOT preference proposal: healthy-current preemption30s, failed-current immediate fallback; expected policy cần NET-DP-001 review |
| VNET-13 | Controlled healthy apply, retry1/2/3 trong same deadline; decision→verification≤2s và conservative effect lower-bound→verified publication≤500ms đều phải đạt; không cộng3×2s hoặc cộng500ms sau verify |
| VNET-14 | Drop ack, delay kernel effect, partial route/rule apply, verification failure; query actual OS, UNKNOWN khi ambiguous, không false APPLIED route hoặc blind next attempt |
| VNET-15 | Operator thêm/đổi owned/foreign routes giữa prepare/apply; conflict audit, preserve foreign entries, không blind restore old host state |
| VNET-16 | Kill/restart/resume giữa probe/stability/apply, persisted selected khác OS; fresh instance/current OS assessment, không restore30s hoặc accept old callback |
| VNET-17 | Subscribe/reconnect trong route switch,8 slow observers và gaps; fenced initial/current coherency, initial-before-successor ordering, coalesced timestamps giữ origin, resync đúng |
| VNET-18 | Kill/restart Driver/provider, late RPC/re-register; identity/scope re-authenticate, current resync, local read timeout hữu hạn; no route replay |
| VNET-19 | Broker/caster DNS/TLS/auth fail khi probes healthy; không route flip; app tạo new connection sau generation, không claim old TCP migration |
| VNET-20 | Start/stop khi no Internet và Health/Power/cloud absent; local status≤1s, startup≤10s, OFF giữ network; explicit cleanup≤500ms target |
| VNET-21 | Read-only caller mutate, forged principal, arbitrary namespace/route/shell target, privilege loss; reject/audit, host SSH/Driver/vehicle routes giữ nguyên |
| VNET-22 | UTC±1h, monotonic restart/boot mismatch, boundary timeout/expiry; timers không thay vì UTC, cross-epoch ages không được so trực tiếp |
| VNET-23 | Oversize/count/byte floods,8 observers + blocked reader, queue/log pressure; bounded reject/coalesce/drop counters, policy deadlines còn đo được |
| VNET-24 | Config conflict/duplicate expectedRevision, old session/fence/revision, full target HOT+restart field; no bypass, WAIT_RESTART toàn owner, actual không giả target |
| VNET-25 | Static config bootstrap không owner registration/Health/Power; APPLIED preference khi network down; policy partial failure khác route failure và actual UNKNOWN đúng |
| VNET-26 | Override thiếu role/unusable target/duplicate ID/changed payload/full history; reject đúng, retry không extend≤60s; expiry/clear/restart về policy và audit |
| VNET-27 | Stop race route apply/probe/config; close admission, bounded cancel/reconcile, không remove host routes; abrupt kill không final event guarantee |
| VNET-28 | Crash4 lần/60s, full reference load trên BBB; restart cap, resource/build/fixture evidence; thiếu privilege ghi BLOCKED, chưa đo giữ NOT RUN |
| VNET-29 | Scheduler/adapter stall sau success ở29s recovery; bỏ slot, query trước/tại/sau evidence ceiling, replay late old success rồi fresh success: UNKNOWN/unusable tại expiry, streak/stability reset; không switchback theo elapsed old30s; ba on-time all-fail vẫn riêng |
| VNET-30 | Kernel effect tại t, trì hoãn verify>500ms rồi publish ngay; parent timing phải MISS/UNPROVEN dù publish−verify≤500ms. Inject uncertain retry, kiểm lower-bound không reset; ordinary timely verify+publish đạt conservative≤500ms |
| VNET-31 | Pause initial delivery tại snapshot R, verify route R+1 rồi không gửi update nào nữa; initial/reconnect observer phải nhận R rồi latest R+1 trong finite slots. Inject fence/Driver-generation loss hoặc capacity full: explicit gap/close+resync/reject, không silent stale R |

## 8. Traceability, gates và handoff

| Parent set | Software allocation |
|---|---|
| SYS-NET-001/002/003 | SWE-NET-001..007,018,036: real dual paths, layered state và probe isolation |
| SYS-NET-004/009 | SWE-NET-008..010,025..028: preference, fallback, recovery và override |
| SYS-NET-005/006/007 | SWE-NET-010..017,020,031,034,036: effective route, protected scope và observation |
| SYS-NET-008/010/011 | SWE-NET-014..019,022..024,035..036: endpoint boundary, restart và timing attribution |
| SYS-CFG-001..007 | SWE-NET-025..027,029: real-owner adoption, CAS, full target, actual semantics |
| SYS-OPS-001..006/008..013 | SWE-NET-019..024,028..036: control/security/time/resources/evidence |

| Open point | Owner / resolution required before affected code |
|---|---|
| NET-DP-001 | User + BA/Architect: review cellular-first symmetry, HOT preference preemption/recovery30s, startup/fallback distinction và bounded override; giữ SYS-NET default khi chưa accepted |
| NET-DP-002 | Architect + Linux integrator: pin isolated topology/route manifest, exact Linux privileges/netlink or helper, scoped compare/apply/verify/reconcile, foreign-route conflict policy và real egress proof |
| NET-DP-003 | Connectivity + ConfigMgr owners: adopt actual catalogue/schema/profile, full-owner policy activation boundary/session/fence/report, cold init/restart và no circular bootstrap; CP-003/006 còn mở |
| NET-DP-004 | IPC architect/Developer: SocketDesignService binding/authenticated principal, atomic Observe snapshot/registration fence + bounded catch-up, Driver failure/resync/deadline mapping, finite codec/queue/handler bytes; resolve IPC-001..005 |
| NET-DP-005 | Developer + verification: confirm evidence expiry1500ms/missing-slot behavior, conservative effect lower-bound và kernel trace timing; prove route≤2s/actual-effect-event≤500ms/status≤1s/stop, finite resources/RSS/CPU on Ubuntu BBB; IPC-006 evidence |
| NET-DP-006 | Lifecycle/Connectivity/Integrator: scoped startup/stop manifest, outside enforcement khi Driver down, in-flight route outcome reconciliation và authorized override history/restart behavior |

Gate resolution phải có owner, decision/rationale và affected requirement/profile/test update; không đóng bằng việc có tài liệu hoặc mock tests.
Document links/IDs/PlantUML source được self-check; peer reviewer xác nhận CPR-001/002/003 RESOLVED AT DOCUMENT LEVEL sau author corrections. Chưa user acceptance hoặc baseline; toàn bộ VNET-01..31 **NOT RUN**.
