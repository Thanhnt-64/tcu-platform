# SYS.2 — Local Diagnostic scope addendum v0.1

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

Date2026-11-22. Status: engineering allocation update for review. Sources: user changed Diagnostic from external-execution client to current-ECU UDS server, selected first scope22/19(01/02/03)/2C and delegated DID/DTC definition. Parent intent SYS.1 STK-011/012 and clarified local route. Profiles/limits chosen by agents remain changeable, not universal ISO claims. This additive document preserves previous IDs/history while giving the local software spec actual parent requirements.

| ID | System requirement for local Diagnostic slice | Verification intent |
|---|---|---|
| SYS-LD-001 | Current ECU provides local UDS server on CLI→ADA→RemoteDiag→Diagnostic; local request does not require CAN/MCU/partial-network operation | Local route no external traffic |
| SYS-LD-002 | First server profile implements22,19 sub01/02/03,2C sub01/03 in default/no-security state; others unsupported with addressing/suppression behavior under ISO14229-1:2013 | Positive/negative/suppressed response matrix |
| SYS-LD-003 | Read static/dynamic DID values from a bounded versioned catalog with exact encoding; supported multi-DID/repetition and error handling follow selected profile and referenced rules | Catalog/golden RDBI vectors |
| SYS-LD-004 | Define-by-Identifier/clear modifies bounded dynamic definitions atomically, append semantics, read-through current source, lifetime until clear or local service restart | Define/read/append/invalid/clear/restart scenarios |
| SYS-LD-005 | ReadDTCInformation reports count/list by supported status mask and stored snapshot identification; no claim of full fault monitor or snapshot-data04 support | Mask/count/list/snapshot vectors |
| SYS-LD-006 | DTC statuses/snapshot records persist after acknowledged fixture update across process restart; storage failure never silently fabricates no-fault/default-valid data | Commit/restart/corrupt-store tests |
| SYS-LD-007 | All local responses preserve request/source association; server validates its own rules independently of ADA; no partial successful UDS response, controlled limits and authenticated mutation/test paths | Malformed/oversize/wrong-caller and source identity tests |
| SYS-LD-008 | Data/profile fixtures are simulated and deterministic, independent of physical hardware; generated NRC/response suppression remains distinguishable from platform/backend failure | Fixture reset/reproducibility + unavailable data scenarios |

## Allocation and scope-change matrix

| Earlier requirement group | Disposition for this slice |
|---|---|
| SYS-DIAG-001/002/005/009..012 external tester execution/session management | Not direct parent of local server implementation. Future external tester/ADA/RemoteDiag analysis handles it; local server requirements are SYS-LD |
| SYS-DIAG-003/004/006..008 and SYS-CMD cloud durable jobs/results | Outside CLI synchronous local-server slice, not deleted/renumbered; old workflow interpretation pending global reconciliation DP-013 |
| Existing ECU-PROFILE-1 external server fixture | Separate from LOCAL-DIAG-1; unsupported local10/27 does not erase external simulator or future roadmap scope |
| SYS.3 catalog Diagnostic executor label | Changed to local server for current diagnostic direction; see proposal and local SWE.1, not old external-client label |

Local server parent allocation is implemented within the selected profile; [native design](../swe3/diagnostic-design.md), [current results](../verification/ipc-correction-verification.md) and [SYS.3 reconciliation](../sys3/implementation-allocation.md) supersede the earlier no-implementation status. Future durable cloud workflow owner, broader diagnostic scope and target acceptance remain open. No formal whole-system baseline or full product Pass.
