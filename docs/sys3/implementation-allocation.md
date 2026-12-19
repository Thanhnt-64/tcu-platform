# SYS.3 — Allocation và trạng thái triển khai

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

Engineering reconciliation ngày2026-12-19, author/reviewer: main agent self-review. Basis: published diagnostic `a6c1095`, core `9d6f645`, user diagnostic/layer/IPC clarifications. Đây là bản nối các tầng tài liệu; không thay requirement ID, không cấp baseline hoặc tự ghi user acceptance.

## 1. Cách đọc

[SYS.1](../sys1/stakeholder-requirements.md) giữ nhu cầu; [SYS.2](../sys2/README.md) giữ observable requirements/targets; [SYS.3 architecture](system-architecture.md) và [catalog](service-catalog.md) giao owner/interface. SWE.1 refine requirement từng service; SWE.2/3 giao components/units/binding. Executed reports khác planned cases. Chỉ khi cùng revision/setup/objective phù hợp mới dùng evidence cho clause tương ứng.

| Trạng thái | Ý nghĩa |
|---|---|
| Executable / scoped evidence | Có code và test trong declared engineering profile; chưa tự Verified toàn requirement |
| Declaration-only | Có types/classes/function declarations, chưa business executable |
| Deferred / planned | Nhu cầu hoặc design còn trong roadmap, chưa implement phần đó |
| Blocked acceptance | Có code/runner nhưng môi trường chưa cho chạy phép kiểm cần thiết |

## 2. SYS→SWE→code/evidence

| Nhu cầu SYS.1 | SYS.2 parents | SYS.3 owner → SWE package / implementation | Evidence và phần còn thiếu |
|---|---|---|---|
| STK-001/002 | SYS-VD-001..025; SYS-PWR-001/002 | Power canonical ignition + VehicleData speed/fuel; [SWE.1 index](../swe1/README.md), [SWE.2](../swe2/core-services-architecture.md), [SWE.3](../swe3/core-services-detailed-design.md), [code](../../sourceCode/core-services.md) | [Core report](../verification/core-services-verification.md): vectors/clock/cache/Observe/native input. CAN fixture qua IPC; no SocketCAN signal ingest/load acceptance |
| STK-003 | SYS-LC-004..009; SYS-PWR-001..008; SYS-LCM-002..008 | Power observation/hold/eligibility implemented; Lifecycle mode/stop/enforcer [draft](../swe1/lifecycle-manager-requirements.md) | Unit/native expiry/gate/stop evidence chỉ selected clauses. Fixture gate khác full Lifecycle; global5s/abrupt-loss campaigns planned |
| STK-004 | SYS-LC-001..003; SYS-OPS-001..003 | Mỗi owner local reads; Lifecycle/Health [SRS](../swe1/health-manager-requirements.md) aggregate future | Core IPC dependency-loss/local reads pass; Health registration/aggregation/supervisor chưa runtime |
| STK-005..007 | SYS-NET-001..011 | Connectivity [SRS](../swe1/connectivity-manager-requirements.md)/[NET profile](../swe1/connectivity-network-profile.md), common SWE.2/3/ICD; apps own reconnect | State/native fake-policy tests pass; actual Linux route/packet/FIB/timing BLOCKED. Preference fixed, validated live config/app reconnect deferred |
| STK-008/009 | SYS-TEL; SYS-OPS-010 | Telemetry+CloudMQTT planned, [application requirements](../sys2/application-requirements.md) | Chưa app SWE.1/code/evidence; telemetry/event/diagnostic result có ownership/quota riêng, không gộp queue |
| STK-010..014 | SYS-DIAG/SYS-CMD refined by [SYS-RD](../sys2/remote-diagnostic-addendum.md), [SYS-LD](../sys2/local-diagnostic-addendum.md), [SYS-MCU](../sys2/mcu-communication-addendum.md) | ADA policy/queue; RemoteDiag bridge; local Diagnostic server; MCU adaptation. [Design](../swe3/diagnostic-design.md), [code](../../sourceCode/diagnostic.md) | [Corrected native trace](../verification/ipc-correction-trace.md)/[reports](../verification/ipc-correction-verification.md). Durable remote jobs/ACK/recovery and Ethernet not implemented; kernel wire blocked |
| STK-015/016 | SYS-POS | Positioning [SRS/contract](../swe1/positioning-manager-requirements.md) +NTRIP app planned | Core draft only; no receiver/caster runtime or RTK claim |
| STK-017 | SYS-SIP | SOME/IP app independent CAN; application requirements | App SWE.1/code deferred; no SD/multicast evidence |
| STK-018 | SYS-CFG-001..007; SYS-CFM-001..008 | [Config SRS](../swe1/configuration-manager-requirements.md), [SWE.2](../swe2/configuration-manager-architecture.md), [SWE.3](../swe3/configuration-manager-detailed-design.md) | Declaration compile only. Actual persistence/owner adoption/activation across services deferred; fixed profile/test override không đáp ứng thay requirement |
| STK-019/020 | SYS-OPS-001..013; all-domain finite deadlines/limits | Per-owner status, native role/codec/clock/bounds; Health/CLI/log/supervisor integration còn planned | Focused evidence trong từng report. TổngCPU/RSS/disk/native queue bytes/soak/provisioning/UbuntuBBB chưa measured acceptance |

