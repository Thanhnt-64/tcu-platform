# SYS.1 — Stakeholder requirements v0.2

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

Status: Consolidated for final review. Các nhóm nhu cầu đã được User đồng ý qua hội thoại ngày 2026-11-17 và các clarification 2026-11-18; bản tổng hợp này chưa được review toàn văn/baseline. Author: Assistant; stakeholder/reviewer: User. Không tuyên bố ASPICE compliance.

## Mục tiêu, stakeholder và boundary

Dự án học C++ embedded Linux/automotive telematics và quản lý dự án có truy vết. User vừa là người vận hành, developer và tester. Assistant hỗ trợ phân tích/thiết kế/triển khai; không phải independent assessor.
TCU trên BBB, môi trường BBB/laptop Ubuntu. Vehicle/ECU/GNSS inputs và correction receiver được giả lập; NTRIP client dùng caster test ngoài có sẵn. Không đòi mua phần cứng bổ sung; power loss/reset ECU không cắt điện/reboot BBB thật.
Actors ngoài: vehicle/ECU simulator, MQTT backend/consumer, GNSS receiver simulator, caster test ngoài (caster simulator/replay là công cụ test tùy chọn), CLI/test harness. Simulation không loại bỏ yêu cầu chạy protocol và thay đổi route/interface Linux thật.

## Nhu cầu đã được thống nhất

Mỗi STK là nhu cầu stakeholder. Cách đo và allocation được truy vết trong SYS.2/3. Đã có scoped software evidence ở các increment sau; chưa STK/system acceptance hoặc Ubuntu/BBB validation. IDs được cấp trong bản tổng hợp, không hàm ý user đã review từng câu chữ.

| ID | Nhu cầu | Nguồn agreement |
|---|---|---|
| STK-001 | Nhận external signal/data giả lập với scenario tái lập và fault injection | Simulation scope |
| STK-002 | Thu thập/chuẩn hóa trạng thái xe, phân biệt giá trị khả dụng/fresh/stale với tình trạng input hợp lệ/lỗi; consumer latest-state đồng bộ lại được khi connect/reconnect | Signal/quality review |
| STK-003 | Theo dõi ignition và nguồn độc lập; mất nguồn không cam kết flush/cleanup, chấp nhận mất phần chưa lưu; software stop khi còn nguồn là tình huống riêng | Lifecycle review |
| STK-004 | Quan sát riêng readiness/health; dependency lỗi không vô cớ làm dừng chức năng độc lập | Startup review |
| STK-005 | Chọn Wi-Fi/cellular theo policy cấu hình được, ưu tiên Wi-Fi, fallback và quay lại khi ổn định; không đảo đường liên tục | Connectivity review |
| STK-006 | Mô phỏng đổi interface/route Linux tác động thật tới kết nối app; phân biệt lỗi đường truyền với lỗi broker/caster | Explicit route requirement |
| STK-007 | Mất mạng vẫn xử lý local; ứng dụng tự phục hồi phiên, chấp nhận reconnect khi đổi đường | Connectivity review |
| STK-008 | Theo dõi vehicle data, vị trí và TCU qua MQTT; phân biệt latest state, event và diagnostic result, nhận diện dữ liệu cũ/gửi lại | Cloud review |
| STK-009 | Có offline store-and-forward hữu hạn khi không gửi được backend; mỗi business có queue/admission/retention policy riêng, diagnostic request quá tải bị từ chối có lỗi; quota và protection cụ thể phân tích SYS.2/3 | Cloud review |
| STK-010 | Nhận command qua cloud hoặc CLI, kiểm tra quyền, định danh/dedup và trả trạng thái/kết quả | Diagnostic/Cloud review |
| STK-011 | Thực hiện UDS jobs tới ECU giả lập, mở rộng nhiều ECU và bao phủ CAN/ISO-TP, Ethernet/DoIP | Diagnostic review |
| STK-012 | Phạm vi UDS: 0x22, 0x19, 0x11, 0x10 default/extended, 0x3E, 0x2C, 0x27; simulator 0x11 chỉ mô phỏng response, không yêu cầu reset ECU behavior | User chỉ định SID |
| STK-013 | Job có trạng thái/kết quả, deadline hữu hạn, điều phối tránh session conflict; mất cloud không tự hủy job đã nhận | Job review |
| STK-014 | Sau TCU restart, job đang chạy là interrupted, không tự thực thi lại; phục hồi kết quả đã lưu để gửi lại | Restart review |
| STK-015 | Cung cấp GNSS giả lập và fix/quality; NTRIP chọn mountpoint, xác thực, gửi GGA khi cần, nhận RTCM và chuyển receiver giả lập | Positioning review |
| STK-016 | Phân biệt GNSS availability với correction availability; reconnect và bỏ correction quá cũ; dùng caster test ngoài; local caster/replay tùy chọn phục vụ test, không yêu cầu tính nghiệm RTK thật | NTRIP review |
| STK-017 | SOME/IP client discover ECU/call method/subscribe event và server cung cấp vehicle state; xử lý mất/restart/subscription recovery | SOME/IP review |
| STK-018 | Quản lý cấu hình có validation, persist, báo giá trị thực áp dụng/restart; không mất bản hợp lệ trước; phản ứng khi cấu hình đổi do từng business định nghĩa, chưa áp đặt snapshot job hay transaction chung | System Management review |
| STK-019 | CLI quan sát mode/health/readiness và lỗi; correlation log giới hạn dung lượng, không lộ credential; version build/config và test traceable | Management/quality review |
| STK-020 | Timeout không sai khi UTC đổi; giới hạn CPU/RAM/disk/queue và phục hồi lỗi có kiểm soát; test reset về trạng thái biết trước | Management/quality review |

