# Diagnostic V2 — kết quả và giới hạn kiểm chứng

> Historical evidence của checkout trước user review. Kết quả này không verify corrected source; xem [verification hiện hành](ipc-correction-verification.md). Các commands cũ chỉ áp dụng mốc Git tương ứng.

Cập nhật2026-12-18. **17 nhóm test nhanh PASS và1 nhóm test dài PASS, không FAIL.** Hai lượt chạy tuần tự trên cùng source/binary đã freeze sau bản sửa tombstone. Actual kernel wire acceptance vẫn **BLOCKED** trong Cloud. Code/profile implementation đã có; đây không phải formal user acceptance, whole-system verification hoặc tuyên bố ISO/ASPICE compliance.

Test design/runner do tester_v2 và tester_v2_resume viết độc lập với coders. Root tích hợp producer fixes và thực thi hai lượt cuối sau khi agent kết thúc; không sửa assertions để pass. MCU/local Diagnostic module self-tests do coders chạy; root chạy thêm local ASAN/UBSAN và V1 regression. Review attribution này không tự biến root self-review thành independent code review.

## 1. Scope và candidate

[SWE.1 local Diagnostic](../swe1/diagnostic-requirements.md), [catalog](../swe1/diagnostic-data-catalog.md), [MCU ICD](../swe1/mcu-interface-contract.md), [network](../swe1/mcu-network-profile.md), [transport](../swe1/mcu-transport-profile.md), [V2 design](../swe3/diagnostic-v2-design.md) và [allocation map](diagnostic-v2-trace.md). Git input là published V1f22c1ca; [source hash manifest](evidence/diagnostic-v2-source-hashes.json) định danh code/runner cuối. Publication SHA xem Git history/remote, không điền self-referential SHA trong tài liệu.

Cloud Linux x86_64, GCC14.2, quota2CPU; native binderSocket pin085a1526794403d66db5eba5a31c753cc67534bb không đổi. Runtime dùng pinned downstream dispatch-v2. Host libsqlite3.53.1, official header pin trong build cache. Mỗi service/Driver/ECU fixture là process riêng; local path đi Diagnostic thật, external test dùng actual CAN SF/FF/CF/FC trên SIMCAN frame bus. Không thay ECU output bằng fake result trong ADA/Remote/MCU.

## 2. Các lượt thực thi cuối

```sh
make -j2 build-diagnostic-v2
python3 tools/check_diagnostic_v2.py --build-dir build/v1 --driver build/v1/binder/driver --simulator sourceCode/simulators/ecu_simulator.py --report /workspace/scratch/diagnostic-v2-fast-final-attempt4.json --keep-artifacts /workspace/scratch/diagnostic-v2-fast-final-attempt4-artifacts --fail-fast
python3 tools/check_diagnostic_v2.py --build-dir build/v1 --driver build/v1/binder/driver --simulator sourceCode/simulators/ecu_simulator.py --only DV2-LONG --long --report /workspace/scratch/diagnostic-v2-long-final-attempt5.json --keep-artifacts /workspace/scratch/diagnostic-v2-long-final-attempt5-artifacts --fail-fast
```

Cả hai exit0. [Fast report](evidence/diagnostic-v2-fast.json) giữ17 PASS, LONG NOT_RUN vì được chạy riêng; [long report](evidence/diagnostic-v2-long.json) giữLONG PASS và các case bị lọc NOT_RUN. Không gọi filtered cases là PASS; union evidence trên cùng frozen code bao phủ18 nhóm đã chọn. Report cập nhật atomic trong khi chạy; keys/tokens chỉ ở fixture environment, không có trong Git reports.

