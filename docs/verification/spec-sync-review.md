# SYS/SWE documentation synchronization review

Ngày2026-12-19; author và direct reviewer: main agent self-review. User yêu cầu cập nhật document/spec sau khi core `9d6f645` đã push; diagnostic source basis `a6c1095`. Không có sub-agent/independent reviewer trong doc task này. Work product là documentation increment riêng, không amend published code hoặc đổi acceptance thành trạng thái đã implement.

## Scope và findings

| Finding | Before → resulting artifact | Impact / remaining gate |
|---|---|---|
| DOC-01 diagnostic ownership stale | SYS.3 Diagnostic external-executor +Remote durable-job store → [current architecture](../sys3/system-architecture.md)/[catalog](../sys3/service-catalog.md): ADA policy, Remote bridge, local server, MCU transport | Theo user clarification/SYS-RD/LD/MCU. SYS-CMD/SYS-DIAG durable intent giữ ID nhưng defer; future workflow owner/baseline review chưa closedDP013 |
| DOC-02 process inventory stale |9platform+4apps old count →11serviceSRS gồm10core+1MCU,7executables,Config skeleton,3core drafts,4apps deferred; Driverinfra separate | Inventory không là total active deployment/SoftwareItem count. No combined7service or target resource acceptance claim |
| DOC-03 topology/protocol diagrams stale | Old namespace/uplink, Diagnostic openingCAN, Vehicle oldsync →6updated SYS.3 PlantUML sources | Current pinned tcu-core isolated runner vsfixture; no hostNAT/Internet prerequisite. Lifecycle sequence explicit target-only; actual Linux/kernel tests remain BLOCKED |
| DOC-04 missing cross-level reading path | Requirements/design/code/evidence links distributed → [SYS→SWE allocation](../sys3/implementation-allocation.md) covers20STKs, parents, owners and declared gaps | Exact clause maps remain core100IDs/diagnostic/Config traces. No new acceptance evidence or renumbered requirements |
| DOC-05 core detail/API incomplete | Shared SWE.2/3 overviews → expanded components/execution/start-stop/State algorithms +[native ICD](../swe3/core-services-interface-contract.md) | Operations/DTO/roles/error/retry/clocks/Observe contract reflect9d6f645. Config/LC/Health/native aggregate quota limitations stay visible |
| DOC-06 stale no-runtime/current indices | Entry docs said no implementation/tests, current Remote name orSQLite were ambiguous →current SYS/SWE/verification entrypoints with revision/historical labels | Historical V1/V2/draft reports/designs retained, no source version duplicates or old report reclassified as new |
| DOC-07 verification strategy absent | TASK024 only planned →[strategy draft](strategy.md) with SWE.4/5/6/SYS.4/5 objectives, object/basis, increment sequence, evidence/verdict/rerun policy | Formal PAM/SoftwareItem scope, full target campaigns and user acceptance still pending; taskInReview, not whole-processDone |

## Consistency review và checks

- Compared unchanged20STKtable rows,201matching SYS/SWE-ID table rows và395SWE requirement sections against published9d6f645; wording/numeric acceptance/requirement bodies giữ nguyên. Unique requirement count559; metadata/clarifications/allocation/design/status/diagram changes có disposition ở trên. Matching table rows bao gồm references, không phải596unique requirements.
- All123project source/tool hashes trong frozen core manifest vẫn khớp. No C++/build/runtime dependency change; historical evidence JSON giữ nguyên. Không rerun hoặc claim new runtime PASS cho documentation-only task; existing reports chỉ support source/profile được pin của chúng.
- Direct source/ICD review:3business interfaces vàfixture/listener families có method/DTO/nativeID mappings, Power generation/clock/receipt-before-admission, Vehicle ingress/current-vs-history vàConnectivity effect/timing scope. `ReadSignal` thực tế nhậnSignalId nhưng trảwhole snapshot; trace wording đã sửa, không bịa thêm output field hoặc đổi code.
- `make review-check` là final structural check: format/native architecture guard, relative links/IDs,41PlantUML envelopes vàwhitespace. SYS.3 quotedlabels được kiểm không chứa accidental literalnewline. Full PlantUML renderer hiện không có; không claim grammar/render validation chỉ từ envelope check.
- Stage diff phải chỉ README/docs; final local commit theo project agreement, publication theo user request riêng. No requirement baseline, independent review, ISO/AUTOSAR/ASPICE conformance hoặc Ubuntu/BBB acceptance được suy từ doc update.

Final checks đã thực thi: `make review-check` PASS (102project C++files format, native architecture guard,1299local links/559unique requirementIDs/41PlantUML envelopes, whitespace). Source/requirement comparison vàICD header inventory PASS:30distinct method names,9native familyIDs có trong contract; no C++/tool hash drift hoặc historical JSON changes. Đây là source/document consistency checks, không full wire/semantic/render verification. Log ở ignored `/workspace/scratch/spec-sync-review-check.log`; precommit hook kiểm lại staged tree.

## Còn thiếu được giữ trong backlog

TASK039 MCU kernel actualwire vàTASK042 Linux route/probe/FIB/canary/capture/timing/fault/restart trên isolated Ubuntu; TASK028/043 Config runtime/adoption, real Lifecycle/supervisor/Health vàaggregate resource/queue/soak; app SWE.1/implementation vàfuture durable workflow owner; TASK024 formal test-object/boundary/fullcoverage. Đây là gaps cần implement/verify, không phải chỗ xóa requirement hoặc biến fake thành acceptance.