## Giới hạn / để sau

OTA/update từ xa, ECU flashing và điều khiển xe thật chưa thuộc scope. Không cam kết lưu vô hạn, seamless TCP migration hoặc tính toán RTK thật. Binder/Android là hướng mở rộng, chưa thuộc baseline bản đầu. User clarification: mỗi platform business service là một process riêng; số business service và app cụ thể được phân rã trong SYS.3/SWE.1/2.

CAN và SOME/IP triển khai độc lập, không yêu cầu hợp nhất signal hay arbitration. Hai protocol ở tầng khác nhau; việc hợp nhất chỉ xem xét nếu có nhu cầu mở rộng. Chi tiết signal, mode và SID semantics đã bàn được phân loại tại [SYS.2 inputs](../sys2/requirements-inputs.md). Phân rã/service candidates tại [SYS.3 inputs](../sys3/architecture-inputs.md).

## Các điểm mở và kế hoạch xử lý

| Vấn đề | Owner | Xử lý / impact |
|---|---|---|
| Ubuntu version/kernel, connection/debug và khả năng virtual networking | User + Assistant | Xác minh feasibility trước SYS.2/3 implementation; không mua phần cứng mặc định |
| Rate/latency/recovery/resource/retention budgets và priority cụ thể | User + Assistant | SYS.2 cần số đo/đề xuất có review trước acceptance test; chưa cam kết không mất dữ liệu tuyệt đối |
| Bảo mật cụ thể, quyền command/diagnostic, secret provisioning | User + Assistant | SYS.2 phân tích threat/access scenarios trước mở external command |
| Capacity/tiến độ | User | Còn mở, chặn dự báo lịch chứ không chặn requirement discussion |
| Phiên bản ASPICE PAM và mức tailoring | Cả hai | Chọn khi cần mapping chính thức; hiện khung học tập, không assessment |

## Review kết thúc vòng elicitation

Đã bao phủ vehicle, power/lifecycle, connectivity, cloud, diagnostic, positioning, SOME/IP và management; normal/error/recovery được thảo luận. Cần review bản tổng hợp, kiểm tra thiếu/mâu thuẫn và chấp thuận phạm vi/các open points trước đánh dấu baseline. SYS.1 tiếp tục khi nhu cầu thay đổi; không đóng vĩnh viễn theo waterfall.

## Clarification/change record — 2026-11-18

- Không giả định nguồn dự phòng hoặc thời gian app hoạt động sau power loss.
- Ignition/config thay đổi được cung cấp để từng business xử lý; event mechanism và phản ứng cụ thể thuộc SYS.2/3. Mở lại lựa chọn stale ignition tự đưa toàn hệ thống STANDBY, không coi đó là requirement hiện hành.
- NTRIP mặc định tạm dừng khi PARKED, cho phép cấu hình tiếp tục; chi tiết thuộc SYS.2.
- ECUReset target behavior ngoài scope response simulator. Loại giả định bắt buộc reset/reconnect/session-security-dynamic DID side effects.
- Không áp dụng policy queue chung cho mọi nghiệp vụ; không tự gán API overload thành UDS NRC.
- Nội dung cũ vẫn truy vết được qua Git và discussion record; clarification mới ưu tiên hơn các proposal cũ.

## Architecture constraint bổ sung từ user — 2026-11-18

Xây reusable automotive business platform (tham khảo tư duy AAOS/AUTOSAR Adaptive và contract CommonAPI, không claim tương thích). Platform có business API/event ổn định; mỗi business service một process. App tích hợp/giao thức bên ngoài nằm tầng trên và mở rộng độc lập, driver/adaptation giả lập tầng dưới. Remote Diagnostic workflow là platform business, tách Diagnostic execution; không để cloud transport sở hữu business job. Đây là constraint mới thay proposal gom 7 process, không thay protocol scope hoặc mô phỏng ECU response.

## Clarification và allocation hiện hành — cập nhật2026-12-19

Các tên/trách nhiệm diagnostic của đoạn2026-11-18 ở trên là mốc lịch sử. User sau đó chọn CLI→ADA→RemoteDiag→local Diagnostic hoặc→MCU→external ECU simulator; ADA validation/orchestration, RemoteDiag bridge, Diagnostic phục vụ chính TCU, MCU PN/CAN/ISO-TP. Xem [SYS.3](../sys3/system-architecture.md) và [diagnostic addenda](../sys2/remote-diagnostic-addendum.md). Cloud durable job/ACK/restart intent vẫn giữ ID; ngoài synchronous CLI increment, future workflow owner cần chốt trước triển khai. Không suy RemoteDiag bridge đã cung cấp durable jobs.

User chọn native binderSocket reuse và tiếp tục Power/Connectivity/VehicleData sau diagnostic. [Allocation/coverage](../sys3/implementation-allocation.md) liên kết20STK với system/software specs và scoped evidence. Code/progress không thay stakeholder intent: actual Linux route requirement vẫn cần actual proof, fixed configuration chưa đáp ứng live owner adoption. SYS.1 không thêm chi tiết class/API/timer từ code; nhu cầu/app deferred và constraints Ubuntu/simulation/mỗi business service một process giữ nguyên.
