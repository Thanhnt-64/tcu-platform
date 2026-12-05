# Core-service SWE.1 draft package — integration review index

Ngày: 2026-12-05, Asia/Saigon. Status: bốn Proposed engineering drafts đã có scoped peer-agent document review và structural checks; không phải user baseline, ASPICE assessment hoặc product test report.

## 1. Scope và delivery boundary

User ủy quyền agents tự soạn professional SWE.1 drafts cho HealthMgr, Connectivity, VehicleData và Positioning/GNSS, chọn engineering defaults có ghi nguồn để refine khi implementation. **Application SWE.1 Telemetry/Cloud MQTT/NTRIP/SOME-IP để sau**. Định nghĩa API cho consumer và test fixture của core không tự thực hiện application.

Mỗi service có SRS, companion data/profile contract và hai PlantUML sources. Tất cả dùng [SocketDesignService reuse decision](../architecture/decisions/ADR-002-reuse-socketdesignservice-ipc.md); middleware session ID không tự đóng principal/authentication gates. Chưa vendor/link source IPC hoặc chạy service/board code trong milestone này.

## 2. Artifact và parent coverage

| Service / author | Specification và companion | Existing system parents | Scope cần giữ |
|---|---|---|---|
| HealthMgr / health_swe1 agent | [SRS](../swe1/health-manager-requirements.md), [report contract](../swe1/health-report-contract.md) | SYS-OPS-001..006/009..013, SYS-LC-001..003 theo allocation trong SRS | Owner-reported facts khác derived liveness; no automatic process restart, power policy hoặc DTC-store ownership |
| Connectivity / connectivity_swe1 agent | [SRS](../swe1/connectivity-manager-requirements.md), [network profile](../swe1/connectivity-network-profile.md) | SYS-NET-001..011, SYS-CFG/SYS-OPS theo allocation trong SRS | Real Linux virtual-interface/route effect, per-path probing; no real modem/Wi-Fi driver hoặc app reconnect engine |
| VehicleData / vehicle_data_swe1 agent | [SRS](../swe1/vehicle-data-requirements.md), [signal/CAN profile](../swe1/vehicle-data-signal-profile.md) | SYS-VD-001..025, related Power/config/operations parents | Speed/fuel owner; read-only canonical Power ignition projection; CAN fixture proposed, no CAN/SOME-IP fusion |
| Positioning / positioning_swe1 agent | [SRS](../swe1/positioning-manager-requirements.md), [data contract](../swe1/positioning-data-contract.md) | SYS-POS-001..003 và Positioning portion của005..008; related config/operations | GNSS/current-vs-historical fix, GGA inputs và correction sink; caster HTTP/auth/GGA send/reconnect thuộc NTRIP app sau |

SYS-POS requirements có allocation chung không được gọi hoàn tất chỉ vì Positioning SRS đã có. NTRIP-owned behavior của SYS-POS-004/005/006/007/008/009/010 còn app/deployment integration work; source trace trong từng SRS phân biệt FULL/PARTIAL/deferred. Các SYS-NET application recovery targets cũng không được chứng minh chỉ bằng route change.

Final authored package sau các vòng sửa có **136 SWE requirements và 111 planned verification procedures**:

| Package | Stable SWE definitions | Planned cases | Companion examples |
|---|---|---|---|
| HealthMgr | 32 SWE-HLT | 25 VHLT | Typed report/roster/aggregate contract |
| Connectivity | 36 SWE-NET | 31 VNET | Isolated Linux topology, route/probe/observation profile |
| VehicleData | 32 SWE-VD | 26 VVD | 22 original CAN/state vectors |
| Positioning | 36 SWE-POS | 29 VPOS | 25 original typed fix/correction vectors |

Số lượng là inventory của artifacts, không là completion percentage, sufficiency proof hoặc executed test coverage. Mỗi package có hai PlantUML sources; cả tám được giữ dưới dạng code trong repo.

## 3. Review ownership và evidence

| Review | Reviewer | Evidence |
|---|---|---|
| HealthMgr + Connectivity, Config/Lifecycle/IPC consistency | core_platform_review AI agent | [Platform services peer review](core-platform-services-review.md) |
| VehicleData + Positioning, Power/correction/source semantics | core_data_review AI agent | [Data services peer review](core-data-services-review.md) |
| Cross-package links/IDs/diagrams, scope/deferred-work/status consistency | Root moderator | Structural evidence cuối file, không gán thành independent industry review |