| Case | Kết quả / observation thực tế |
|---|---|
| DV2-LOCAL-22 |PASS — VIN/static/mixed/duplicate/unknown/dynamic-undefined đúng bytes/source, không CAN/PN |
| DV2-DYNAMIC |PASS — define/append/read/clear, range/size/tuple/capacity/atomic rollback và response-size bound |
| DV2-SUPPRESS |PASS — physical SPRMIB và functional negative suppression, không fake positive PDU, unsupported/format rules |
| DV2-QUALITY |PASS — provider NOT_READY, live CAS và snapshot đã capture không đổi theo live values |
| DV2-DTC |PASS — status masks, stored captures, immutable keys, atomic fixture revision, commit failure giữ bản cũ, durable restart/dynamic RAM reset |
| DV2-CORRUPT |PASS — store lỗi không reseed âm thầm, malformed request precedence, explicit authorized recovery |
| DV2-REPLAY |PASS — Python native44 byte codec +HMAC độc lập: cùng nonce/cùng endpoint/native requestID mới bị reject; tamper và wrong authority không có action thêm |
| DV2-RETENTION |PASS — pending Read không chặn query/cancel, whole raw calls1.93/1.52 ms; terminal/cause immutable, actual retention5 s |
| DV2-QUOTA-COUNT |PASS — actual32 PDUs/64 bytes, whole next PDU rejected, terminal reserved, no overwrite |
| DV2-QUOTA-BYTES |PASS — actual17 PDUs/65536 bytes, next whole PDU rejected và dữ liệu cũ còn nguyên |
| DV2-QUOTA-DESCRIPTORS |PASS — actual32 PDUs/65536 bytes/287 DATA descriptors với independently decoded records và reserved terminal |
| DV2-NET-CAPACITY |PASS —64leases/65th rejection, release về0;1024network-ID tombstones/1025th rejection/replay không tăng count |
| DV2-GUARD |PASS — reuse sớm bị từ chối, quiet200 ms cho reuse, actual continuous late SFs gây quarantine sau2 s |
| DV2-DISCONNECT |PASS — actual peer-loss grace5 s rồi cancellation; independent250 ms transfer lifetime |
| DV2-ADA-SHUTDOWN |PASS — long RX/22CF trước context reply, ADA exit0/31.66 ms, pending caller disconnect, MCU active/leases0 |
| DV2-TX-SHUTDOWN |PASS — outgoing64 byte FF, peer không FC, pending Begin ngắt; MCU exit0/15.45 ms, không false Begin success |
| DV2-SHUTDOWN |PASS trong selected scenario — active long RX/11CF, MCU exit0/7.4 ms, pending Read ngắt; chưa universal5 s proof |
| DV2-LONG |PASS — actual421.0 s,120 s expiry,1024Begin IDs/1025reject/no extra TX replay,300 s eviction và related/unrelated release anchor regressions |
| KERNEL-CAN |BLOCKED — AF_CAN protocol1/6 errno97, không vcan0/vcan1/module allocation evidence; không kernel protocol execution trong Cloud |

## 3. Ý nghĩa quota và thời gian

512 DATA descriptors không thể exhaust trước lower quotas: với B<=65536,N<=32, `D<=32+floor((65536-32)/256)=287`. Fixture thực tế đạt maximum reachable bằng31 PDUs×2049+1 PDU×2017=65536 bytes và287descriptors. Không bịa512-fill. Transport error đầu tiên hiện terminal transfer, nên không có đường để fill33nonterminal error events; tests kiểm error/terminal reservation của state machine đã chọn.

LONG dùng monotonic wall-clock thật, không clock injection/sleep giả. Main lease được renew bằng ID mới để giữ traffic; một leasePN2 riêng không renew hết hạn120 s. Có1024Begin/Close trước300 s để kiểm capacity; duplicate retained Begin không resend. Sau tombstone expiry query old ID phải absent, tạo action mới bằng **fresh unique ID**, không reuse IDs trái caller contract.

Regressions cho bản sửa retention: canceled acquisitionPN1 đã từng được grant vẫn expire300 s dù duplicate Release sau20 s và1024transfers khác cùngPN1; related final transfer hold được tính riêng; leasePN2 expiry120 s rồi firstRelease140 s vẫn evict420 s, không bị kéo tới440 s. Old token không sống lại, fresh acquisition có token mới.

## 4. Unit/sanitizer và regression bổ sung

