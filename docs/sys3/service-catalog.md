# SYS.3 — Service/process catalog v0.2

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

Engineering allocation cập nhật2026-12-19; chưa baseline hoặc Ubuntu/BBB acceptance. [System architecture](system-architecture.md), [SYS→SWE allocation](implementation-allocation.md), [SWE.1 index](../swe1/README.md). Current executable/evidence pins: diagnostic `a6c1095`, core `9d6f645`.

Mỗi business owner có process riêng. Inventory11service SRS gồm10platform owners và1MCU adaptation;4app candidates để sau.7services có executable, Config là declaration skeleton,3core owners còn draft. Driver là infrastructure process riêng; external simulators/CLI không tăng số business services. Process không mặc định là SoftwareItem; formal verification allocation còn review.

## 1. Platform và adaptation services

| Service / process | Owned business và public contract | Dependencies / failure behavior | Current state và trace |
|---|---|---|---|
| PowerMgr / power-service | Canonical source/ignition/quality; epoch/hold/outcome/idle eligibility; GetPowerContext/ListHolds/Acquire/Renew/Release/Observe | Input/gate authenticated fixture; gate unknown chặn new hold, không chặn read; no physical sleep | Executable; SYS-PWR-001..008; [SRS](../swe1/power-manager-requirements.md), [design](../swe2/core-services-architecture.md), [evidence](../verification/core-services-verification.md) |
| LifecycleMgr / lifecycle-service | Operating context và software stop coordination; Get/ObserveContext, RequestSoftwareStop | Power context, owner stop participants, independent supervisor/enforcer; hold không kéo deadline stop | Draft; SYS-LC và SYS-LCM; [SRS](../swe1/lifecycle-manager-requirements.md). Fixture gate không là Lifecycle runtime |
| ConfigMgr / configuration-service | Catalog/durable desired revisions, owner activation confidence; IConfigMgr/IConfigListenMgr | Private storage/owner reports; ordinary notify không yêu cầu business ACK; activation report riêng khi owner cần | Declaration-only; SYS-CFG/CFM; [SRS](../swe1/configuration-manager-requirements.md), [SWE.2](../swe2/configuration-manager-architecture.md), [SWE.3](../swe3/configuration-manager-detailed-design.md) |
| HealthMgr / health-service | Aggregate lifecycle/readiness/health/report-age; không mutate owner truth | Owner reports và supervisor observations; thiếu report là unknown, không global restart | Draft; SYS-OPS/LC; [SRS](../swe1/health-manager-requirements.md) |
| Connectivity / connectivity-service | Layered paths/probes/selection, finite override, sole scoped route writer; GetNetworkStatus/ObservePathChange | Fixed current profile; config preference chưa có provider; current verified Linux effect khác simulated label | Executable; SYS-NET-001..011; [SRS](../swe1/connectivity-manager-requirements.md), [evidence](../verification/core-services-verification.md); actual Linux run BLOCKED |
| VehicleData / vehicle-data-service | Own CAN speed/fuel; read-only ignition projection; ReadSignal/ReadSnapshot/GetStatus/ObserveState | IPC frame fixture, typed Power current read; Power loss giữ history nhưng bỏ current authority, local reads vẫn hoạt động | Executable; SYS-VD-001..025; [SRS](../swe1/vehicle-data-requirements.md), [evidence](../verification/core-services-verification.md) |
| Positioning / positioning-service | GNSS fix/GGA/correction sink; sole receiver input/sink owner | GNSS generator, clock/config; không phụ thuộc NTRIP app để cung cấp fix; sink giữ original correction age | Draft; SYS-POS allocation; [SRS](../swe1/positioning-manager-requirements.md) |
| ADA / ada-service | Abstract Diagnostic Access: tester request/response validation, queue, target/profile, PN/session/TesterPresent/functional orchestration | Calls MCU PN API directly; sync RemoteDiag exchange; selected policies giữ engineering limits, no main-request auto resend | Executable; STK-010..014 và SYS-DIAG/RD/LD/MCU slice; [SRS](../swe1/ada-requirements.md), [design](../swe3/diagnostic-design.md) |
| RemoteDiag / remotediag-service | Transport bridge: Execute/ContinueReceive/Cancel, current→Diagnostic/external→MCU, chunk assembly/partial outcome | ADA supplies route/timing; không tự chọn session/PN hoặc durable cloud job scheduler; dependency failure giữ provenance | Executable; SYS-RD-001..007; [SRS](../swe1/remote-diagnostic-requirements.md), [evidence](../verification/ipc-correction-verification.md) |
| Local Diagnostic / diagnostic-service | CURRENT_TCU UDS server22/19(01/02/03)/2C; DID/DTC catalog, volatile dynamic DID, durable DTC/captures | RemoteDiag caller; private atomic binary store; storage uncertain/corrupt không fake no-fault; không external CAN client | Executable; SYS-LD-001..008; [SRS](../swe1/diagnostic-requirements.md), [catalog](../swe1/diagnostic-data-catalog.md) |
| MCU communication / mcu-service — adaptation | Simulated MCU PN leases, CAN channels/ISO-TP/source matching, finite record/chunk/ACK/guard/cancel APIs | ADA controls PN; Remote transfers; external ECU simulator separate; no UDS business policy or board power API | Executable; SYS-MCU-001..008; [SRS](../swe1/mcu-requirements.md), [ICD](../swe1/mcu-interface-contract.md). Kernel backend implemented, actual kernel wire acceptance BLOCKED |

