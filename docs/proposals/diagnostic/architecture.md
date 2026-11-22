# Diagnostic routing redesign — proposal v0.1

Date: 2026-11-21. Author: root with protocol and architecture peer agents. **For discussion**, not a silently accepted replacement baseline. User constraints: CLI only; ADA = Abstract Diagnostic Access; ADA validates requests/responses; RemoteDiag routes local/external; Diagnostic is the current ECU UDS server; MCU owns ISO-TP/CAN. Product behavior not yet tested. UDS reference: ISO14229-1:2013 per user selection; see [source review](../../references/iso14229-1-2013-review.md).

Current clarification: §15 supersedes earlier asynchronous/correlation-owner assumptions. ADA→RemoteDiag→MCU request/response calls are synchronous; MCU owns transport matching, RemoteDiag forwards source metadata and observes its own response budget.

RemoteDiag standalone contract: [SWE.1](../../swe1/remote-diagnostic-requirements.md), which consolidates later user clarifications. Older proposal alternatives here are retained for provenance, not competing current requirements.

## 1. Scope and vocabulary

This proposal replaces the old interpretation Diagnostic=external tester execution and RemoteDiag=durable cloud-job manager **for this diagnostic slice**. MQTT remains a telemetry application but is not diagnostic ingress/result delivery here. No historical jobs/durable cloud ACK policy is assumed automatically.

- Local ECU means TCU ECU represented by diagnostic-service, not an external simulator or Linux host management endpoint.
- External ECU is a separate UDS response simulator on vcan. MCU communication adapter is the communication path, not that ECU.
- MCU owns ISO-TP in this project design; in real systems ISO-TP may reside on MCU, Linux host or a stack elsewhere. This is an allocation choice, not a universal rule.
- Classic CAN, 11-bit IDs, normal addressing for initial fixture. CAN FD, 29-bit/mixed/extended addressing and external DoIP are future profiles; previous DoIP requirement is not deleted, only deferred from this first CAN profile.
- Four platform services are dedicated processes: ada-service, remote-diagnostic-service, diagnostic-service; mcu-communication-service is a dedicated lower adaptation process. CLI is a separate tool. Other platform services remain unchanged.

## 2. Service responsibilities

| Owner | Business/state and operations | Not its responsibility |
|---|---|---|
| ADA / ada-service | Tester-facing API; authorization; validate SID/subfunction/DID/length/addressing and response SID/NRC/echo per protocol profile; transaction state; P2/P2*/overall timer policy (RemoteDiag executes configured waits); per-responder pending/final outcome; publish results to CLI. SubmitRequest, GetTransaction, ObserveResponse, Cancel. | Raw CAN or ISO-TP reassembly; executing local ECU DID business; route database ownership |
| RemoteDiag / remote-diagnostic-service | Routing registry and route-plan revision; physical target lookup/functional membership; reserve affected route endpoints; envelope parse/pack between ADA, local Diagnostic and MCU API; dispatch, source attribution and transport correlation; close/cancel context. ResolvePlan, ReservePlan, Dispatch, ObserveRoutedResponse, Release. | Main UDS request/response business validation, seed-key/DID execution, CAN SF/FF/CF/FC handling, MQTT/cloud workflow |
| Diagnostic / diagnostic-service | Current ECU UDS SERVER: 0x10/0x3E session, 0x22 DID, 0x19 DTC, 0x11 response-only, 0x2C dynamic DID, 0x27 test security. Owns local server session/security and data profile. HandleLocalRequest, ObserveLocalResponse, AbortWait. | External ECU tester client or forwarding; remote job database. ADA validation does not bypass server eligibility/security checks |
| MCU / mcu-communication-service | Lower communication endpoint API; CAN mapping, bus state, ISO-TP encode/reassembly/flow-control/timeouts and bounded channel resources; physical transmission and single functional broadcast; per-responder source metadata and errors. OpenContext, SendUdsPdu, ObservePdu/TransportError, CloseContext. | Interpreting DID content/UDS positive-vs-negative business success; pretending external ECU is MCU firmware |
| ECU response simulator | External UDS server fixture. Receives actual CAN/ISO-TP traffic and returns scripted UDS response/NRC/delay. | MCU adapter, real physical power/reset behavior |
| CLI | Submit request, display transaction/per-ECU responses and errors. | Calling Diagnostic or MCU directly to bypass ADA validation in normal operation |

