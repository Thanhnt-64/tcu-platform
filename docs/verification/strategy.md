# Verification strategy — working project draft

Ngày2026-12-19, author/direct reviewer: main agent, user review pending. Phục vụ thực hành V-model, không ASPICE compliance/assessment hoặc baseline. Exact PAM edition và SoftwareItem boundary chưa chốt; classification dưới đây là tailored candidate theo test objective, không theo số process.

Basis: [SYS.1](../sys1/stakeholder-requirements.md), [SYS.2](../sys2/README.md), [SYS.3 allocation](../sys3/implementation-allocation.md), [SWE.1](../swe1/README.md), [SWE.2](../swe2/README.md), [SWE.3](../swe3/README.md). Existing executed software objects: diagnostic `a6c1095`, core `9d6f645`; Config declaration-only, other service/app runtimes deferred.

## 1. Object, basis và objective

| Verification activity | Basis / object | Current evidence và giới hạn |
|---|---|---|
| SWE.4 candidate: unit verification | SWE.3 unit algorithms/invariants; individual State/decoder/store/transport adapter units | Core13groups, focused sanitizer; diagnostic state/fsync/transport/validation tests theo reports. Controlled clock/injected syscall proof unit behavior, không actual OS wire/performance |
| SWE.5 candidate: software integration | SWE.2 component/publicbinding/execution/ownership; roots+native Proxy/Stub/Driver and dependencies | Core9native IPCgroups; corrected diagnostic local/external chain. Initial fence/callback/owner/dependency/stop scenarios. Final level cần SoftwareItem allocation review; not every RPC is automatically SYS.4 |
| SWE.6 candidate: software requirement verification | SWE.1 clauses/limits/error semantics; composed software under declared fixture | Exact-ID trace trong core/diagnostic/Config review. Partial clauses/untested limits remain explicit; test pass không complete toàn SRS |
| SYS.4 candidate: system integration | SYS.3 system elements/interfaces/deployment; services+OS/protocol/network/storage+external test equipment | Partial engineering integration exists. Actual Linux route/FIB/packet and kernel CAN acceptance blocked on Cloud; combined7service/Config/Lifecycle/Health integration not yet done |
| SYS.5 candidate: system verification | SYS.2 observable behavior/timing/resources; integrated TCU target scope/reference load | System cases planned; selected software results support clauses only. Ubuntu/BBB resource/load/protocol campaigns and app features missing; no whole-system PASS |
| Stakeholder validation | SYS.1 needs, target user workflows and acceptance | User reviews/demos distinct from verification; publication permission not blanket acceptance of profiles or every requirement |

Một run có thể hỗ trợ nhiều objectives nếu test object/setup/assertions và trace phù hợp. Không đếm lại cùng assertion thành evidence độc lập. Chưa gọi completed SYS.4/5 hoặc SWE.6 từ việc có unit +IPC suites.

## 2. Integration sequence và gates

| Increment | Test object/setup | Gate / current disposition |
|---|---|---|
| Native middleware/service binding | Pinned binderSocket085a152 +documented build-copy adapter; public typed interfaces/auth/deadlines/lifecycle | Existing native/corrected evidence; generic runtime/vendor dependency guard. Driver aggregate quota/reconnect/provisioning target work remains |
| Diagnostic local | CLI→ADA→RemoteDiag→Diagnostic, local persistent fixture catalog | Executed local vectors/storage/roles/no-CAN evidence; no external prep permitted for local branch |
| Diagnostic external | ADA PN API +RemoteDiag→MCU→ECU simulator, actual userspace frame fixture | Executed external/partial/functional/timeout/guard cases; actual kernel CAN/ISO-TP acceptance requires separate gated host runner |
| Core state/native | Power+Vehicle+Connectivity fixture backend, real Driver/C++clients/listeners | State/IPC assertions executed; fake policy never proves Linux route availability. Config/Lifecycle/Health replaced only by declared fixtures/static profile |
| Actual Linux paths | Scoped netns/veth/sourcepolicy/probe/FIB/unboundcanary/capture+protected controls | Runner exists; Cloud exit77/BLOCKED. Before acceptance add ACKloss/drift/restart/notification-timing/traffic campaigns beyond basic runner |
| Management integration | Real Config persistence/adoption, Lifecycle/supervisor stop/authority, Health registration/report | Deferred TASK-028/043; fixture gates/NOT_READY/read snapshots không là substitute |
| Full target +apps | Ubuntu/BBB inventory, normal reference load, actual network/CAN kernel, Telemetry/Cloud/NTRIP/SOME-IP | Deferred, app SRS first. No fixed deadline from unknown capacity; SYS.2 acceptance load/budget reviewed before campaign |

Admission for a run: linked requirement/design/profile, reproducible object/source/build, supported capability and deterministic fixture, expected outcome/measurement markers, safe scoped cleanup. Missing privilege/feature/precondition là BLOCKED/NOT_RUN, không điều chỉnh assertion cho pass. Working engineering defaults có thể dùng để learn/test nếu giữ rõ provenance và không gọi user-baselined.

