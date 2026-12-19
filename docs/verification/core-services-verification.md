# Power / Connectivity / VehicleData — verification và trace

Object: engineering increment sau diagnostic correction `a6c1095`, branch `project-setup`. Main agent là author, tester và direct/self-reviewer; không independent review hoặc user acceptance. Ba service riêng process, native typed binderSocket pattern theo ADA, một implementation hiện hành. [Source guide](../../sourceCode/core-services.md), [SWE.2](../swe2/core-services-architecture.md), [SWE.3](../swe3/core-services-detailed-design.md), [checkpoint](../project/core-services-progress.md).

## Evidence đã chạy

Môi trường Cloud Debian13/Linux6.18 x86_64, GCC14.2/C++17, pinned binderSocket085a152 và existing Asio/OpenSSL; target Ubuntu/BBB chưa chạy. Các con số engineering profile chưa là user baseline. Evidence được chốt sau final source checks ở [execution report](evidence/core-services-checks.json), [native IPC](evidence/core-services-ipc.json), [diagnostic regression](evidence/core-services-diagnostic-regression.json), [Linux capability report](evidence/core-services-linux.json) và [source hashes](evidence/core-services-source-hashes.json).

| Suite / command | Kết quả / phạm vi |
|---|---|
| `make -j2 build-platform` | Compile/link native Driver,7service và2C++CLI; warnings treated as errors |
| `make test-core-units` |13groups:4Power,4Vehicle,5Connectivity. Controlled clock, không wall-clock acceptance |
| ASAN+UBSAN focused units | Instrument project support/interfaces/State/test units, native binder objects reused uninstrumented. Không sanitizer proof cho service workers, Driver hoặc kernel |
| `make test-core-services` |9native separate-process groups; cases cụ thể ở bảng dưới |
| Existing diagnostic fast suite |17groups PASS sau shared primitive/identity additions; long retention không chạy lại vì diagnostic business/old wire primitives không đổi |
| `make check-config-declarations` | ConfigMgr headers và declaration TU compile; không tự triển khai Config business |
| `make review-check` | Format, native architecture guards, links/IDs/PlantUML structure, staged/unstaged whitespace. Không thay architecture review hoặc runtime tests |
| `python3 tools/check_connectivity_linux.py` | **BLOCKED / exit77**, không NET_ADMIN/SYS_ADMIN; không namespace mutations, hostroute bytes unchanged. Privileged runner path chưa thực thi |

| Native case | Scenario và ý nghĩa |
|---|---|
| CORE-IPC-01 | Real Driver/3services/C++Proxy; startup chưa có input trả unavailable, trusted read role hoạt động, read-only caller không ghi fixture, schema không hỗ trợ bị từ chối |
| CORE-IPC-02 | Reverse typed callbacks thật: initialR trước successorR+1, final update không cần trigger mới, heartbeat continuity,8+1capacity, slow consumer bị đóng và CheckObservation yêu cầu resync; API owner khác vẫn tiến triển |
| CORE-IPC-03 | Long-lived producer gửi CAN speed60/fuel50 và Power projection qua IPC; selected Wi-Fi chỉ simulated, không giả NETWORK_AVAILABLE |
| CORE-IPC-04 | Actual500ms hold expiry, exact immutable replay, concurrent same-ID chỉ grant một lần, release và owner-disconnect giữ expiry hữu hạn; không thay wall-clock15s/60s/120s tests |
| CORE-IPC-05 | Simulated Wi-Fi link down chọn cellular; không claim kernel/interface effect |
| CORE-IPC-06 | Power process dừng thật, Vehicle bỏ current ignition authority nhưng giữ last-known và local speed/fuel API |
| CORE-IPC-07 | Actual graceful stop sau callbacks/dependency loss, exit0; measured milliseconds trong report, không universal hard-real-time/Lifecycle proof |
| CORE-IPC-08 | Linux mode ngoài pinned namespace fail closed, không đánh ready/available, hostroute bytes unchanged |
| CORE-IPC-09 | Thiếu credential: startup từ chối trước publication |

## Main direct review

Main lần theo actual hold call: C++CLI → `getService<PowerMgrApi>` → `PowerMgrProxy::AcquireHold` → native Driver/PowerMgrStub → verified caller scope → PowerMgr lock → PowerState → typed authenticated reply. Vehicle→Power dùng public Proxy; không liên kết private manager. Linux worker và observer callback chạy ngoài business lock. [Architecture](../swe2/core-services-architecture.md) ghi allocation/capability scope; mechanical guards không tự chứng minh những điểm này.