## 2. Product applications — deferred candidates

| App / process candidate | Owned business / consumed contracts | Allocation và current gap |
|---|---|---|
| Telemetry / telemetry-app | Capture cadence/events,16/8MiB durable spools; consume Vehicle/Positioning/Health/context, publish through Cloud transport | SYS-TEL; chưa SWE.1 hoặc executable, không owns diagnostic result store |
| Cloud MQTT / cloud-mqtt-app | MQTT5/TLS/session/topic/schema/receipts/command ingress; future workflow integration cần owner decision | SYS-TEL/CMD; chưa SWE.1/executable; PUBACK không là durable result application ACK |
| NTRIP / ntrip-app | Caster/auth/session/GGA/RTCM/current correction staging; calls Positioning sink và Connectivity status | SYS-POS/NET; chưa SWE.1/executable;64KiB/2s aggregate correction budget giữ across processes |
| SOME/IP / someip-app | Independent SD/client/server/method/event fixtures và subscription recovery | SYS-SIP; chưa SWE.1/executable; không CAN signal fusion bắt buộc |

Durable remote-job submission/result ACK/restart requirements SYS-CMD/SYS-DIAG vẫn tồn tại nhưng ngoài current synchronous CLI increment. Future workflow owner **TBD khi mở rộng**, không mặc định RemoteDiag hoặc cloud transport chỉ vì tên cũ. [DP-013](../proposals/diagnostic/open-points.md) và [allocation](implementation-allocation.md) ghi disposition; không thêm daemon/business ngầm.

## 3. Infrastructure và resource ownership

| Component | Placement và giới hạn |
|---|---|
| Native binderSocket / Driver | Libraries trong services; Driver router process riêng, registry/routing/connection lifecycle. Current typed binding/adapter giữ dependency pin085a152, không hidden generic RPC runtime |
| Raw CAN signal adaptation | Module trong VehicleData, hiện IPC fixture; không mở diagnostic ISO-TP để thay signal adapter |
| Diagnostic CAN/ISO-TP | MCU process; external responder ở test equipment, không local Diagnostic process |
| Power input / gate fixture | Privileged API trong Power/Connectivity process; long-lived harness producer, chưa physical driver/Lifecycle runtime |
| Linux route/probe adapter | Trong Connectivity, rights NET_ADMIN/NET_RAW chỉ ở pinned isolated namespace; harness provision topology. Không tự thêm privilege helper daemon |
| GNSS input/sink | Target module trong Positioning, chưa implemented; NTRIP không mở receiver endpoint cạnh owner |
| Shared helpers / OS facilities | Primitive codec, clock/identity/auth, logging và OS supervisor; libraries không sở hữu mutable business state chung. No SQLite dependency trong current runtime |
| CLI / ECU / signal / network fixture | External test equipment, có thể cùng host/netns/kernel khi cần; không tính như TCU business services |

Budgets SYS-OPS tổng phải tính7service, Driver và adapters đúng deployment load; không suy feasibility BBB từ từng executable build. Config/Lifecycle/Health integration và automatic restart limits chưa có chỉ vì bản draft đã mô tả. [Verification strategy](../verification/strategy.md) giữ measured/planned/blocked boundaries.
