# Power, Connectivity và VehicleData — build, chạy và đọc code

Ba business service hiện có executable riêng và native binderSocket Interface/Proxy/Stub thật. Đây là engineering increment để học và review; ConfigMgr/LifecycleMgr/HealthMgr runtime chưa được ghép. External input đều là fixture. Linux route backend có implementation riêng và test runner, nhưng actual namespace test trên Cloud hiện BLOCKED.

## Chạy nhanh

Dùng dependency hiện có trong [inventory](DEPENDENCIES.md), không tự tải runtime library khi build. Ubuntu là target; vòng kiểm chứng hiện tại chạy Debian/Linux x86_64 trên Cloud, chưa BBB.

```sh
git submodule update --init --recursive
make -j2 build-core-services
python3 tools/run_core_services.py
```

Tại prompt `core>`:

```text
status
wifi-down
status
wifi-up
hold-test
quit
```

Launcher khởi động Driver + ba service + một producer fixture bằng các process riêng. Không cần credential hoặc role environment; [internal IPC profile](../docs/architecture/internal-ipc-profile.md) giữ session ownership và business guards. Speed ban đầu60km/h, fuel50%; fixture gửi speed10Hz, fuel1Hz, ignitionOFF1Hz sau cạnhON→OFF. `hold-test` tạo/retry/release hold và đo expiry500ms thật. Hold chỉ được cấp trong parking epoch60s; restart demo nếu đã quá cửa sổ này. Ctrl+C/quit dừng và join các process; logs nằm trong ignored `build/core-demo-*`.

Trong status hiện tại, path `0=UNKNOWN, 1=NONE, 2=WIFI, 3=CELLULAR`; authority `0=UNCONFIRMED, 1=CONFIRMED`. `network.simulated=2/3` chỉ là policy effect giả lập, `network.verified=0` và `network.available=0` trong demo. Wi-Fi trở lại cần30s probe ổn định trước khi policy quay về. Giá trị số hợp lệ bằng0 khác UNAVAILABLE.

Build toàn bộ service hiện hành và kiểm tra:

```sh
make -j2 build-platform
make test-core-units
make test-core-services
make check-config-declarations
make review-check
```

Unit tests dùng clock điều khiển để kiểm chính xác các ranh giới thời gian. `test-core-services` chạy C++client/Driver/service thật và callbacks ngược, có9nhóm kiểm chứng. Python chỉ điều phối fixture/report; production protocol vẫn bounded binary typed RPC. Report mặc định: `build/core-services/integration-report.json`. Không dùng unit/policy fixture để xác nhận Linux route hoặc TTL15s/60s/120s thực tế.

## Từ API đến business

| Service | Bắt đầu đọc contract | Implementation / trách nhiệm |
|---|---|---|
| Power | [IPowerMgr.h](services/power/interface/IPowerMgr.h), [binding.cpp](services/power/interface/IPowerMgr.cpp), [Types](services/power/interface/Types.h) | [PowerMgr](services/power/service/src/PowerMgr.cpp) giữ state lock/observers; [PowerState](services/power/service/src/PowerState.cpp) giữ nguồn/ignition, parking epoch, finite holds và retained outcomes |
| Connectivity | [IConnectivityMgr.h](services/connectivity/interface/IConnectivityMgr.h), [binding.cpp](services/connectivity/interface/IConnectivityMgr.cpp), [Types](services/connectivity/interface/Types.h) | [ConnectivityMgr](services/connectivity/service/src/ConnectivityMgr.cpp) tách OS worker; [State](services/connectivity/service/src/ConnectivityState.cpp) chọn path/fence/override; [NetworkAdapter](services/connectivity/service/src/NetworkAdapter.cpp) làm netlink/UDP trong namespace cố định |
| VehicleData | [IVehicleDataMgr.h](services/vehicle-data/interface/IVehicleDataMgr.h), [binding.cpp](services/vehicle-data/interface/IVehicleDataMgr.cpp), [Types](services/vehicle-data/interface/Types.h) | [VehicleDataMgr](services/vehicle-data/service/src/VehicleDataMgr.cpp) đọc Power ngoài lock; [State](services/vehicle-data/service/src/VehicleDataState.cpp) decode CAN/quality/freshness và read-only ignition projection |

Một call mẫu: `core-services-cli` lấy `PowerMgrApi` qua `Binder::getService`, gọi `AcquireHold(request)` trên typed Proxy; concrete bounded plain payload codec → native Driver/Stub → `PowerMgr::AcquireHold` → `PowerState::Acquire` dưới state mutex → typed reply về Proxy. Sync RPC chạy trên native workers. InputMgr/Handler/MainLooper chỉ nhận external peer events, không biến response synchronous thành queued request. Vehicle gọi **public Power Proxy**; không include/link Power manager private implementation.

