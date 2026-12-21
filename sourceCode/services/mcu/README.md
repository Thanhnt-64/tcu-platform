# MCU service

Internal IPC hiện hành không dùng Auth/HMAC/credential/role ACL theo user. [Profile](../../../docs/architecture/internal-ipc-profile.md) giữ native-session ownership và business guards; rebuild clients/services cùng nhau. Các report lịch sử bên dưới chỉ áp dụng revision được ghi.

MCU cung cấp partial-network leases và diagnostic transport cho ADA/RemoteDiag. Mỗi MCU service là một process. [Hướng dẫn build/chạy](../../diagnostic.md), [SWE.1/ICD](../../../docs/swe1/mcu-interface-contract.md), [thiết kế increment](../../../docs/swe3/diagnostic-v1-design.md), [evidence](../../../docs/verification/diagnostic-v1-verification.md).

`interface/Types.h` định nghĩa DTO C++ và schema record64-byte; `interface/IMCUMgr.h/.cpp` công bố và implement14 business methods với native `ServiceProxy<IMCUMgr>`/`ServiceStub<IMCUMgr>`, bounded plain binary codecs/native caller context; `service/include` giữ MCUMgr/CanTransport; `service/src` chứa implementation hiện hành và native Application entry point `main.cpp`. Không dùng JSON dispatcher hoặc Runtime riêng. [Checkpoint hiện hành](../../../docs/project/ipc-correction-progress.md) ghi rõ trạng thái review/test. MCUMgr không validate UDS SID/DID: nó kiểm route/profile/lease/transport bounds, trả complete ISO-TP PDU qua API records có source/cursor/ACK. RemoteDiag mới ghép các API chunks, ADA mới quyết định positive/negative/validation result.

Default backend là **SocketCAN/CAN_ISOTP**; `TCU_MCU_TRANSPORT=simcan` chọn engineering profile **SIMCAN-USERSPACE-V1** rõ ràng; default backend báo NOT_READY khi capability gates không đạt. Cloud chưa chạy được kernel wire acceptance. Fixture methods dùng được từ internal callers, không đòi TEST_ADMIN; các giới hạn inactive state/bounds/native owner-session vẫn giữ.

## V2 — kernel transport

V2 thêm `ICanTransport` private boundary: `CanTransport` giữ userspace SIMCAN, `KernelCanTransport` thực hiện Linux SocketCAN/CAN_ISOTP. `TCU_MCU_TRANSPORT=socketcan` chọn kernel backend; không có fallback ngầm. Profile cấu hình hai interface **vcan0/vcan1 đã UP**; service không tạo hoặc thay interface của host.

Kernel backend mở CAN_ISOTP cho từng physical receive channel; Linux thực hiện segmentation, Flow Control và reassembly. Raw sockets chỉ dùng functional SF, local-echo TX confirmation và quan sát timing/activity; không có bộ ghép ISO-TP thứ hai. Khi khởi tạo và arming, backend xác minh SO buffers (requested16384/effective≤32768), ClassicCAN/DLC8/padding00/BS8/STmin5ms/WFTmax0, interface và `max_pdu_size` trong4095..32768. Không chứng minh được giới hạn thì NOT_READY với capability reason.

TX completion dùng đúng các local-origin SF/FF/CF với payload/sequence/padding khớp request; functional raw SF đòi own-socket `MSG_CONFIRM`. Đây là **KERNEL_LOCAL_ECHO**, không phải `CAN_ISOTP_WAIT_TX_DONE`; không coi return từ send là complete TX. Physical send luôn nonblocking; cancellation không chờ toàn response. Close chạy ở một janitor thread, Quiescent=false tới khi kernel release thực sự xong. MCU chỉ nhả channel sau quiescence+quiet200ms; sau2s không an toàn thì quarantine/restart required. Raw send đã accepted nhưng thiếu echo làm backend NOT_READY, tránh old echo xác nhận nhầm send sau. Linux release trên kernel cụ thể vẫn phải đo; không tuyên bố mọi syscall/host đều dừng theo cùng timing.

MCU V2 cũng sửa lease pin/accounting, deadline-before-READY commit, tombstone retention theo đúng token đang held, trước-TX atomic arm rollback; thêm bounded transfer counters/timestamps để test retention/capacity. CAN bus-off terminalize active transfer và revoke network epoch/leases. Không parse UDS SID/NRC trong MCU.

### Chạy kiểm tra focused trong Cloud

```sh
mkdir -p build/diagnostic/tests
c++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -pthread \
  -IsourceCode/services/mcu/service/include \
  sourceCode/services/mcu/tests/kernel_transport_test.cpp \
  sourceCode/services/mcu/service/src/KernelCanTransport.cpp \
  sourceCode/services/mcu/service/src/CanTransport.cpp \
  -o build/diagnostic/tests/kernel-transport-test
build/diagnostic/tests/kernel-transport-test
```

Đã PASS C++17/warnings-as-errors và cùng test dưới AddressSanitizer+UndefinedBehaviorSanitizer (`detect_leaks=1`, `halt_on_error=1`). Test dùng injectable syscall boundary với real pipes cho poll readiness, kiểm gates/readbacks, arm rollback/noTX, exact585CF echo, complete4095 PDU/source, oversize, bus-off, cancel, blocking close/quarantine và uncertain raw TX. Đây là **unit/injected-platform evidence**, không phải kernel protocol integration.

### Chạy acceptance trên Ubuntu host có SocketCAN

```sh
python3 tools/check_mcu_kernel.py --report build/diagnostic/tests/kernel-host-report.json
```

Tool chỉ dùng existing vcan0/vcan1, không chạy sudo hoặc đổi host config. Sau capability probe, nó build C++ host test nếu cần, khởi động [kernel ECU peers](../../simulators/kernel_ecu_simulator.py) riêng, rồi chạy actual physical VIN/4095byte response và functional3ECUs trên2buses. Raw monitor đối chiếu585CF và BS8/STmin5ms FC, DLC8, no oversize TX và close/quiet. Test input/output thật là CAN frames/kernel ISO-TP, không phải MCU API response mocks.

Trong Cloud hiện tại, AF_CAN protocol1/6 đều errno97, vcan0/vcan1 và module allocation parameter không có: command đã chạy **exit77/BLOCKED**, report `build/diagnostic/tests/kernel-host-report.json`. C++ host test đã compile nhưng execute cũng exit77. Kernel code đã implement; **actual kernel wire acceptance còn BLOCKED**, không được suy PASS từ injected tests. Host runner chỉ bao phủ các scenarios đã liệt kê, chưa exhaustive kernel fault/soak/conformance.

SIMCAN V2 còn reject reserved FC STmin (`80..F0`, `FA..FF`) bằng FLOW_CONTROL_ERROR trước khi gửi CF; không diễn giải reserved value thành zero delay. `tests/simcan_flow_control_test.cpp` dùng peer UDP thật trao đổi TCF1 FF/FC/ACK: bốn reserved values bị từ chối/noCF, còn05 (5ms) vàF1 (100µs) truyền hoàn chỉnh. Build với CanTransport.cpp, C++17/warnings-as-errors; binary `build/diagnostic/tests/simcan-flow-control-test` đã PASS. Đây là userspace framebus protocol evidence riêng, không nâng kernel status.