- Diagnostic business unit:5groups PASS với C++17/Werror; root build/run AddressSanitizer+UndefinedBehaviorSanitizer, leak/error halting PASS. Gồm golden parser/suppression/bounds, durable restart/RAM reset, real reader-writer coherent views, commit rollback, corrupt/oversized store/recovery và capacity/zero encoding. Log `/workspace/scratch/v2-local-asan-run.log`; commands ở [module](../../sourceCode/services/diagnostic/README.md).
- Kernel adapter injected boundary: normal +ASAN/UBSAN PASS theo [MCU module evidence](../../sourceCode/services/mcu/README.md); capability/readback/arm rollback, exact echo, complete/oversize/bus-off, cancel/blocked close/quarantine. Đây không phải actual kernel proof.
- SIMCAN reserved STmin guard: real UDP peer test PASS, reject80/F0/FA/FF trước CF, accept05/F1; không silent fallback0us.
- Frozen V1 runner thực thi trên final V2 producers, exit0/noFAIL:19 caseIDs PASS,5historicalPARTIAL đúng phạm vi runner cũ. [Regression report](evidence/diagnostic-v2-v1-regression.json), log `/workspace/scratch/v2-v1-regression.log`. V2 cung cấp evidence bổ sung cho những phần thiếu, không sửa ngược kết quả V1.
- Structural links/requirement IDs/PlantUML envelopes, Python syntax và diff whitespace được kiểm riêng; không thay runtime hoặc diagram-render acceptance.

## 5. Kernel host entrypoint và giới hạn acceptance

```sh
python3 tools/check_mcu_kernel_v2.py --report build/mcu-v2/kernel-host-report.json
```

Cloud command đã exit77/BLOCKED; [kernel report](evidence/diagnostic-v2-kernel-host.json). C++ actual-host test đã compile, nhưng không thực thi protocol vì capability không đạt. Trên host Linux có existing UP vcan0/vcan1 và verified CAN_ISOTP allocation bound, runner dùng real kernel adapter +kernel ECU simulator/monitor để kiểm physical VIN,4095RX, functional3 ECUs/2 buses, frame counts/FC/quiet/oversize. Runner không tự modprobe, sửa links hoặc cấp quyền host.

Host transport tests này vẫn có selected scenario scope, chưa full platform/BBB/system acceptance. Production timing trên real CAN/radio, every callback/kernel interleaving, full standard editions/conformance và complete threat assessment chưa được suy từ suite. Task kernel host acceptance tiếp tục BLOCKED trong Cloud; implementation không bị gọi nhầm là chưa code.

## 6. Lịch sử finding và correction

[Targeted first7](evidence/diagnostic-v2-targeted.json) pass trước retention-anchor fix; local/RPC sources tương ứng không đổi. [Exploratory long3](evidence/diagnostic-v2-long-exploratory.json) chạy420.8 s và có observations nhưng không dùng làm final acceptance: fixture cuối reuse ID sau expiry trái unique-ID caller contract; final script chuyển query-eviction +fresh IDs.

Trong review cùng long run, tester phát hiện Tick reset terminalAt của mọi canceled acquisition cùng network mỗi lần unrelated guard release. MCU sửa bỏ global reset, giữ per-lease pins, chỉ anchor Release khi pending/active demand vừa kết thúc hoặc chưa có timestamp; expired/revoked/duplicate Release giữ original anchor/cause. Final fast4 +long5 chạy lại sau fix, bổ sung same-PN traffic/replayedRelease/firstRelease-after-expiry cases và đềuPASS. Không nới expiry/window/assertions để che lỗi.

Các agents từng bị quota/session ngắt; [checkpoint](../project/diagnostic-v2-progress.md) giữ commands/source ownership, localWIP và next actions. Git chỉ publication một commit mới, không rewrite V1f22c1ca hoặc merge master. Raw process logs/CAN traces nằm ở workspace scratch hiện tại; durable sanitized reports/source hashes và finding summary được giữ trong Git.