ADA's tester role may perform explicit session/unlock request sequences; local Diagnostic remains server-side state owner. The tester identity comes from authenticated CLI channel, never freely trusted input text. Session scope for local profile: one active diagnostic server session per configured logical tester connection, keyed by authenticated tester identity; this is an educational choice, not a universal ECU rule. Reconnect does not copy session/security state; fixture reset is explicit and separate from 0x11.

## 3. Validation boundaries

ADA is the **authoritative protocol validation and response classification** boundary: supported profile, SID/subfunction request format, target/addressing eligibility, response positive SID/negative SID, echoed requested SID/DID/subfunction, NRC and parsed payload lengths.

Every service still validates its own API schema, maximum length, identity/authorization and route/context existence before allocating resources. Diagnostic additionally enforces its own session/security/business rules, returning UDS NRC. MCU rejects unsupported bus/addressing/length and broken ISO-TP independently of ADA. This is defensive API validation, not duplicated DID business.

RemoteDiag parses API envelope fields such as request_id, route_id, generation, source_ecu, target, addressing and payload_length. It maps them to LocalRequest or McuSend and returns RoutedResponse. It does not parse/reassemble CAN frames. ADA interprets response payload; MCU parses ISO-TP frame control fields. RemoteDiag treats UDS bytes as opaque and never decides positive/NRC/pending/final completion. It enforces only channel/resource lifetime ceilings and explicit ADA close/cancel. Diagnostic server decides its own server NRC independently.

## 4. API data contract — conceptual, binding not selected

| Message | Required semantic fields |
|---|---|
| DiagnosticRequest | request_id, authenticated_tester_context, profile_version, PHYSICAL/FUNCTIONAL, target_ecu or functional_group, uds_payload bytes, overall deadline |
| RoutePlan | plan_id/revision, local/external participants, physical channel mappings, group address, supported profile/capabilities. ADA validates profile against this immutable plan before dispatch |
| DispatchContext | transaction_id, plan_id/revision, tester identity, reserved channel targets, transmit generation, absolute monotonic deadlines |
| LocalRequest | context, local ECU identity, logical tester, original UDS PDU and addressing type |
| McuSend | context token, bus/channel, physical target or group CAN mapping, UDS PDU and addressing type; no raw CAN expected from RemoteDiag |
| McuReceive | context token, bus, observed source/target mapping, rx CAN ID, reassembled UDS PDU, original receive monotonic timestamp, transport generation |
| RoutedResponse | transaction/source ECU/addressing, original PDU, receive context or separately typed transport error |
| TransactionResult | transaction state, per-responder VALID_POSITIVE / VALID_NEGATIVE / INVALID_RESPONSE / TIMEOUT / TRANSPORT_ERROR / CANCELLED, original PDU and timing; functional collection summary and explicit no-response observations |

ADA calls ResolvePlan then requests reservation/dispatch with that plan revision. RemoteDiag rejects STALE_PLAN or BUSY before any send if mapping changed or affected endpoints cannot be reserved atomically. Reservation rechecks authenticated permissions and supported capabilities at every lower endpoint; lower endpoints accept only the authorized ADA→RemoteDiag-derived context, preventing bypass/interleaving. The pinned plan cannot silently retarget during execution: retain it or fail explicitly. No unbounded second work queue in MCU; resources reserved first, transaction started second. Local and external operations may share one functional transaction but never duplicate physical and group send to the same external ECU.

ADA owns UDS tester timing policy and classifies pending/final/invalid responses. It supplies timer type/parameters to RemoteDiag, which executes configured response-wait timers and reports expiry. ADA validates pending response and instructs revised wait deadlines, preserving original response receive time (IPC delay must not extend timeout). No second competing response-wait timer is authoritative. ADA owns session-maintenance/TesterPresent scheduling; RemoteDiag transmits it through the same request API. RemoteDiag owns route/channel lease, original transmit/receive timestamps and opaque response stream bounded by the absolute transaction deadline; it does not need to parse NRC78 to keep a route open. ADA explicitly closes a route context when its collection is complete. MCU owns ISO-TP timers and reports TX_COMPLETE separately from response data.

