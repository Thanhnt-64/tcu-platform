# Power / Connectivity / VehicleData — implementation checkpoint

Status: IMPLEMENTED ENGINEERING INCREMENT / USER REVIEW PENDING. User yêu cầu tiếp tục ba service sau diagnostic correction a6c1095 đã push. Branch project-setup, initial worktree clean. Không tạo sub-agent: user chưa giao parallel implementation trong task mới. Main trực tiếp implement/review/test; không gắn nhãn independent review. Latest document-sync checkpoint phía cuối supersedes publication/pending trong lịch sử bên dưới; code9d6f645 đã push.

## Scope và decisions

- PowerMgr, ConnectivityMgr, VehicleDataMgr là3process riêng, sourceCode/services/{power,connectivity,vehicle-data}/{interface,service}. Native binderSocket typed business Interface/Proxy/Stub theo ADA; bounded binary DTO/auth helpers hiện có, không JSON runtime/dependency mới hoặc versioned alternate implementations.
- Profile gốc PWR-SIM-1/VD-SIM-1/NET-SIM-1. Numeric defaults là engineering working profile để implement theo user direction, không tự user-baseline. Power source/ignition và Lifecycle gate có authenticated fixture API riêng; không thêm board-power API vào MCU.
- Power canonical ignition: source UNKNOWN khác LOST, split quality,3000ms stale, active→OFF epoch60000ms, TTL≤15000ms,32global/8owner holds,256outcomes120s, exact historical retry/current validity, release không đòi source/gate eligibility.
- Vehicle owns speed/fuel decoder0x321LE/0x322BE, DLC8/status/padding/sentinel/domain, split quality/stale500ms/3000ms. Ignition projection đọc Power current context với origin clock/generation,500ms cache ceiling/50ms revalidation, unconfirmed history không thành canonical stale.
- Connectivity policy giữ1s/500ms/3rounds/evidence1500ms/recovery30s, selected khác OS verified effect. Linux backend chỉ chạy trong pinned isolated namespace do harness provision, không sửa host default. Cloud thiếu capability thì actualroute test BLOCKED; fixture policy tests không ghi thành kernel route PASS.
- ConfigMgr runtime và Lifecycle runtime chưa có. Không fill ConfigMgr business trong task này; preference convenience API phải báo dependency unavailable khi chưa có Config provider, không bypass persistence. Trusted fixed profile, restart-only config; Lifecycle gate được fixture mô phỏng riêng và startup UNKNOWN, chặn route/hold mutation cho tới sync.
- Observe binding dùng native reverse typed listener callback, bounded8latest slots, atomic initial snapshot registration; explicit activation ACK sau initial reply để bảo đảm initial-before-successor, timeout/gap/resync. SyncRPC vẫn trên native workers, external events vào InputMgr/MainLooper. No lock held across callback/Power/OS I/O.

## Deliverables / pending

1. SWE.2/3 working allocation/API/ownership/budgets/gate disposition +PlantUML.
2. Three runnable current services, read +meaningful business mutations +authorized fixture APIs, native bindings implemented .cpp, Linux route capability gate, actual UDP probes and controlled external fixture.
3. Meaningful pure state tests with controlled clock +separate process C++typed integration; guard/format/spec/build/regression. Actual kernel route/UbuntuBBB/resource targets chỉ PASS khi có evidence.
4. README/source guide/dependency review/requirement trace/verification/current status/handoff. Local commit checkpoint vàmột finalcommit trướcpublication; chỉ push khi user yêu cầu.

Source of truth: docs/swe1/{power-manager-requirements,lifecycle-power-contract,vehicle-data-requirements,vehicle-data-signal-profile,connectivity-manager-requirements,connectivity-network-profile}.md; rootSKILL/AGENTS. Old diagnostic checkpoints/history không tự authorize mở business khác.

Next resume: đọc checkpoint này và currentgitdiff trước edits. Có local WIP51d59a1 và uncommitted completion; amend phần unpublished thành một finalcommit, không sửa publisheda6c1095. Không push nếu chưa được giao trong task mới. Tránh claim mọi SRS requirement/gate đã closed từ selected test PASS.

## Checkpoint — code và unit baseline

Đã có3service sources, concrete native business/fixture/listener Proxy/Stub codecs, managers/InputMgr/State/main và core build/unit targets. Shared additions chỉ finite F64 binary primitive +Linux HostBootId helper, không runtime dependency mới. Public familyIDs0x1401..03(Power),1501..03(Network),1601..03(Vehicle); observation includes atomic initial/activation/latest slot +explicit1s confidence lease/CheckObservation.

