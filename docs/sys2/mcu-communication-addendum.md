# SYS.2 — MCU communication system allocation addendum v0.1

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

Date2026-11-22. Engineering addendum under user delegation, not whole-system baseline. Sources: user diagnostic clarification (ADA direct PN API, synchronous Remote/MCU, MCU owns CAN/ISO-TP/source mapping, Remote reassembles API chunks), SYS.1 STK-003/006/011/012/020. New IDs preserve history rather than masquerading oldexternal Diagnostic-client requirements as unchanged.

| ID | System requirement | Allocated software / verification |
|---|---|---|
| SYS-MCU-001 | Provide simulated MCU adaptation process with actual virtual CAN/ISO-TP traffic and explicit runtime capabilities, distinct from ECU response simulator | SWE-MCU-001/002/027;capability/rawframe evidence |
| SYS-MCU-002 | ADA and RemoteDiag use bounded synchronous resource/transfer APIs with separate call deadlines, not one invented universal UDS timeout | SWE-MCU-003/009/023;ICDdeadline tests |
| SYS-MCU-003 | MCU owns PN readiness/shared holds; ADA directly acquires/releases resource, accepted transfer retains bounded hold despite later owner release | SWE-MCU-005/006/021;SWE-MNET |
| SYS-MCU-004 | Support selected physical/functional routing over configured CAN branches with MCU transport matching/source identity/ISO-TP execution; no UDS business interpretation or automatic resend | SWE-MCU-007..012/022/028;SWE-MTR |
| SYS-MCU-005 | Deliver complete received PDUs through bounded chunk records so RemoteDiag can assemble; distinguish API partialdelivery,ISOtp failure and subsetcollection | SWE-MCU-013..018/030;chunk tests |
| SYS-MCU-006 | Cancel/close/restart do not undo ECU effects; quarantine/context handling prevents known stale internal data reuse and states limits of late-wire correlation | SWE-MCU-019..021;lateframes/restart tests |
| SYS-MCU-007 | Bound time,queue/buffers/sockets/idempotency state; methods are retry-safe as specified, error provenance explicit, runtime status observable | SWE-MCU-004/009/010/014..020/023..025/029;resource tests |
| SYS-MCU-008 | Enforce authorized control/data roles and isolated fixture configuration; no physical board power action or unrelated transport/caller scope added silently | SWE-MCU-004/023..026;ACL/configtests |

Scope does not silently close ADA/Remote operation/session/functional policy decisions or missingISOtiming conformance references. Existing network health/WiFi failover spec is separate: diagnostic PN_CAN networks are not WiFi/cellular paths. Shared Linux environment/resource target must include the new MCU process at integration time.

Current implementation/evidence: [native design](../swe3/diagnostic-design.md), [MCU module](../../sourceCode/services/mcu/README.md), [corrected trace](../verification/ipc-correction-trace.md), [SYS.3 allocation](../sys3/implementation-allocation.md). Kernel backend exists; actual kernel wire acceptance on Cloud is BLOCKED. Userspace simulator/injected syscall tests do not replace that proof; no physical board-power or Ethernet capability is inferred.