SWE.1 exact-ID→unit/case trace: [100core requirements](../verification/core-services-verification.md), [diagnostic trace](../verification/ipc-correction-trace.md), [36Config requirements](../verification/configuration-swe3-review.md). Không dùng một PASS chung để thay các row Partial/Deferred/Blocked.

## 3. Diagnostic change disposition

| Trách nhiệm trong SYS.3 v0.2 | Allocation hiện hành | Requirement impact |
|---|---|---|
| Diagnostic external UDS executor/session arbiter | ADA điều phối session/prep/TesterPresent; MCU transport/source; local Diagnostic chỉ CURRENT_TCU server | Preserve SYS-DIAG external intent, refine qua SYS-RD/LD/MCU. Local unsupported10/27 không xóa future/external scope |
| RemoteDiag durable job queue/result DB/ACK | RemoteDiag synchronous bridge +bounded RAM exchange context; ADA FIFO request admission | SYS-CMD/SYS-DIAG durable requirements deferred ngoài current slice; future durable workflow owner TBD trước affected code/baseline |
| CLI trực tiếp tới old execution lease | CLI gọi ADA; ADA gọi RemoteDiag, gọi MCU PN API riêng | Không bypass validation/ADA operation policy; multi-independentcaller DP-015 remains deferred |
| Diagnostic process mở CAN/ISO-TP/DoIP | MCU owns simulated CAN/ISO-TP; Vehicle raw signal adaptation separate; Ethernet deferred | SYS-MCU parents/current transport profile; không claim DoIP supported từ generic roadmap |

Global catalog/diagrams reconciliation của DP-013 đã có tài liệu trong increment này. DP-013 chưa Closed toàn phạm vi: durable workflow owner/requirement acceptance cần user review khi mở rộng. Không xóa nhu cầu restart/ACK hoặc tự chọn cloud transport làm owner.

## 4. Gaps cần xử lý theo increment

- TASK-042/TASK-039: actual Linux networking và MCU kernel wire acceptance trên isolated Ubuntu có capability; no fake route/radio/kernel proof.
- TASK-043/TASK-028: Config durable runtime/adoption, real Lifecycle/Health, aggregate quotas/resources/reconnect/soak.
- TASK-024: [verification strategy draft](../verification/strategy.md), declared SoftwareItem/system-element/test scope và acceptance review;7process không mặc định7SoftwareItems hoặc full SYS.4/5.
- Apps và DP-015 tiếp tục deferred theo user. Không sửa requirements thấp đi để biến hiện trạng partial thành completion.
