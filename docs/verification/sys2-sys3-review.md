# SYS.2 / SYS.3 — Review and verification plan

Trạng thái: historical SYS.2/3 review/planned campaigns; current [allocation](../sys3/implementation-allocation.md), [strategy](strategy.md), [core report](core-services-verification.md) và [diagnostic report](ipc-correction-verification.md) có software evidence sau đó. Các campaign/reference load bên dưới chưa full-system acceptance. User ủy quyền hoàn thiện draft không đồng nghĩa chấp thuận mọi default; AI peer review không là independent ASPICE assessment.

## Scope và evidence types

- Document inspection: local links, requirement identity uniqueness, PlantUML envelopes, cross-file budget/interface checks.
- Future product verification: vectors, protocol fixtures, network fault injection, process/storage faults và measurements trên Ubuntu/BBB.
- Product validation: demo theo stakeholder scenarios và user review; chưa thực hiện.

Structural checker: `python3 tools/check_specs.py`. Nó không kiểm tra ngữ nghĩa requirement, compile code hoặc PlantUML grammar.

## Reference verification environment

BBB Ubuntu (version/kernel còn phải inventory), Linux laptop Ubuntu chạy simulators/broker/consumer. Hai WAN ảo có đường và route thật, isolated management/in-vehicle networking; test fixture kiểm soát reachability độc lập với broker/caster availability. Không cần modem/GNSS/transceiver thật. NTRIP integration với caster test ngoài là optional live experiment; credential/mountpoint nhập qua runtime config.

Normal load: ba CAN-profile vehicle signals theo catalog, 8 latest-state consumers (1 read/s), 4 ECU IDs registered với tối đa 2 jobs chạy/1 job mỗi ECU, MQTT telemetry 1Hz ACTIVE, GNSS 1Hz, một correction stream ≤10KiB/s, SOME/IP state 1Hz. Tải nhiều hơn là stress profile riêng. Đo resource ≥10 phút, CPU cửa sổ 60s; phải ghi profile nào được bật. Không coi failing target là phần mềm đạt bằng cách thay denominator hoặc bỏ workload.

## End-to-end campaign trước baseline implementation release

| Campaign | Trigger / observation | Kiểm chứng |
|---|---|---|
| E2E-01 Normal data | Simulator→TCU→MQTT consumer + SOME/IP independent profile | Values/quality, identity, stream independence |
| E2E-02 Freshness/gaps | Invalid sample, stop source, slow consumer, restart provider | Last-good, receive-age, generation/resync, bounded backpressure |
| E2E-03 Real failover | Virtual Wi-Fi path loss, cellular fallback, Wi-Fi flap/return | OS route and packet capture + actual new app connection |
| E2E-04 Endpoint-only fault | Stop broker while network probes pass | No unnecessary path switch, bounded MQTT retry/queue |
| E2E-05 Storage overload | Fill telemetry, important event, result and request limits separately | Owner-specific drop/reject, no cross-quota theft |
| E2E-06 Diagnostic | Positive/negative/pending/timeout, request duplicate, TCU crash | Bounded jobs, durable admission/result, interrupted no unsafe replay |
| E2E-07 ECU reset response | Simulator answers 0x11 | No obligation to reset ECU behavior or BBB |
| E2E-08 Positioning | No fix, stale GNSS, caster loss, route change, old corrections | Fix and correction independent; receiver sink no RTK solver |
| E2E-09 Config/stop | Change config with workload, software stop, abrupt kill | Desired/applied distinction, stop deadline, power-loss limits |
| E2E-10 Security/resources | ACL/TLS reject, flood, log quota, full normal load | Credential protection, total resource envelope |

Each run records requirement IDs, exact commit/build/config, fixture state/seed, steps, expected/actual, measurements and artifacts. Current status for all campaigns: NOT RUN.

## Review log

Author agents cover platform, applications, architecture; root integrates and resolves differences. Reviewer agent checks cross-file semantic contradictions. Detailed outcome is recorded after files are integrated below; a peer review PASS covers documents only.

## Stakeholder → requirements → allocation map

