# Diagnostic V2 — checkpoint tiếp tục công việc

> Historical checkpoint. Để resume công việc hiện tại, đọc [IPC correction checkpoint](ipc-correction-progress.md); không rerun commands cũ trên source đã thay binding.

Status: **V2 implementation + selected verification hoàn tất; kernel actual-host acceptance BLOCKED. Publication xác minh bằng Git remote.**

## Mục tiêu và acceptance

1. MCU implement kernel SocketCAN/CAN_ISOTP thật, fail-closed capability nếu host không hỗ trợ; giữ SIMCAN regression.
2. CURRENT_TCU đi ADA→RemoteDiag→Diagnostic process riêng, không đi MCU/PN. Local22/19(01/02/03)/2C theo LOCAL-DIAG-1 + durable DTC, RAM dynamic DID và admin fixture isolation.
3. Bổ sung evidence cho5PARTIAL V1: control/retention/guard, wire auth replay, lease120s/tombstone300s, quotas/ID cache, active shutdown/disconnect. Dùng wall-clock tests hoặc chỉ rõ chứng minh bounds không reachable; không bịa full-capacity execution.
4. Regression external, docs/source trace, runnable launcher và durable reports/source hashes. Kernel runtime vẫn cần host có AF_CAN: không claim complete acceptance khi Cloud không chạy được.

## Owners / file boundaries