- `make -j2 build-core-services` PASS trong /workspace/scratch/core-build3.log; first failure do missing Utilities.h/unused helper, đã sửa. Output vẫn canonical build/diagnostic/bin, reuse native libraries/support.
- `make -j2 test-core-units build-core-services` PASS /workspace/scratch/core-resync-build-fixed.log:4Power+4Vehicle+5Connectivity groups. Tests dùng controlledclock, không wall-clock proof hoặc kernel route acceptance.
- Producer bugs found/fixed: startupOFF trả INVALID_REQUEST thay vì HOLD_BUDGET_UNAVAILABLE khi epoch chưa có; equal-revision gate resync không restoreauthority và obsolete resync có thể restore sourceconnected. Added regression trướcfix, fixed current-snapshot/origin/fence behavior. Một fixture call nhầm string thànhbool đã sửa argument, không nới assertions.
- Power/Vehicle/Connectivity units hiện kiểm ownership/retry/15s/60s/120s/capacity,22CANvectors/ingressage/quality/projection,3round/evidenceexpiry/30srecovery/override/fencedroute/uncertain-ACK/no fake Linux proof.
- ScopedLinux adapter đã compile, chỉ pinned /run/netns/tcu-core, ownproto186/metric4242, capabilitydrop trướcthreads, netlinkinspect/source-boundUDP/unboundcanary/pendingreconcile. Actual Linuxrun chưa thực hiện; Cloud CapNetAdmin=false, AF_CANerrno97, iproute2 có sẵn. Kernel/namespaceproof phải BLOCKED khi thiếucapability.
- SWE.2/3 drafts và2PlantUMLsources đã viết. Next: native C++CLI +independent-process harness/observer race/capacity/role/restart/stop, Linux host gated harness, directreview/focusedsanitizers/diagnosticregression/docstrace +finalquality. Chưa có IPC integration PASS hoặc finalcommit.

## Checkpoint — native integration và direct review

- C++core-services-cli, separate-process check_core_services.py và interactive run_core_services.py đã có. Tất cả client gọi concrete typed native Proxy; fixture credentials chỉ ephemeral env, không print mutation tokens. Observer harness ban đầu đếm nhầm4groups thay vì3named outputs; sửa harness theo3tên assertions thật, không nới business assertions. Failure retained tại /workspace/scratch/core-integration-first-failure.json.
- Native suite9/9PASS: build/core-services/integration-final.json và artifacts; actual callbacks/initial fence/slow-consumer closure/8+1cap, actual500msTTL/replay/concurrent same-ID/owner-disconnect expiry, frame60/50/Power projection, simulated fallback, Power dependency loss, graceful stop, Linux invalid-scope guard/hostroute unchanged vàmissingcredentials.
- Existing diagnostic fast regression17/17PASS tại build/core-services/diagnostic-regression.json sau sharedF64/HostIdentity additions. Không rerun420s retention vì không sửa diagnostic business/old wire primitives.
- Actual Linux runner check_connectivity_linux.py +network_fixture.py đã có fixed namespaces/topology, source policy, UDP targets/unbound canary/AF_PACKET header-only capture/30srecovery/protected routes+rules/cleanup. Chạy Cloud exit77BLOCKED: build/core-services/linux-report.json; không thử mutations, hostrouteunchanged. Namespace/capability requirements chưa được bypass. Actual privileged branch chưa chạy, không gọi kernelPASS.
- Direct review bổ sung Linux canonical attributes (không bỏ qua nestedmetrics), explicit RTM_GETROUTE FIB lookup trước canary. Compile và invalid-scope IPCPASS; actual FIB/mutation path vẫnBLOCKED.
- Review tìm token-bucket reorderbug: older pinned ingress lấy mutex muộn làm bucketAt lùi, nextframe được refillthừa. Added failing regression /workspace/scratch/core-bucket-before.log; fix monotonic max(bucketAt,ingress), counter-only revision update. Current build/unit in /workspace/scratch/core-bucket-fixed-build.log, cần đọc kết quả. Receipt reservation mặc định OUTCOME_UNCERTAIN và finalcopy-before-move tránh falseOK nếu allocationfail sau effect; faultallocation chưa inject, không claim exhaustiveOOMproof.
- Focused ASAN/UBSAN13groups đã pass trước bucketfix; cần rerun incremental sau state changes. /workspace/scratch/core-sanitizers.log. Shared/native runtime instrumentation scope phải ghi chính xác.