| SYS.1 | SYS.2 primary requirements | SYS.3 allocation |
|---|---|---|
| STK-001 | SYS-VD-001/018, SYS-OPS-013, SYS-SIP-001 | External fixtures, IF-CAN/IF-GNSS/IF-SIP |
| STK-002 | SYS-VD-001..025 | Vehicle capability, IF-VD-STATE |
| STK-003 | SYS-LC-004..009, SYS-DIAG-008, SYS-POS-009 | Platform coordination + business owners |
| STK-004 | SYS-LC-001..006, SYS-OPS-001/002/012 | Owners + health aggregation/systemd |
| STK-005 | SYS-NET-001..005/009 | Connectivity control + Linux routes |
| STK-006 | SYS-NET-002/005..008 | Dual virtual paths, IF-NET, isolated management |
| STK-007 | SYS-NET-004/007/011, SYS-TEL-006/007, SYS-POS-010 | App session owners + network policy |
| STK-008 | SYS-TEL-001..005/013 | Cloud owner, IF-MQTT |
| STK-009 | SYS-TEL-008..012, SYS-DIAG-007 | Separate stores/reservations by owner |
| STK-010 | SYS-CMD-001..008, SYS-DIAG-009, SYS-OPS-006..008 | Command admission + diagnostic executor |
| STK-011 | SYS-DIAG-001/003 | ISO-TP/DoIP adapters, ECU response fixture |
| STK-012 | SYS-DIAG-010..012, ECU-PROFILE-1 | UDS client + scripted responses |
| STK-013 | SYS-DIAG-002..005/008 | Diagnostic scheduling/jobs |
| STK-014 | SYS-DIAG-006/007, SYS-CMD-005/008 | Durable job/result owner |
| STK-015 | SYS-POS-001..008 | Positioning/GNSS/correction interfaces |
| STK-016 | SYS-POS-003..010 | NTRIP session and simulated receiver |
| STK-017 | SYS-SIP-001..008 | Independent SOME/IP capability |
| STK-018 | SYS-CFG-001..007, application §7 | Config owner registry + per-business apply |
| STK-019 | SYS-OPS-001..008/013, SYS-TEL-013 | Status/log/security/test evidence |
| STK-020 | SYS-OPS-004/005/009..013, SYS-VD-021..024 | Linux/runtime + bounded owner resources |

This is grouped traceability for review. Requirement tables carry individual expected behavior/scenarios; actual implementation/test cases must reference exact IDs and revision. Coverage of every STK does not imply correctness or feasibility proven.

## Integration inspection — 2026-11-18

- Structural checker: 66 local links, 117 unique requirement IDs và 8 PlantUML envelopes đạt; không có Mermaid.
- PlantUML 1.2025.2 `-checkonly` trên 8 source: exit 0 sau sửa note/link context. Fontconfig cache warnings xuất hiện nhưng không còn syntax error. Chỉ syntax check, chưa phê duyệt nội dung hình/diagram semantics qua render review.
- Cross-author reconciliation: 17-byte VIN fixture, config owner-specific HOT/apply behavior, application-ack result release, 32MiB app payload allocations nằm trong data envelope128MiB, dual path probes không dùng broker-only health, same-kernel vcan fixtures.
- Full BBB workload, network topology, TLS/UDS/SOME-IP interoperability và external caster integration đều chưa chạy. Benchmark targets chưa chứng minh khả thi.

### Reviewer findings resolved

1. Ignition event guarantee narrowed to changes observed by telemetry, consistent with coalescing latest-state source; spool protects generated events, not unseen history.
2. NO_FIX accepts null coordinates, immediately disables valid-position GGA and does not refresh last usable fix age; last-good position is historical only.
3. Removed duplicate SecurityAccess fixture rows, selected one explicit locked/unlocked/pending-seed/cooldown response oracle. Added regression scenarios in app spec.

Reviewer found no further cross-file contradiction in power-loss/stop, response-only ECUReset, app acknowledgement/admission, route topology or aggregate budgets. This is AI document review, not verification of running software or an ASPICE assessment.

## SYS.3 platform revision review — 2026-11-18

Allocation 7-process ở inspection cũ là lịch sử; bị thay thế theo direction user mỗi business service một process. Review mới yêu cầu: catalog/platform/app layer nhất quán; không có platform→app dependency; Diagnostic vs RemoteDiag và Positioning vs NTRIP có một owner state/DB; power/ignition source-of-truth không trùng; app crash không mất core committed job; direct diagnostic callers không bypass ECU arbitration.
RSS/CPU budgets SYS.2 không được tuyên bố đã đạt khi tăng process count; cần đo lại cả IPC copies và buffers. Existing E2E campaign vẫn là NOT RUN; implementation evidence cập nhật theo owner mới.

### SYS.3 reusable-platform revision inspection

- 9 platform business services +4 applications, one process each, replaces old7-process proposal; library/adapter helpers remain separate categories.
- Peer review resolved Power ignition authority with VehicleData read-only projection, Diagnostic per-ECU arbitration for direct and remote clients, RemoteDiag result API client-driven by cloud app (no platform→app dependency), and original RTCM receive age/generation preserved across IPC.
- API/events, ownership and failure handling described in service-catalog.md; CommonAPI/Franca remains reference, concrete IPC binding reopened for SWE.2.
- No new product test/benchmark evidence; total resource budgets remain targets to measure under revised process count.

Final revision structural run: 87 local links, 117 requirement IDs, 8 source envelopes passed; six revised SYS.3 PlantUML sources validated with PlantUML1.2025.2 exit0 (font cache warnings only). No runtime/feasibility claim.