- /root/mcu_v2_resume: sourceCode/services/mcu/**, kernel-specific simulator/tools/tests. Private ICanTransport + KernelCanTransport, giữ SIMCAN. Không root/common/build edits.
- /root/local_diag_v2_resume: sourceCode/services/diagnostic/**. DiagnosticApi0x1301 name tcu.diagnostic, DiagnosticMgr process, SQLite persistence/catalog/dynamic/quality/admin controls. Không Remote/ADA/build edits.
- /root/tester_v2_resume: tools/check_diagnostic_v2.py + docs/verification/diagnostic-v2-verification.md. Independent assertions + reports; V1 runner giữ frozen.
- root: common runtime nếu cần, ADA/Remote local integration, build/launcher, project/design/docs, provision deps, điều phối reference-load tests; no concurrent heavy builds khi test timing.

## Interface đã giao

Local Execute {api_major:1,operation:Execute,request_id,target:CURRENT_TCU,addressing,uds_hex,call_deadline_mono_ns:string}; only authenticated DIAG_BRIDGE. Result {api_major,request_id,error,uds_hex:null|string,suppressed:bool,source:CURRENT_TCU,fixture_revision,live_revision,did_lengths}. DID lengths metadata lấy cùng locked snapshot; ADA kiểm static catalog và dynamic bounded length trước validate actual PDU. Remote trả response source localbus0/responder0, forward did_lengths; suppression không fake positive PDU.

Admin TEST_ADMIN riêng: GetState/GetCapabilities, SetLiveFixture with CASexpected_live_revision +quality, ReplaceDtcDataset/ResetFixture CASexpected_revision +validated full dataset, ConfigureFaults fail_next_commit. Agent local gửi schema cụ thể cho tester. Đọc đầy đủ SWE-DIAG/SWE-DATA trước sửa business, ưu tiên malformed-format NRC trước backend readiness.

Kernel interface agentMCU đề xuất Arm trả TransportResult để atomicfail trướcTX; physical ISO-TP kernel, raw SF functional nếu thiếuSF_BROADCAST, exact local-echo TX confirmation có boundedwait/cancel vàcapabilitydetail, không userspace reassembler thứhai. Kernel support thực tế phải verify options/buffer/module gate/echo/guard trên host. Cloud vừa repro AF_CAN RAW/ISOTP errno97, không giảfallback.

## Dependencies/environment

Managed environment ccarenv_b64_Y2NhcmVudl8zZTEzNjdkNWJkOTQ4MTkxYjAyOWNjNjc0ZjQwNWM2Mg running, networkunrestricted. Asio cache build/deps/asio/include còn tồn tại. Hostlibsqlite3.so.0 và runtime3.53.1 có, sqlite3.h/pkgconfig chưa có. Root đã tải official3530100 header vào ignored build/deps/sqlite/include/sqlite3.h, provenance tại build/deps/sqlite/provenance.txt. URL https://www.sqlite.org/2026/sqlite-amalgamation-3530100.zip ; archiveSHA25636ad6e7f38540a3b21a2ac36340833f0a9e426bc1c752751c3ba669466827eae, headerSHA25616d6e2f265fb13ece42329da39a865d4c540045b444d16b4bf9f7e1a7e39408f. Linkfallback -l:libsqlite3.so.0; build/include provision root đang làm.

## Tiến độ / next actions

- Firstbuild `make -j2 build-diagnostic-v2` PASS, log /workspace/scratch/v2-first-build.log; cả6executables link với native binder +hostlibsqlite3. Chưa test V2. Ba agent cũ bị quota/session ngắt; root đã resume bằng mcu_v2_resume/local_diag_v2_resume/tester_v2_resume, ownership giữ nguyên.
- Root đã implement RemoteLocalExecute (nativeRPCtcu.diagnostic0x1301), ADAlocalcatalog/multidid/dynamiclengthmetadata/19+2CSP/suppression support, V2 build+SQLiteheaderprovision và launcher wrapper. TimerLOCAL_DISPATCH riêng từlocalRPC, không gọiTXconfirmCAN choLOCAL. Root đangrebuild2TUs sau timerfieldclarification, log v2-local-integration-build.log; sau đó chạy launcher localgoldens đểbắtintegrationbugs sớm.
- Khi ready compile, schedule dedicatedhealthytest; wall-clock expiry~5–7min có thể chạy background với periodic checkpoint, không bỏ chỉ vì lâu.
- Persist findings/cmds/status sau mỗi milestone, checkpoint commit local nếu cần; cuối đợt gộp unpublished thành1commit, publication ghi Git authority. Không push V2 khi còn FAIL hoặc gọi codecomplete như fullkernelverification.

Latest integration API detail: `make build-diagnostic-v2` vẫn dùng build/v1 dir đểtái sử dụng nativecache, thêm diagnostic-service. Launcher `python3 tools/run_diagnostic_v2.py` defaulttargetCURRENT_TCU, `--uds` repeat đểgiữdynamicdefinitions trongmộtlifetime (default22F190). ScriptV1defaultkhôngkhởitạoDiagnostic nên oldCURRENT_TCUunavailabletest vẫn hợp lệ. NewSQLheaderhelper tựverify/cacheofficial3530100, khôngsửa systempackages. Agent localđangreview boundedexistingstore/deadlineprogresshandler; agentMCUđangthêm focusedkernelIOfakes/onhosttests; testerđangviếtsuite/long420s.

## Root smoke đầu tiên — đã chạy

Build V2 đầu và rebuild LocalDispatch đều exit0. Launcher actual6process workflow9requests: localVIN/multiDID, defineF300/append/read/clear,1902FF vàreadundefinedF300→rawNRC31 đều khớp catalog; sourceCURRENT_TCU. Evidence scratch v2-root-local-smoke.{json,log}. Đây là rootself-check firstpass, trước final Diagnostic SQLbounds hardening, chưa independent V2suite. Không gọi wholeV2done.

## Current verification checkpoint — code/binaries frozen

Finalbuild log v2-final-build.log exit0 sau MCUkernel/quarantine/busfault/FCSTmin fix, localSQLprogress/bounds, ADAStop byknownrequestID +Remote lateBegin cleanup. Independenttargeted7PASS vàfullfast17PASS, noFAIL; fastreport DV2-LONG NOT_RUN vì longchạy riêng, kernelBLOCKED. Durablefast/targeted/kernel reports vàsourcehashmanifest đã lưu docs/verification/evidence/. Root localASAN+UBSANunit5groupsPASS, logv2-local-asan-run.log. MCUfocusednormal+ASANPASS vàrealUDPFCreservedguardPASS theoagentmoduleevidence.

**Long đang chạy** `/workspace/scratch/diagnostic-v2-long-report-attempt3.json`, artifactlong-artifacts-attempt3, testercell/session57536. Actual wall-clock420s, progress20s, checkpoint60.4s/270BeginIDshealthy. Không compile/relink/changeproduction khi chạy; rootchỉviết docs. ChờlongPASS trước finalclaim; sau đó chạy V1regression cùngfrozenV2binary (~34s) vàsourcehashcheck, finaldocs/onecommitpublication.

Latest long milestone:141.0s/630BeginIDs, actual120sPN2lease expiry PASS. First local/code checkpoint đãcommitted20c77b5; root đangamendcheckpoint cùngallfrozenproduction/code/reports/docs đểcreditresetkhôngmất currentwork. Long còn300s/420shorizons, chưaPASStoànDV2-LONG.

## Finding trước finalexpiry rerun

Testerread-onlyreview phát hiện TickglobalresetterminalAt của unrelated canceledacquisitions cùngPN mỗiguardrelease. MCUreview xácnhậnremovevòngglobal120; ownleasepinsanchor117 vàpurgeownleasepinsđãđúng. Release anchor phảichỉđặtkhiPENDING/ACTIVE demandvừakếtthúchoặcanhchưacó, khôngkểduplicate/firstReleaseafterexpired. Long3giữexploratory, chưafinalevidence vìtestreuseoldIDafterexpiry tráicalleruniqueIDcontract. Chờlong3finishrồifix, fastaffectedretest vàfinal420srerun sẽqueryoldentryabsent+freshID, kiểmactualsamePNunrelatedCanceled+duplicateRelease vàexpiredRelease. Rootkhôngsửabinarytronglong3.

Anchorfixsource vàrebuild đãPASS (v2-anchor-fix-build.log): removeglobalreset; Release onlyanchors actualpending/activeend hoặcunset, giữexpired/revokedcause. Long3exploratory finished420.8sexit0, báo cáođượcgiữcùngvalidation_notes (uniquecallerIDfixturecorrection +newclockbugscope). Revisedrunnerđãready final queries+freshIDs, canceledsamePN+replay20s+expiredRelease140s assertions. Root đang V1fullregression vớiV2finalbinary (session26959/reportv2-v1-regression-report.json), sauđótesterv2fastfullfinal+actual420srerun. Khôngfinalclaimtrướcđóngtestmới.

## Final run đang thực thi sau lần user nhắc tiếp tục

Agents đãkếtthúc, root chạy frozen tester-authoredrunner (khôngsửaassertions), outercommand session14347. Trướcđó V1regression finalbinary đãhoàn tất:19caseIDsPASS+5historicalPARTIAL,kernelBLOCKED; logv2-v1-regression.log/reportv2-v1-regression-report.json.

Parent runner tuần tự: fastfinalattempt4 → nếuexit0 thì longfinalattempt5 actual420s. Paths `/workspace/scratch/diagnostic-v2-fast-final-attempt4.{json,log}` và `diagnostic-v2-long-final-attempt5.{json,log}`, artifacts tươngứng `...-artifacts`. Mọicode/testhash khớp finalsource manifest trướclaunch. Khôngrelink/compile/changeproduction trongrun. Nếucreditreset/steering làm sessionregistrymất, kiểm reportprogress/log/PID `pgrep -f '^python3 tools/check_diagnostic_v2.py'` trước, **không launchduplicate longtest khi cònchạy**. Saupasscopyfinalreports, updateverification/currentstatus/sourcehashnote, amend/squashpendingWIPthành1commit atopf22c1ca rồi publishđúngbranchproject-setup (khôngmaster).

## Final handoff — current authority

Root final fast4 exit0:17PASS; final long5 exit0:actual421.0s/1PASS, correcteduniqueIDfixture +samePN/release-anchor regression đềuđạt. V1regressionfinalbinary exit0/noFAIL, historical5PARTIAL giữnguyênscope; V2supplements coverage. No active testprocesses/agents. Finalreports+sourcehashmanifest ởdocs/verification/evidence, [verification](../verification/diagnostic-v2-verification.md) thaycácRUNNINGnotes lịch sử phía trên. Kernel hostwireBLOCKED khôngphải missingimplementation.

Publication: user yêu cầuhoànthiệndiagvàcùngworkflowpush1commit. Remote trướcV2 làf22c1ca; gộp/amendchỉlocalWIPunpublishedthành1featcommit atopf22c1ca, normalpushproject-setup, verifyremoteSHA/clean. **Nếucommitchứafile này đãởremote thì publication đãxong; khôngamend/resetpublishedhistory hoặcmerge master.** Git history/remote làauthority, khôngthêmcommit chỉchépSHA self-reference.

Next: userreviewcode/draftprofile; TASK-039chạykernelhost trênUbuntu/LinuxđủAF_CAN/vcan/verifiedmaxPDU vàeventualBBBvalidation. Không cầnrerunsuites nếusourcehashkhôngđổi vàevidenceđãđủ. NếuusercóeditVSCode mới, preservevàtesttheoimpact trướcpublication.
