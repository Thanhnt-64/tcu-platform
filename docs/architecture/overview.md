# Architecture overview — Proposed, chưa baseline

## Những gì đã thống nhất về hướng

Ba tầng: Hardware/MCU-facing → Platform/Core → Application. Có nhiều process giao tiếp IPC.
Mục tiêu CAN, MQTT, SOME/IP, UDS, NTRIP và Wi-Fi/cellular. Interface/process cụ thể còn mở.

```mermaid
flowchart TB
  subgraph EXT[External systems]
    ECU[ECU simulators: CAN / Ethernet]
    CLOUD[MQTT broker + backend]
    CASTER[NTRIP caster]
  end
  subgraph BBB[BeagleBone Black]
    APP[Application: telemetry / NTRIP / UDS / SOME-IP]
    CORE[Platform: connectivity / vehicle state / positioning / jobs / persistence]
    HAL[Hardware-facing: modem / Wi-Fi / GNSS / CAN / MCU bridge]
    OS[Linux drivers and network stack]
    APP --> CORE
    CORE --> HAL
    HAL --> OS
    APP --> OS
  end
  HW[Modem / Wi-Fi / GNSS / CAN transceiver / optional MCU]
  OS --- HW
  APP <--> CLOUD
  APP <--> CASTER
  BBB <--> ECU
```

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