## 3. Case design và evidence rules

- Unit: boundary trước/tại/sau expiry/stale, invalid/zero/sentinel/domain, owner/generation/CAS/immutable retry, capacity full/noearlyeviction, disconnect/restart/stop, partial/uncertain outcomes. Chọn cases từ contract/failure model, không mirror implementation line-for-line.
- Native integration: consumer dùng concrete typed Proxy qua Driver/Stub tới business; independent endpoint/process khi mục tiêu là IPC. Kiểm role denied, codec/version/field bounds, callback initial fence/final update, overload/cancel, failure isolation và resource cleanup.
- System/network: actual route/interface before/after, source/device traffic, protected management/vehicle/control plane, original decision/effect/verify/publish markers. Label/reconnect/log đơn lẻ không proof actual effect. Kernel injected calls hoặc userspace simulator không proof kernel SocketCAN.
- Resources/timing: ghi CPU/RSS/log/aggregate queued bytes cùng scope/load/duration; distinguish count limits và total allocation. Controlled clock không là wall time; measured one stop latency không là universal realtime. Parent timing unproven nếu không có exact/valid conservative effect evidence.
- Durability: committed success, failure beforecommit, outcomeuncertain afterrename/ACKloss, restart/corrupt data/recovery; không fake rollback hoặc blind side-effect replay. Live RAM contexts khác durable job acceptance.
- Security: functional authorization/provisioning/certificate validation theo declared library/profile, no credential/token logs. Current HMAC binding proof không là TLS/encryption/production deployment acceptance.

Evidence record tối thiểu: case ID/objective +requirement clauses, source commit/hash/build/dependency pin, environment/target/capabilities, profile/input/seed/faultschedule, expected/actual/markers, verdict/reason/limits, author/tester/reviewer và independence thực tế. Raw runtime logs nằm ignored scoped artifact directory; chỉ sanitized summaries/hash manifest vào Git, không secrets. Historical report giữ nguyên revision, không sửa PASS/FAIL theo source mới.

Verdicts: PASS cho assertions đã thực thi trong declared scope; FAIL khi expected không đạt; PARTIAL khi chỉ subset clauses/setup được chứng minh; BLOCKED khi precondition/capability thiếu; NOT_RUN khi chưa chạy. Incompatible/missing feature phải visible, không bị lược khỏi summary. Fresh evidence sau fix phải giữ regression/assertions, exploratory failures có disposition.

## 4. Current report catalogue và reproducibility

| Object / commands | Report / authority |
|---|---|
| `make test-core-units`; `make test-core-services` | [Core verification](core-services-verification.md), `evidence/core-services-*.json`;13unit/9IPC groups, scoped sanitizer and hash manifest |
| `python3 tools/check_connectivity_linux.py` | [Linux report](evidence/core-services-linux.json), current BLOCKED77; privileged branch chưa được thực thi trên Cloud |
| `make test-diagnostic-units`; `python3 tools/check_diagnostic.py`; optional `--external` / `--long` | [Corrected diagnostic verification](ipc-correction-verification.md) và [trace](ipc-correction-trace.md). Old V1/V2 reports chỉ historical; long retention pinned to measured source |
| `python3 tools/check_mcu_kernel.py` | [MCU guide](../../sourceCode/services/mcu/README.md), actual kernel host acceptance TASK-039; no userspace substitute |
| `make check-config-declarations` | Config header/TU compile, [review](configuration-swe3-review.md); no runtime functional proof |
| `make review-check` | Formatting/native architecture/spec links/IDs/PlantUML envelopes/whitespace only; no diagramrender/protocol/hardware acceptance |

Rerun theo impact: code/ABI/dependency/policy change → affected units/native chain +relevant timing/fault tests; shared helper/native adapter → impacted consumers; doc-only change → links/IDs/semantics/PlantUML/source consistency review. Không rerun long/whole suites khi source/assertions không đổi và không có concern mới. Nếu review phát hiện behavior mismatch, mở issue/requirement gate và kiểm code riêng, không đổi spec để hợp thức hóa bug.

## 5. Readiness/completion và tracking

Done cho một increment cần requirements/design/trace rõ, executed evidence đúng object/setup, failed findings được xử lý hoặc scoped-deferred có owner, direct review và handoff. Không tự gán user acceptance hoặc independent review. Baseline cần user review artifact/scope và exact commit; push không là baseline.

TASK-024 hiện có strategy draft để review, chưa completed coverage/SoftwareItem allocation. TASK-039 kernel MCU, TASK-042 Linux Connectivity, TASK-043 management/resources và TASK-028 Config runtime giữ current blockers. Exact10-minute target load/CPU/RSS/log campaign, combined deployment, standards editions/conformance và app strategy sẽ refine khi các elements sẵn sàng. [SYS.2/3 planned catalogue](sys2-sys3-review.md) là input, [allocation](../sys3/implementation-allocation.md) chỉ ra gap; không xóa planned acceptance vì implementation chưa đủ.