Request_id/context tokens are **internal IPC correlation only**, not magically present on CAN/UDS wire. RemoteDiag/MCU use active endpoint context and Rx mapping; ADA validates observable UDS response fields. A late old response with identical SID/echo can be indistinguishable from a new one on generic UDS. Profile limits late responses and serializes affected endpoints; no claim of absolute correlation against arbitrary delayed wire duplicates.

## 5. Physical and functional behavior

### Physical

One target, either LOCAL_TCU or an external ECU. Physical is addressing type, not a synonym for external routing. Local request stays in process IPC path and reaches Diagnostic server without CAN conversion. External request uses one MCU physical ISO-TP channel and one final UDS outcome; NRC0x78 is intermediate pending, not final.

### Functional

One request to a configured group, zero/one/multiple responders. RemoteDiag resolves group membership into local member plus external CAN domain(s). It invokes local Diagnostic once if included, and sends exactly one functional CAN request per configured bus/domain for external members. Responses carry physical ECU source identities, not only group identity.

Initial functional allowlist: **0x22 F190 only**, same 3-byte request for local and external; source-specific VIN fixture. No functional reset, SecurityAccess or dynamic-DID mutation in this profile. Broader functional services require explicit profile review. This is a project restriction, not an assertion that ISO14229 supports no other services.

Functional CAN request uses one Single Frame; normal-addressing classic CAN application payload maximum7 bytes. ISO-TP multi-frame functional request is not implemented. Multi-frame responses are supported **per responder using its physical ISO-TP channel**, including the appropriate physical CAN ID for Flow Control. Physical requests may be multi-frame within max256-byte PDU. Payload size does not include CAN padding/PCI.

A functional group registry is a routing/receiver configuration, not proof that each ECU is present or will answer. Silence is not synthesized into an ECU NRC or called success. ADA owns configured UDS collection/P2/P2* windows and per-responder pending deadlines; RemoteDiag forwards raw responses without interpreting NRC; result may be partial/none. Do not finish immediately after the first positive response.

## 6. CAN/ISO-TP fixture and actual frames

| Mapping | Request CAN ID | Response CAN ID | Role |
|---|---|---|---|
| External ECU A | 0x7E0 | 0x7E8 | Physical exchange; A response FC sent on 0x7E0 |
| External ECU B | 0x7E1 | 0x7E9 | Physical exchange; B response FC sent on 0x7E1 |
| Functional group G | 0x7DF | Per-ECU response IDs above | One broadcast SF, distinct physical response channels |
| LOCAL_TCU | No CAN ID | No CAN ID | RemoteDiag→Diagnostic local API |

IDs are fixture examples, not universal assignment or mandated production addressing. Suggested raw request frame for ReadVIN:

```text
Physical A:  CAN ID 7E0, DLC8, data 03 22 F1 90 00 00 00 00
Functional:  CAN ID 7DF, DLC8, data 03 22 F1 90 00 00 00 00
             03 = ISO-TP Single Frame payload length
UDS above MCU boundary is only: 22 F1 90
```

A 17-byte VIN response has 20-byte UDS payload (`62 F1 90` +17 VIN bytes), requiring FF/CF/FC exchange on classic CAN. MCU returns one reassembled PDU to RemoteDiag; candump/test harness observes all frames including Flow Control. RemoteDiag must not build PCI or sequence CF itself.

MCU simulator process can wrap Linux `CAN_ISOTP` sockets on vcan for physical exchanges and per-ECU response receive contexts, plus bounded raw SocketCAN Single Frame functional TX (or kernel SF-broadcast option if supported). Configure/arm all responder receive channels **before sending** group SF. Kernel owns segmentation/flow control in this implementation, MCU service owns API/lifecycle/parameters/error reporting; no need MCU hardware or a second manually implemented ISO-TP stack. External ECU simulator uses separate receive/server endpoints on same kernel/bus; it is not merged with MCU service.

## 7. Timing, concurrency and outcomes — selected draft profile

Defaults below are engineering proposal, not new user approval or ISO conformance claims.