Writer tự kiểm tra tài liệu không thay peer-agent review. Peer review xác nhận scoped document consistency, không xác nhận Linux runtime, memory, timing, physical radio/GNSS hoặc ASPICE capability level. Review findings giữ original description, author resolution và disposition; open implementation gates không bị đánh dấu runtime-verified.

Sau khi authors sửa và reviewers đọc lại actual sources, không còn finding OPEN trong scope review tài liệu của batch:

| Finding | Nội dung được sửa | Current disposition |
|---|---|---|
| CPR-001 | Probe evidence có finite validity, missing round không kéo dài HEALTHY hoặc recovery stability | RESOLVED — DOCUMENT ONLY |
| CPR-002 | Actual route effect, observation, verification và publication có mốc riêng; không reset500ms từ verification | RESOLVED — DOCUMENT ONLY |
| CPR-003 | Health/Connectivity Observe có snapshot-to-successor fence, giữ final/latest hoặc explicit gap/close và resync | RESOLVED — DOCUMENT ONLY |
| CDR-001 | GNSS origin được pin trước queue/validation, delayed processing không làm trẻ dữ liệu | CLARIFIED — DOCUMENT ONLY |
| CDR-002 | ObserveFix/SinkHealth có initial/successor fence và boundary race oracles | CLARIFIED — DOCUMENT ONLY |

Original findings, tác giả sửa gì và reviewer đã đọc lại gì được giữ trong hai review records. Kết luận này không đóng implementation gates hoặc xác nhận runtime behavior.

## 4. Verification intent và cách dùng khi implement

Requirement tables liên kết stable SWE ID → parent SYS ID → planned case ID; case mô tả setup/input/expected/error boundary. Cases hiện là **NOT RUN**. Một testcase có thể cover nhiều requirements với expected observation rõ; không copy cùng test năm lần để tạo đủ tên process.

- SWE.4 unit-verification cases được refine từ SWE.3/unit design sau này: decoder/range checks, state transitions, counters, deadline math.
- SWE.5/SYS.4 integration intent gồm report/session/reconnect, actual Linux route, Power projection và receiver-sink behavior; exact level phụ thuộc SoftwareItem/system-element allocation ở SYS.3/SWE.2, không chỉ process count.
- SWE.6/SYS.5 requirement-verification intent dùng service/system requirements làm oracle, với controlled fixture và phạm vi test được khai báo. Một draft case chưa là executed verification hoặc closed coverage.
- Test result phải ghi commit/build, môi trường/kernel, fixture/config/profile revision, input/clock/network setup, expected/actual, verdict và artifacts. Missing privilege/dependency là BLOCKED khi thực thi, không đổi thành mock label rồi ghi Pass.

End-to-end application validation và hardware feasibility vẫn cần giai đoạn sau. Verification strategy/matrix toàn dự án còn task riêng; index này cung cấp traceability của batch, không tuyên bố đã hoàn thiện mọi level hoặc mọi historical requirement.

## 5. Gate trước affected implementation

Giữ các deferred IDs trong từng SRS với owner và mốc xử lý; các integration points IPC-001..006, CP/LP/PP/diagnostic gates cũ vẫn có hiệu lực. Chốt exact schema/binding, access control, source/clock identity, queue/drop policy, kernel privileges và per-owner config adoption trước code liên quan. Resource/timing targets mới là proposals cần đo, không tự cấp toàn budget256MiB cho mỗi service.

Apps deferred; user có thể điều chỉnh engineering profiles trong implementation qua versioned change và impact review. Điều đó không cho phép âm thầm đổi các quality/source-ownership requirements đã thống nhất hoặc gọi dữ liệu historical là current.

## 6. Structural tool evidence

- `python3 tools/check_specs.py`: PASS, 549 relative file targets, 559 unique requirement definitions toàn repo và 29 PlantUML envelopes. Đây là structural source inspection, không validate business sufficiency hoặc Markdown anchors.
- Scoped read-only inspection bốn SRS: PASS, 136 SWE requirement rows/111 planned procedure definitions, không trùng và mọi parent/case reference trong requirement tables resolve.
- PlantUML 1.2025.2 `-checkonly` trên đúng tám diagram mới: exit0. Dùng temporary cache ngoài Git; không render/visual review hoặc chạy runtime protocol.
- `git diff --check` và `git diff --cached --check`: exit0; staged scope gồm 29 Markdown/PlantUML files, không source code hoặc dependency import.

Chưa có product tests, fault injection, route mutation, framework integration hoặc BBB action được thực hiện. Tất cả 111 planned procedures vẫn **NOT RUN**. Source/profile vectors là expected inputs/oracles, không là product Pass.
