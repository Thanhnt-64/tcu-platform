# SYS.1 — Stakeholder requirements v0.1

Status: Consolidated for final review. Các nhóm nhu cầu đã được User đồng ý qua hội thoại ngày 2026-11-17; bản tổng hợp này chưa được review toàn văn/baseline. Author: Assistant; stakeholder/reviewer: User. Không tuyên bố ASPICE compliance.

## Mục tiêu, stakeholder và boundary

Dự án học C++ embedded Linux/automotive telematics và quản lý dự án có truy vết. User vừa là người vận hành, developer và tester. Assistant hỗ trợ phân tích/thiết kế/triển khai; không phải independent assessor.
TCU trên BBB, môi trường BBB/laptop Ubuntu. Mọi external signal/data được giả lập, có đường tích hợp caster ngoài tùy chọn. Không đòi mua phần cứng bổ sung; power loss/reset ECU không cắt điện/reboot BBB thật.
Actors ngoài: vehicle/ECU simulator, MQTT backend/consumer, GNSS receiver simulator, caster simulator/ngoài, CLI/test harness. Simulation không loại bỏ yêu cầu chạy protocol và thay đổi route/interface Linux thật.

## Nhu cầu đã được thống nhất

Mỗi STK là nhu cầu stakeholder. Cách đo và allocation sẽ được truy vết trong SYS.2/3; chưa có test Pass. IDs được cấp trong bản tổng hợp, không hàm ý user đã review từng câu chữ.

| ID | Nhu cầu | Nguồn agreement |
|---|---|---|
| STK-001 | Nhận external signal/data giả lập với scenario tái lập và fault injection | Simulation scope |
| STK-002 | Thu thập/chuẩn hóa trạng thái xe, phân biệt valid, invalid, stale và chưa có dữ liệu | Signal/quality review |
| STK-003 | Theo dõi lifecycle theo ignition và nguồn độc lập; khởi tạo, đỗ xe, dừng có kiểm soát và phục hồi sau mất nguồn giả lập | Lifecycle review |
| STK-004 | Quan sát riêng readiness/health; dependency lỗi không vô cớ làm dừng chức năng độc lập | Startup review |
| STK-005 | Chọn Wi-Fi/cellular theo policy cấu hình được, ưu tiên Wi-Fi, fallback và quay lại khi ổn định; không đảo đường liên tục | Connectivity review |
| STK-006 | Mô phỏng đổi interface/route Linux tác động thật tới kết nối app; phân biệt lỗi đường truyền với lỗi broker/caster | Explicit route requirement |
| STK-007 | Mất mạng vẫn xử lý local; ứng dụng tự phục hồi phiên, chấp nhận reconnect khi đổi đường | Connectivity review |
| STK-008 | Theo dõi vehicle data, vị trí và TCU qua MQTT; phân biệt latest state, event và diagnostic result, nhận diện dữ liệu cũ/gửi lại | Cloud review |
| STK-009 | Có offline store-and-forward hữu hạn, retention/priority khác nhau; telemetry có thể bỏ bớt, event quan trọng và diagnostic result có chính sách bảo vệ | Cloud review |
| STK-010 | Nhận command qua cloud hoặc CLI, kiểm tra quyền, định danh/dedup và trả trạng thái/kết quả | Diagnostic/Cloud review |
| STK-011 | Thực hiện UDS jobs tới ECU giả lập, mở rộng nhiều ECU và bao phủ CAN/ISO-TP, Ethernet/DoIP | Diagnostic review |
| STK-012 | Phạm vi UDS: 0x22, 0x19, 0x11, 0x10 default/extended, 0x3E, 0x2C, 0x27 | User chỉ định SID |
| STK-013 | Job có trạng thái/kết quả, deadline hữu hạn, điều phối tránh session conflict; mất cloud không tự hủy job đã nhận | Job review |
| STK-014 | Sau TCU restart, job đang chạy là interrupted, không tự thực thi lại; phục hồi kết quả đã lưu để gửi lại | Restart review |
| STK-015 | Cung cấp GNSS giả lập và fix/quality; NTRIP chọn mountpoint, xác thực, gửi GGA khi cần, nhận RTCM và chuyển receiver giả lập | Positioning review |
| STK-016 | Phân biệt GNSS availability với correction availability; reconnect và bỏ correction quá cũ; test caster local và tích hợp caster ngoài tùy chọn, không yêu cầu tính nghiệm RTK thật | NTRIP review |
| STK-017 | SOME/IP client discover ECU/call method/subscribe event và server cung cấp vehicle state; xử lý mất/restart/subscription recovery | SOME/IP review |
| STK-018 | Quản lý cấu hình có validation, persist, báo giá trị thực áp dụng/restart; không mất bản hợp lệ trước và không âm thầm áp dụng nhóm cấu hình một phần | System Management review |
| STK-019 | CLI quan sát mode/health/readiness và lỗi; correlation log giới hạn dung lượng, không lộ credential; version build/config và test traceable | Management/quality review |
| STK-020 | Timeout không sai khi UTC đổi; giới hạn CPU/RAM/disk/queue và phục hồi lỗi có kiểm soát; test reset về trạng thái biết trước | Management/quality review |

## Giới hạn / để sau

OTA/update từ xa, ECU flashing và điều khiển xe thật chưa thuộc scope. Không cam kết lưu vô hạn, seamless TCP migration hoặc tính toán RTK thật. Binder/Android là hướng mở rộng, chưa thuộc baseline bản đầu. Không chốt số process.

SOME/IP và CAN dùng nhóm signal riêng trước; nếu cùng signal phải có policy chọn nguồn. Chi tiết signal, mode và SID semantics đã bàn được phân loại tại [SYS.2 inputs](../sys2/requirements-inputs.md). Phân rã/service candidates tại [SYS.3 inputs](../sys3/architecture-inputs.md).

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
