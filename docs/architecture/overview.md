# Architecture overview — Proposed, chưa baseline

## Những gì đã thống nhất về hướng

Ba tầng: Hardware/MCU-facing → Platform/Core → Application. Có nhiều process giao tiếp IPC.
Mục tiêu CAN, MQTT, SOME/IP, UDS, NTRIP và Wi-Fi/cellular. Interface/process cụ thể còn mở.

PlantUML source: [diagram](diagrams/system-overview.puml).

Diagram chỉ thể hiện phụ thuộc/trách nhiệm tổng quan; đường APP→OS là socket network. Core quản lý policy/route, không proxy packet.

## Candidate catalog từ trao đổi trước

- Hardware (5): Modem, Wi-Fi, GNSS Device, CAN Device, MCU Bridge.
- Core (6): Connectivity, Vehicle Data, Positioning, Vehicle Transport, Storage, System.
- App (4): Telemetry/Cloud, NTRIP, Diagnostic, SOME/IP.

15 candidate không phải 15 process đã cam kết. Job/config/security/time/power/observability là các concern cần phân bổ; không mặc định thêm daemon.

## Các điểm phải giải quyết trước P2

- CAN raw subscription khác ownership ISO-TP socket; DoIP connection/session thuộc ai?
- GNSS Device độc quyền thiết bị; positioning và correction flow dùng contract nào?
- Một thành phần có quyền cấu hình route; tránh xung đột với network manager của OS.
- Ai sở hữu queue/schema/retention, dùng storage library hay service?
- Cloud command → durable job: dedup, deadline, recovery và authorization.
- Readiness, restart, versioning và backpressure của mỗi IPC interface.

## Protocol mapping dự kiến

UDS → ISO-TP → CAN; UDS → DoIP → TCP/IP.
SOME/IP/SD → UDP/TCP/IP. MQTT → TLS/TCP/IP.
NTRIP chở RTCM, TLS theo caster; GNSS receiver phải tương thích mới đạt RTK.
Wi-Fi/cellular failover cho phép TCP reconnect; không cam kết seamless session migration.