- Cả9business/fixture/listener families có concrete Proxy/Stub implementation `.cpp`, finite DTO codecs và native API IDs. Sync API không đi vòng qua generic operation-string runtime. Main/fixture request wire ceiling4KiB, reverse callback16KiB; driver framing/global byte accounting là gate riêng.
- Managers được tạo bằng shared ownership trước khi start worker. Fixture bridge giữ weak owner. Peer disconnect đưa scalar endpoint vào bounded/coalesced InputMgr/MainLooper. Stop chặn admission, signal bounded worker, join trước Process stop; không singleton/detach hoặc giữ mutex qua RPC/OS/callback.
- Observe reserve initial+slot atomically, explicit Activate fence, one latest successor, bounded8slots. Timeout/mất callback đóng logical subscription, confidence lease/CheckObservation làm consumer phát hiện gap kể cả khi không gửi được gap event. Không phải lossless history hoặc owner apply ACK.
- Clock dùng Linux boot ID + process generation + monotonic origin. Token khác public hold ID. Retained outcome lookup trước new deadline/eligibility; owner instance lấy từ authenticated caller. Reserve receipt có trạng thái OUTCOME_UNCERTAIN trước effect, copy-complete trước move result để tránh default OK khi allocation fail; chưa có injected allocation-failure test, không claim exhaustive OOM proof.
- Linux scope pin và capability restriction diễn ra trước worker. Không input shell/arbitrary namespace, host route flush hoặc lệnh apply từ test API. Canonical fingerprint giữ unknown/nested route attrs, bỏ volatile cache-age attrs; explicit kernel FIB/source/interface + new unbound canary là điều kiện verified. Uncertain ACK giữ pending context/read-only reconcile, không blind write lại. Privileged path chỉ compile/review, actual proof vẫn BLOCKED.
- Không thêm linked runtime library. support chỉ finite codec, clock/host identity/auth. Submodule pin/source giữ nguyên; native build-copy adaptation tái sử dụng đúng adapter của diagnostic.

## Findings đã sửa

| Finding | Expected / sửa / evidence |
|---|---|
| StartupOFF acquire bị INVALID_REQUEST | Epoch rỗng là startup không có budget, trả HOLD_BUDGET_UNAVAILABLE. Unit regression giữ classification, không tạo epoch giả |
| Gate/current input resync | Equal-revision current snapshot được restore authority mà không đổi origin; obsolete/inconsistent resync không phục hồi source/gate hoặc mở STOPPING. Power/Network regression |
| Vehicle bucket reorder | Pinned ingress cũ lấy mutex muộn làm refill clock lùi, frame kế tiếp được thêm capacity. Added test FAIL trước sửa; dùng max(bucketAt,ingress), counter-only revision update. Test giữ nguyên assertion |
| Harness observer count | Harness đếm4groups trong khi C++ thực thi3named groups. Sửa theo3tên thật; không thay production assertion. Failure summary lưu trong execution evidence |

## Requirement allocation và verification scope

Các ID phía dưới giữ nguyên ở SWE.1. “Covered” chỉ là clauses trong selected profile có code và test nêu rõ; không tự nâng toàn requirement thành Verified. Planned VPWR/VVD/VNET cases trong SRS là đầu vào rộng hơn các case đã thực thi. Bảng này bao phủ100requirement IDs theo nhóm, không đổi parent trace SYS.2/3.

