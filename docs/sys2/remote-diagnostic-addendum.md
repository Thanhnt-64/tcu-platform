# SYS.2 — RemoteDiag allocation addendum

Date2026-11-22. Engineering allocation of user-reviewed diagnostic routing scope. Parent intent STK-010..014 plus later user clarification. These parents do not pretend old durable cloud-job allocation still applies unchanged. No implementation evidence or full baseline claim.

| ID | System requirement | Verification intent |
|---|---|---|
| SYS-RD-001 |ADA owns target/configuration/UDS policy; RemoteDiag executes supplied local/external route without a second independent business decision |Pre-dispatch validation and no spontaneous session/network action |
| SYS-RD-002 |Current ECU request reaches local Diagnostic server through RemoteDiag without external network/CAN operation |Local positive/NRC/error pass-through |
| SYS-RD-003 |External request is packed for MCU API using supplied channel/addressing/profile; MCU owns wire matching/source and ISO-TP |Correct branch/source invocation |
| SYS-RD-004 |ADA–Remote and Remote–MCU calls are synchronous with distinct compatible timer/deadline agreements, preserving true transmit/receive markers |DelayedTX and nested timeout cases |
| SYS-RD-005 |RemoteDiag checks/assembles MCU API chunks into complete PDUs; incomplete bytes+timeout and partial functional response-set remain distinguishable; ADA validates UDS semantics |4095byte assembly, partial512bytes, source/format faults |
| SYS-RD-006 |Transport/timeout/restart/cleanup failures are explicit and never trigger automatic UDS retransmission or fabricated NRC; uncertain side effects not falsely denied |Lostreply/no replay/cleanup cases |
| SYS-RD-007 |Current ADA-only slice has bounded resources, secure metadata, versioned interfaces; additional independent callers/transports remain deferred |Resource/security/incompatible profile cases |

Allocation: [RemoteDiag SWE.1](../swe1/remote-diagnostic-requirements.md), [current design](../swe3/diagnostic-design.md), [executed trace](../verification/ipc-correction-trace.md). SYS.3 global catalog/diagrams are reconciled in [current allocation](../sys3/implementation-allocation.md); old durable-job owner no longer describes current RemoteDiag. DP-013 remains partly open for future durable workflow ownership/baseline review; no IDs/history deleted. Native evidence is scoped, actual kernel/Ethernet/full system acceptance not implied.