- Maximum16 active ADA transactions / maximum8 functional responders per configured group; otherwise OVERLOADED/UNSUPPORTED_GROUP before transmit. No durable job queue in this reference slice.
- One active transaction for each affected physical target, local tester session and bus functional domain; functional acquisition reserves all configured member channels atomically, BUSY if overlap. Physical requests to unrelated ECU may run concurrently within resource limit. Logical tester-session sharing needs explicit arbitration, no cross-tester security transfer.
- Overall deadline15s, maximum30s. Physical P2=100ms/P2*=1000ms initial profile; session timing response changes require ADA validation and must not exceed overall deadline.
- ADA selects functional initial collection window200ms; RemoteDiag executes the configured collection timer after confirmed request transmit (or local dispatch for local-only group). Wait for all initial responses within window; responders returning NRC78 get individual P2* wait bounded by overall deadline. Window expiry closes unseen responder set; pending receivers stay armed until ADA closes them or absolute context ceiling expires. Unknown/unconfigured response sources are counted/rejected, not auto-enrolled. No guaranteed known ECU count or required reply. Late first response is counted/discarded, not assigned to next transaction.
- MCU emits separate TX_ACCEPTED and TX_COMPLETE; P2 starts only at the confirmed virtual-driver/transport transmit-completion timestamp, not at an IPC queue write. Candidate Linux physical adapter uses CAN_ISOTP_WAIT_TX_DONE where supported; functional raw SF uses local TX confirmation/echo. Kernel capability is a feasibility check, not assumed universal. Record separate branch transmit/dispatch timestamps; ADA uses branch-specific initial windows and an overall start deadline. A local dispatch or external send failure after reservation is PARTIAL_DISPATCH/route error, never silent ECU non-response; successful side effects cannot be rolled back.
- ISO-TP timers/Flow Control/sequence faults belong MCU and are reported as transport errors, distinct from ADA UDS P2/P2* or an ECU NRC. Channel init/profile transfer deadlines must be shorter than overall deadline; exact kernel options verified in SWE.2 feasibility.
- Cancellation closes observation/execution context and prevents future dispatch; does not undo a request already delivered or server side effects. ADA reports possible outcome unknown, never promises ECU operation undone.
- Caller/service crash: no automatic retransmit. Runtime contexts/generations are invalidated; active CLI sees disconnected/INTERRUPTED after reconnect if runtime record retained, otherwise UNKNOWN_TRANSACTION and explicit no-resume. Diagnostic server session timeout behavior stays server-owned. Power loss gives no durable result guarantee in this proposal.
- Transport generation and endpoint closure guard late frames within configured lab delay bounds; unresolved ambiguous delayed same-SID wire responses are a documented protocol limitation, not hidden by invented request_id fields.

## 8. Changed assumptions and scope reconciliation

This is a **change proposal**, not globally marked Accepted. User stated direction takes precedence over the old external tester/job interpretation, but concrete APIs/timers/group membership are proposed.

| Existing material | Required change before baseline |
|---|---|
| SYS.3 Diagnostic Execution + RemoteDiag durable jobs | Diagnostic becomes local UDS server; RemoteDiag becomes routing coordinator; ADA owns tester/access transaction handling |
| SYS-CMD and SYS-DIAG durable admission/cloud result ACK | Not applied automatically to CLI-only routing slice. Keep old requirements/history until formal change review: decide retired/deferred/reallocated IDs, do not silently erase |
| Existing ECU-PROFILE-1 response oracle | Reuse configured DID/session/SecurityAccess subset for local server and external responders without 0x11 reset side effects |
| External DoIP and cloud diag | Deferred from initial CAN/local slice; no new requirement claiming already implemented |
| 9 core+4 app process catalog | ADA and MCU communication added, Diagnostic/RemoteDiag responsibilities changed. Counts are not updated as accepted before proposal review |

## 9. Verification plan

1. Physical local ReadVIN returns local Diagnostic value; no CAN frame emitted.
2. Physical external A returns source A; capture actual SF/FF/FC/CF on vcan, RemoteDiag sees reassembled PDU only.
3. Functional G={LOCAL_TCU,A,B}: local dispatch once +one 7DF frame; collect distinct three VIN responses, no early-close after first.
4. B silent: group result shows responses actually seen/partial context, no invented NRC; all silent→NO_RESPONSE.
5. Functional request >7 bytes or unsupported SID rejected at ADA before any send; MCU independently enforces configured transport capability.
6. NRC78 per ECU does not block unrelated responder; repeated pending bounded by overall deadline.
7. Wrong SID/DID/malformed PDU classified by ADA; ISO-TP sequence/flow-control faults separately surfaced by MCU.
8. Overlapping physical/group transaction rejects BUSY before send; unknown group member source cannot impersonate another ECU.
9. ADA/RemoteDiag/MCU restart invalidates contexts; no automatic replay, late frames not mapped using stale IPC generation.
10. Source request/response permissions and maximum lengths enforced at every service boundary; normal CLI cannot bypass ADA by opening lower service APIs.

