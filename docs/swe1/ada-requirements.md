# SWE.1 — ADA software requirements, draft v0.1

Date: 2026-11-21. Owner: ADA service. Status: derived requirements for review from user agreements; no software verification performed, not a baseline. Protocol reference ISO14229-1:2013. Source interpretation is limited to the clauses actually reviewed in [reference notes](../references/iso14229-1-2013-review.md).

## Sources and traceability boundary

- A-IN: user accepted logical target + raw UDS input on 2026-11-21.
- A-LOCAL: user accepted CLI→ADA→RemoteDiag→local Diagnostic path with no CAN/network preparation.
- A-PREP: user confirmed direct MCU partial-network API, finite network retry, ordinary10 03 session preparation and failure behavior.
- A-RESULT: user accepted single final result, source-attributed raw responses and distinct platform errors/NRC, no public lifecycle model.
- A-POLICY: ADA queue, per-operation functional/session policy accepted in principle, details explicitly deferred.

Sources recorded in [proposal agreements](../proposals/diagnostic/architecture.md). SYS.1 intent STK-010..014 supplies general diagnostic context; old SYS-CMD/SYS-DIAG job/client allocation differs from revised ADA/local-server scope. Do not claim exact SYS.2 trace complete: impact reconciliation is DP-013 in [open points](../proposals/diagnostic/open-points.md), mandatory before diagnostic SWE.1 baseline. Requirements below avoid inheriting cloud persistence/exactly-once/UDS-client Diagnostic assumptions.

## Request and result semantic contract

Input: request_id, addressing PHYSICAL/FUNCTIONAL, logical target ECU/group, uds_request bytes including SID. Tester does not supply channel/partial network/timer implementation config. Authenticated caller context is bound to channel, not trusted merely from request payload. Result: request_id, overall error, responses[] of source_ecu/raw uds_response/validation_error as applicable. Encoding, numeric error codes and requestID scope/reuse are not fixed here.

| ID | Required software behavior | Source | Verification scenario | Deferred gate |
|---|---|---|---|---|
| SWE-ADA-001 | Receive logical request contract above and associate the single final result with originating request/caller; do not require tester network mapping fields | A-IN/A-RESULT | CLI submits ReadVIN with only logical target; result associates correctly | Request identity scope defined before multi-client implementation |
| SWE-ADA-002 | Validate request format/length, supported operation/addressing/profile and caller authorization before dispatch; invalid request returns corresponding platform error without local request/CAN transmission | A-IN/A-LOCAL | Mutated SID format, unsupported operation and denied caller show no downstream dispatch | Profile/schema limits at interface design |
| SWE-ADA-003 | Resolve logical target into local/external routes, ECU network configuration and operation policy; unknown target/config error stops before dispatch. No global rule that all requests sharing SID need same session | A-IN/A-PREP | Local vs external, unknown target; same SID with DIDs requiring different session | DP-012 |
| SWE-ADA-004 | Local route forwards through RemoteDiag to Diagnostic local server and validates returned response without acquiring partial network or emitting external CAN traffic | A-LOCAL | Local VIN read; MCU network/CAN counters unchanged | None for route principle |
| SWE-ADA-005 | Queue requests for sequential processing; admission overload returns QUEUE_FULL rather than accepting unbounded work. Do not require public progress/lifecycle API | A-POLICY/A-RESULT | Burst admissions, overload explicit, no progress API requirement | DP-001/003 capacity/scheduling scope |
| SWE-ADA-006 | For required external network, call MCU management API and wait for READY, not merely command accepted; retry network preparation finitely. Exhaustion returns NETWORK_PREPARATION_FAILED without main-request send | A-PREP | MCU opens on retry then succeeds; permanent failure never sends main request | DP-008 count/backoff/deadline/shared holds |
| SWE-ADA-007 | If operation policy requires session preparation, send ordinary UDS10 03 through RemoteDiag and validate result before main request; failure returns SESSION_PREPARATION_FAILED preserving actual ECU NRC if any and no main-request transmission | A-PREP | Positive session then main request; session NRC/malformed/timeout prevents main send | DP-002/006 policy/reuse |
| SWE-ADA-008 | Supply resolved route/operation/timer configuration to RemoteDiag and correlate incoming response with original request/source. Response format/SID/echo validation failure returns INVALID_RESPONSE, never success | A-IN/A-RESULT | Wrong response SID/DID/length and wrong source context | DP-007/009 timer/late-response details |
| SWE-ADA-009 | On final valid ECU negative response retain raw PDU/NRC; physical result exposes ECU_NEGATIVE_RESPONSE. NRC78 is pending under reviewed protocol rules, not terminal rejection | A-RESULT, ISO AnnexA.1 NRC78 | Physical NRC31 vs NRC78→final positive | DP-009 pending/deadline mechanics |
| SWE-ADA-010 | Main-request wait expiry produces RESPONSE_TIMEOUT and no automatic UDS retransmission. Timeout does not assert ECU operation never executed | A-RESULT | Drop response after successful transmission, count no automatic retry | DP-009 exact timer contract |
| SWE-ADA-011 | Return one final result with source-attributed responses; public lifecycle status and streaming progress are not required. Preserve safe raw bytes for validation failures within profile bounds | A-RESULT | Positive, negative, timeout, invalid response and mixed functional results | DP-010 encoding/limits |
| SWE-ADA-012 | Resolve functional preparation and completion policy by operation; support specified first-positive or collection-until-timer behavior only when that operation policy is defined. No universal all-or-fail/collect-all requirement | A-POLICY/A-RESULT | Separate first-positive and collect-window fixtures, no blanket success from first NRC | DP-005/006/007 must resolve per operation |
| SWE-ADA-013 | Session maintenance is coordinated by ADA according to session/operation and applicable standard timing, not an unconditional TesterPresent timer per SID. MCU/server state and expiry are not assumed permanent from cache | A-PREP/A-POLICY; ISO9.2/9.6 | Default session without unnecessary keepalive; non-default maintenance fixtures | DP-002/003/004/011 |

## Boundaries and implementation readiness

ADA validation does not bypass Diagnostic server session/security eligibility or MCU API safety/transport checks. ISO-TP/frame handling belongs MCU. RemoteDiag executes response-wait timer configuration; precise callbacks/deadlines and session maintenance exception coordination must be specified via DP-009/004 before implementation. No requirement here selects IPC, classes, threads, transaction database or event bus.

Rows blocked by a DP are valid draft intent, **not implementation-ready behavior or complete test procedures**. Deferred matrix has owner/gate; user need not invent low-level business before further analysis. Acceptance tests require concrete limits/default profile once the associated gate closes. Current verification: document inspection only, all product scenarios NOT RUN.