Mỗi service publish thêm simulation fixture API trên cùng endpoint/process và cung cấp reverse typed listener API cho consumers. Observe lấy initialR và đăng ký slot trong cùng lock. Consumer nhậnR rồi Activate; finalR+1 đến sớm vẫn được giữ để gửi.8slots, latest-state coalescing; callback50ms; stream-confidence lease1s, CheckObservation mỗi≤500ms. Gặp lỗi/mất lease phải bỏ current confidence rồi Observe lại. Heartbeat này xác nhận continuity của subscription, không là business apply-confirm.

## Linux route backend thật

Trên Ubuntu test host có `iproute2`, `sysctl`, CAP_NET_ADMIN/NET_RAW và CAP_SYS_ADMIN cho harness tạo namespaces:

```sh
python3 tools/check_connectivity_linux.py
```

Runner có thể mất khoảng40s. Nó từ chối reuse các namespace đã tồn tại, chỉ dọn những resource do chính lượt chạy tạo. Các tên cố định: `tcu-core`, `tcu-wifi-gw`, `tcu-cell-gw`, `tcu-endpoints`. Không nối uplink, NAT hoặc đổi default route host. Veth `wifi-sim0`/`cell-sim0` mô phỏng hai bearer; không có modem/Wi-Fi driver/RF thật.

Scoped adapter chỉ làm việc nếu process đã ở `/run/netns/tcu-core`, khác namespace PID1 và có expected pinned identity. Manifest source172.22.10.2/20.2, tables101/102; chỉ route default của owner protocol186/metric4242 được thay. Worker kiểm protected route/rule fingerprint, bound probes hai target/path, kiểm kernel FIB + một UDP socket mới không bind source/device, rồi mới công bố verified effect. Không có shell command hoặc arbitrary interface từ public API.

Runner thu header-only packet counters cho actual canary trên cả hai egress, thử link loss/fallback,30s recovery, protected vehicle route/rules và cleanup. Lỗi ACK không rõ outcome chỉ reconcile bằng đọc/verify, không blind-replay write. `BLOCKED`, exit77 khi host thiếu capability; phần privileged của runner chưa được chạy trên Cloud hiện tại. Sự tồn tại runner không chứng minh tất cả NET-SIM-1 clauses hoặc parent500ms timing.

Report ở `build/core-services/linux-report.json`; packet metadata chỉ xuất khi actual run. Native backend trước khi tạo worker tự giới hạn capabilities còn NET_ADMIN/NET_RAW trong pinned namespace. Invalid scope fail closed và không fallback thành fake Linux success.

## Spec, giới hạn và việc tiếp theo

[SWE.2](../docs/swe2/core-services-architecture.md), [SWE.3](../docs/swe3/core-services-detailed-design.md), [verification/trace](../docs/verification/core-services-verification.md) và [checkpoint](../docs/project/core-services-progress.md) giữ ownership, số liệu và gaps. Diagrams đều là PlantUML source.

- Power chỉ đánh giá advisory idle eligibility, không sleep/shutdown phần cứng. Inputs/gate hiện là simulation fixture; không thêm board-power API vào MCU.
- CAN adapter của Vehicle hiện là IPC fixture có frame/flags/sequence; chưa SocketCAN ingest. Decode speed/fuel là CAN profile gốc; ignition lấy Power với original timestamp/boot/generation. Power mất hoặc cache hết hạn giữ last-known và bỏ current authority, không tự bịa OFF/STALE.
- Preference dùng fixed WIFI_FIRST profile; `SetPreference` trả DEPENDENCY_UNAVAILABLE cho tới ConfigMgr runtime có owner adoption/persistence. Test override có TTL/CAS/immutable outcome riêng, không thay durable config.
- Lifecycle gate fixture hỗ trợ RUNNING/STOPPING/UNKNOWN, chưa có lifecycle orchestration/supervisor. Health registration, audit/budget đo CPU/RSS/native Driver bytes, actual network faults/restart/timing và Ubuntu/BBB acceptance tiếp tục được theo dõi trong trace.

Một implementation hiện hành/service; không thư mục version song song, generic RPC core, dependency runtime mới hoặc singleton cho toàn hệ thống. Submodule binderSocket vẫn pin085a152; `build/diagnostic/bin` được tái sử dụng cho cả7service, tên thư mục build này không phải một implementation khác.