All scenarios NOT RUN. Diagrams: [layers](diagrams/layers.puml), [physical local/external](diagrams/physical.puml), [functional fan-out](diagrams/functional.puml). Concrete IDL, encoding and classes wait SWE.2/3 after this scope review.

## 10. Clarifications after ISO source review — 2026-11-21

- ADA directly calls MCU partial-network management API: AcquirePartialNetwork(network_id,caller_context) → acquisition token + READY/error; ReleasePartialNetwork(token). MCU owns state/shared holds; command accepted is not network-ready. ADA resolves/opens required networks for both physical and functional routes.
- Session preparation is an ordinary UDS request `10 03` via RemoteDiag/MCU. ADA validates `50 03` response before main operation. For functional groups ADA classifies required preparation per ECU/group; do not infer every member entered extended session from one response. Exact per-ECU preparation policy remains proposal for SWE.1.
- TesterPresent belongs session policy, not a compulsory timer per SID. Default session does not require it (§9.2 Table25); non-default maintenance follows §9.6 and applicable timing specifications. ADA schedules maintenance, RemoteDiag executes configured request/response-wait machinery; ECU server manages its session inactivity.
- Replace any blanket no-TesterPresent-while-pending rule: ordinary same-instance requests serialize, other ECU sessions can be maintained (§7.1), and functional valid `3E 80` has specific bypass behavior (§7.5.6). The earlier functional allowlist `22 F190` applies main operation; functional `3E 80` maintenance is a separately controlled capability, not accidentally blocked by the main-operation allowlist.
- Proposed2s keepalive/S3 fixture values remain engineering profile parameters to validate, not Part1 universal mandates. ISO14229-2 and applicable CAN implementation/ISO15765-2 must be consulted for complete timing/transport behavior.

## 11. Latest user review — request handling and deferred decisions

Local TCU path accepted. ADA owns an incoming request queue for sequential processing; exact scheduling scope/capacity is deferred. Reuse of an extended session for following same-target operations is directionally desired; multi-ECU/session details are deferred. No mandatory tester OpenAccess/CloseAccess API.

Network acquire failure must retry a finite number then return platform error with main request not sent; count/backoff/deadline unselected. Session preparation failure returns failure, retaining actual ECU NRC where present; main request not sent. Main-request timeout returns failure with timeout category and no automatic retransmit. Invalid response format/DID/SID returns validation failure.

Functional preparation/completion is operation-specific: some operations can complete on first valid positive, others wait their collection deadline. The earlier generic200ms/collect-all/atomic-all-members and16 concurrent assumptions are **unaccepted examples**, not current uniform requirements. No all-or-fail choice made. Detailed policy must be resolved per operation before implementation.

Authoritative deferred-decision tracking: [open points](open-points.md), DP-001..013. It takes precedence over earlier unaccepted defaults in this proposal. Each implementation task must resolve or explicitly scope out relevant DP before coding that behavior.

## 12. Request outcome contract clarification — user agreement 2026-11-21

User không yêu cầu request lifecycle/status model (VALIDATING/QUEUED/PREPARING/EXECUTING...). Bỏ nó khỏi required public contract; kết quả cuối và bộ lỗi đủ cho nhu cầu hiện tại. Progress API/state machine nội bộ không bắt buộc, để detailed design quyết định nếu cần. Không đồng nghĩa bỏ eligibility checks, queue hoặc timer. Không tự expose stage/open/close-access như requirement.

Platform error catalogue được user chấp thuận ở mức tên/ý nghĩa: INVALID_REQUEST, ACCESS_DENIED, UNKNOWN_TARGET, INVALID_CONFIGURATION, QUEUE_FULL, NETWORK_PREPARATION_FAILED, SESSION_PREPARATION_FAILED, TRANSPORT_ERROR, RESPONSE_TIMEOUT, INVALID_RESPONSE, REQUEST_INTERRUPTED. ECU_NEGATIVE_RESPONSE là kết quả response UDS hợp lệ bị ECU từ chối, giữ raw response/NRC; NRC78 không phải terminal failure. Numeric codes, serialized schema và các field outcome bổ sung chưa chốt.