| SWE.1 IDs | Implementation / executed evidence | Giới hạn còn lại |
|---|---|---|
| SWE-PWR-001..007 | PowerState Input/Snapshot; quality, last-valid/origin, unknown/lost, generations; Power units +IPC01/03 | No physical input/UbuntuBBB; abrupt physical-loss campaign chưa chạy |
| SWE-PWR-008 | PowerMgr Observe/Activate/Check; IPC02 | Native reconnect tự động/Driver outage/slow consumer toàn interleavings chưa exhaustive |
| SWE-PWR-009..011 | Fixed60s epoch, startup/restartOFF budget0, replacement fence; controlled units | Real60s/reboot campaign chưa chạy |
| SWE-PWR-012..017 | Acquire/Renew/Release, ownership/TTL/epoch/capacity; units+IPC04 | Actual15s boundary/multiowner soak chưa chạy |
| SWE-PWR-018..022 | Immutable envelope/deadline/result history/resync; units+IPC04 | Native Driver aggregate budgets/allocator fault injection còn mở |
| SWE-PWR-023..026 | Conservative eligibility/gateSTOPPING/release during outage; units+IPC07 | Lifecycle orchestration/stop deadline participant chưa có, không physical sleep |
| SWE-PWR-027 | Fixed profile reference only | **Deferred** Config owner adoption/persistence/activation |
| SWE-PWR-028..032 | Typed context/ListHolds/reasons, bounded maps/read availability, no physical mutation; units+IPC01/06/07/09 | Health integration, process resources/audit policy chưa accepted/measured |
| SWE-VD-001..010 | VehicleDataState.Frame/Snapshot; original22vectors, last-valid, zero, stale/ingress/source; units+IPC01/03 | IPC CAN fixture, chưa SocketCAN ingest hoặc actual load/timing campaign |
| SWE-VD-011..014 | Typed Power projection, clock/generation/revision/fresh-boundary cache; units+IPC03/06 | Polling current read, chưa owner Observe stream/reconnect campaign đầy đủ |
| SWE-VD-015..018 | ReadSnapshot/ReadSignal/GetStatus/Observe fence, finite latest slots; units+IPC02 | ReadSignal nhận SignalId nhưng trả whole coherent snapshot; caller chọn field, không coi mọi performance clause closed |
| SWE-VD-019..025 | Read/auth/startup/stop/no fakevalue, counters/tokenbucket, dependency isolation; units+IPC01/06/07/09 | Driver byte accounting, all-storm/overflow/resource/health/audit evidence còn mở |
| SWE-VD-026..027 | Fixed VD-SIM-1/profile ref | **Deferred** Config current owner-target/adoption/activation |
| SWE-VD-028..032 | Bounded local state, source reconnect/Stop guards/reason counters; unit+IPC02/06/07 | HealthMgr/register/report, measured process/log/performance limits chưa có |
| SWE-NET-001..003 | ScopedLinux manifest/namespace/single owner +fixture separation; compile+IPC08 | **BLOCKED** actual dual-path Linux route/packet acceptance |
| SWE-NET-004..009 | Path readiness/two-target/3failure/evidenceexpiry/30sstability policy; controlled units+IPC05 | Real probe/drop/recovery campaign BLOCKED; no modem/RF |
| SWE-NET-010..016 | Immutable RouteDecision/fences/onewriter/canonicalOS/FIB/canary/read-onlyreconcile, originaleffecttiming; stateunits | **BLOCKED** actual kernel ACK/drift/fault/restart and effect-to-observer/parent timing proof |
| SWE-NET-017..024 | Local typed reads/Observe/roles/clock/startup/dependency guards; units+IPC01/02/08/09 | Full Driver outage/reconnect/restart campaign/OS measurements remain |
| SWE-NET-025..027 | Fixed WIFI_FIRST; preference write returns DEPENDENCY_UNAVAILABLE | **Deferred** Config desired-vs-active owner contract; không fake apply |
| SWE-NET-028..030 | TTL/CAS/immutable override, receipts/probe bounds; controlled units | Native aggregate IPC byte quotas, real timing/load chưa closed |
| SWE-NET-031..036 | Gate/stop/readiness/capability restriction/scoped fixture runner; IPC07/08 | Lifecycle/Health/structured audit/restart supervision +actual evidence/timing/resource budget còn **Deferred/BLOCKED** |

## Follow-up gates

TASK-041 giữ increment code/evidence cho user review; TASK-042 giữ actual scoped Linux/Ubuntu acceptance. TASK-024 giữ project verification strategy/SoftwareItem allocation. CP/LP/PP/VD/NET gate được refine bởi design ở đây, không tự closed chỉ vì có executable.

1. Chạy Linux runner trên isolated Ubuntu có capability; kiểm cả failure ACK/drift/restart và publish timing, không lấy fixture PASS thay NET-SIM-1.
2. Chốt/implement ConfigMgr runtime rồi adopt desired/active owner contracts, Lifecycle participant/supervisor và Health report. Hiện fixture gate startup UNKNOWN chặn holds/routes; Config write không thành công giả.
3. Đo native Driver/service aggregate bytes, queue/RSS/CPU/log budgets và overload/peer/restart storm trên Ubuntu/BBB; không suy từ item-count caps hoặc run ngắn.
4. Add allocation-fault, full callback/Driver disconnect/reconnect, longer wall-clock TTL/epoch/history và soak/resource campaigns theo impact. Existing controlled tests không thay những phép đo này.
5. Mỗi correction cập nhật trace/spec/evidence; chỉ một current implementation, một commit mới mỗi lần user yêu cầu publication, không rewrite history đã publish.