Remaining: final units+sanitizers+native rerun theo changed state; source guide/module READMEs; grouped requirement trace/verification/main review +sanitized evidence; status/backlog/next-session/activity-log vàindexes/SWE.1current pointers; make review-check, staged diff review vàamendWIP một final local commit. Chưa final handoff/userreview/push; Config/Lifecycle/Health runtime, targetUbuntu/BBB vàfinite aggregateCPU/RSS/nativeDriver quotas vẫnopen.

## Final checkpoint — ready for review

Production source đã freeze và full native build/Config declaration compile PASS trong /workspace/scratch/core-build-final.log. Units13groups và ASAN/UBSAN13groups PASS sau bucket/receipt/binding bound fixes. ASAN chỉ instrument project support/interfaces/State/test, không reused native objects/workers/kernel. Final native integration9/9PASS tại build/core-services/integration-complete.json; actual500ms hold/typedcallbacks/roles/capacity/partial dependency/stop/scopeguard. Existing diagnosticfast17PASS, long suite không rerun vì old business/wire primitives không đổi.

Interactive demo status/wifi-down/status/wifi-up/hold-test/quit exit0, /workspace/scratch/core-demo-smoke.log. New scripts py_compile PASS. Actual Linux runner build/core-services/linux-complete.json vẫn exit77BLOCKED trước mutation, hostroute unchanged; privileged topology/FIB/mutation/capture path chưa actualrun. Không yêu cầu nới capability hoặc sửa hostroute để vượt gate.

Main/fixture request wire ceiling4KiB, listener16KiB. Source guide/module READMEs, SWE.2/3+PlantUML, SWE.1current pointers, grouped100requirement trace/limits/main direct review vàsanitized evidence/source hashes đã viết. make review-check PASS: format102ownedfiles, architecture native guards,1065locallinks/559IDs/41PlantUML envelopes ở vòng đầu; finalhook sẽ kiểm lại staged result. Không protocol/hardware/diagramrender/wholeSWE acceptance từ structural checks.

Author/test/directreview=main, không independent/useracceptance. Task041InReview; Task042actualLinuxBLOCKED; Task043realConfig/Lifecycle/Health/resourcesTodo. Không linkedruntime mới, không đổi submodule085a152. Chỉ còn amend unpublishedWIP51d59a1 thànhmộtfinal localcommit để bàn giao; không push khi chưa usergiao. Nếu bị ngắt ngay ở bướccommit: xem gitstatus, evidence/hashmanifest vàhookresult trước khiamend; không amend publisheda6c1095.

## Document-sync checkpoint — sau publication9d6f645

User đã yêu cầu và main đã push9d6f645 lênproject-setup (onecommit publication). Tiếp đó user yêu cầu update documents/spec SYS/SWE nếu thiếu; task mới documentation-only, noagents/no code edits/no forcepush/amend publishedhistory.

Đã sửa SYS.3 old Diagnostic-executor/Remote-durable-job ownership thành ADA/Remote bridge/localserver/MCU, catalogue11serviceSRS/7executables/4appcandidates/Driverinfra;6PlantUML sources theo current design, Lifecycle diagram target-only. Added SYS→SWE allocation, core native ICD, expanded core SWE.2/3 algorithms, strategy draft cho SWE.4/5/6/SYS.4/5. SYS.1clarification/SYS.2addenda/SWE.1metadata/profile/indices vàprojecthandoff đồng bộ; durablejobs/realmanagement/actualkernelLinux/resources gaps giữ nguyên. DP-013documentallocation part reconciled, futureworkflow owner review vẫnopen.

Final checks: make review-check PASS1299links/559IDs/41PlantUML envelopes, format102projectfiles/nativeguards/whitespace; normative comparisonPASS20STKrows+201matchingSYS/SWEtablerows+395SWErequirementblocks unchanged; all123projectsource/toolhashes từtested coremanifest unchanged. ICD inventory30distinctmethods/9APIIDs present;6SYS.3diagrams quotedlabels/envelope checked, fullrenderer unavailable, không render claim. [Review](../verification/spec-sync-review.md) đã ghi findings/impact/evidence/limits. Existing runtime JSONreports giữ nguyên, không rerun/fake newresults cho doc-only change. Stage chỉREADME/docs; lưuone local documentation commit trên9d6f645, không amend/push publishedhistory. TASK044InReview, TASK024strategyDraftInReview; publication phải theo user request riêng.