Tiếp theo: contract kết quả physical/functional tối giản theo operation policy, không thêm progress model.

## 13. Final result semantic contract — agreed 2026-11-21

One final result per request, not a public progress/lifecycle stream. Semantic fields: request_id, overall error, responses[] containing source_ecu, raw uds_response and validation_error when relevant. No duplicate status field required. Encoding/IDL remains design follow-up.

Physical positive → OK + response; ECU negative final → ECU_NEGATIVE_RESPONSE + original7F/SID/NRC; no response before deadline → RESPONSE_TIMEOUT +empty responses. NRC78 is intermediate handling, not terminal ECU rejection. Invalid response handling retains source/raw data within configured safe limits and marks validation_error; exact representation is not a wire schema yet.

Functional overall error follows operation-specific completion policy. Under a collection operation permitting mixed results, OK means collection completed as required, not all ECUs positive; response list may include positive and NRC from different sources. Silence is not automatically failure unless operation requires that responder. First-positive can complete early; late-response handling remains DP-007. Do not make up an NRC for silent ECU.

Failure cases may carry already collected responses; no complete-history promise. Final-result delivery/disconnect behavior and exact requestID scoping remain detailed contracts to define, no implicit durable job/replay guarantee.

## 14. Input contract agreed and SWE.1 allocation started

User accepted request_id/addressing/logical target/raw UDS request; ADA resolves ECU configuration and operation policy, no caller-supplied CAN/PN/timer requirement. First derived spec: [ADA SWE.1](../../swe1/ada-requirements.md). Sources and unresolved SYS.2 reconciliation are explicit; no false full trace or implementation-readiness claim.

## 15. Synchronous contract and MCU correlation — 2026-11-22

User clarification: ADA→RemoteDiag and RemoteDiag→MCU use synchronous request/response API calls. Queues/arbitration in ADA/MCU may support that contract; synchronous call semantics do not dictate thread implementation or imply ECU wire traffic is synchronous. Do not reintroduce callback/progress stream as required public behavior.

MCU owns matching external responses to the active transport request and identifying their source; RemoteDiag is not a second ECU-response correlator. RemoteDiag associates its current API invocation with the returned MCU result and forwards source/context metadata unchanged. Earlier RD-004/010 proposal wording assigning wire matching to RemoteDiag is replaced accordingly. Boundary validation remains mandatory.

MCU API may deliver one response in multiple chunks. RemoteDiag assembles these API chunks within its configured MCU response budget; this is distinct from MCU-owned CAN/ISO-TP reassembly. If the budget expires before the complete response is available, return partial received bytes with timeout/incomplete metadata to ADA, never label them a successful complete UDS response. MCU still reports ISO-TP reassembly/transport faults separately. A subset of complete ECU responses in a functional collection is a different partial-result case and follows operation policy; functional silence alone does not prove incompleteness. Exact chunk length/order/end markers, partial-result schema and bounded synchronous-read/deadline behavior remain DP-014. ADA validates complete UDS data and handles incomplete/timeout outcomes without misclassifying truncated data as normal success.

Timer agreements between ADA/RemoteDiag and RemoteDiag/MCU are distinct; neither is automatically equivalent to ECU P2/P2*, S3/session maintenance or ISO-TP timers. Queue wait, network/session preparation and API transport overhead must have documented inclusion/exclusion. Compatible nesting/deadline propagation required before implementation, not one shared hardcoded timeout.

ISO-TP segmentation/control (SF/FF/CF/FC, sequence, Flow Control and transport timing) belongs MCU/kernel under ISO15765-2. UDS DiagnosticSessionControl SID0x10 (e.g.1003 extended) under ISO14229-1 changes ECU diagnostic behavior/security context, not message fragmentation. ISO-TP transport connection/context is not a UDS diagnostic session.

## 16. Local server first increment

User proposes minimal22/19/2C server,1901/02/03, others unsupported initially as protocol permits. See [local profile proposal](local-server-profile.md); static/dynamic DID catalog, DTC/snapshot storage and session gating must align. Other functional scope/user agreements not silently changed.
