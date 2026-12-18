# Diagnostic V1 — verification plan và evidence

> Historical evidence của checkout trước user review. Kết quả này không verify corrected source; xem [verification hiện hành](ipc-correction-verification.md). Các commands cũ chỉ áp dụng mốc Git tương ứng.

Ngày cập nhật: 2026-12-18 UTC. Owner: v1_tester / v1_final_tester, độc lập với các agent triển khai MCU/RemoteDiag/ADA; root điều phối và sửa production.

**Kết quả hiện tại:** full suite lần 10 exit 0, 18 nhóm PASS (19 case IDs vì DV1-15/16 chạy chung), 5 case PARTIAL; không có FAIL hoặc NOT_RUN trong lần này. Kernel CAN integration vẫn **BLOCKED**. Đây là evidence cho engineering profile `SIMCAN-USERSPACE-V1`, không phải kết luận hoàn thành toàn bộ SWE.1 hay system acceptance.

## 1. Nguồn và phạm vi

- [ADA SRS](../swe1/ada-requirements.md), [RemoteDiag SRS](../swe1/remote-diagnostic-requirements.md).
- [MCU SRS](../swe1/mcu-requirements.md), [MCU ICD](../swe1/mcu-interface-contract.md), [network profile](../swe1/mcu-network-profile.md), [transport profile](../swe1/mcu-transport-profile.md).
- [MCU verification gốc](mcu-verification.md), [profile JSON](../swe1/examples/mcu-sim-1.json), [record/CAN vectors](../swe1/examples/mcu-api-vectors.json).
- [Deferred decisions](../proposals/diagnostic/open-points.md): test cần profile cụ thể cho queue, operation/session, functional completion, pending/timer và result schema. Không coi default từ test fixture là user acceptance hoặc whole-system baseline.

Runner kiểm tra các process độc lập gồm Driver, ADA, RemoteDiag, MCU và ECU simulator, cùng tester/client fixture. Test không thay ECU output bằng response trực tiếp bên trong ADA/RemoteDiag/MCU. Assertions dùng actual raw response/source, MCU record bytes, frame/TX counters và monotonic timings.

## 2. Capability thực tế của Cloud

Read-only probe lúc 2026-12-17 16:09 UTC:

| Thành phần | Observation |
|---|---|
| Kernel/architecture | Linux6.18.64, x86_64, glibc2.41 |
| CapEff, CapBnd | Cả hai0 |
| AF_CAN/CAN_RAW socket | errno97, Address family not supported by protocol |
| AF_CAN/CAN_ISOTP socket | errno97, Address family not supported by protocol |
| SocketCAN/vcan kernel integration | **BLOCKED** trong environment này |

Nếu V1 dùng profile riêng cho userspace CAN frame bus, evidence được ghi đúng tên profile đó. SF/FF/CF/FC thực sự đi qua frame transport vẫn có thể kiểm chứng userspace state machine. Nó không thay kết quả cho CAN_ISOTP/kernel buffer, actual vcan counters, kernel option/TX confirmation hoặc SWE-MTR-005/009/019. Không được báo MCU-SIM-1 kernel profile READY nhờ fallback im lặng.

## 3. Integration cases dự kiến

Bảng dưới giữ mục tiêu đầy đủ của từng case. Kết quả thực thi và giới hạn assertion nằm ở phần 5; một scenario PASS chỉ chứng minh các assertion đã chạy, không tự chứng minh mọi biến thể được mô tả trong bảng.

| ID | Tình huống và observation cần kiểm tra | Truy vết chính |
|---|---|---|
| DV1-01 | Tester gửi physical0x22 tới ECU_A: ADA resolve route, MCU READY lease, actual CAN request/response, final positive có đúng source/raw bytes | SWE-ADA-001..004/008/011, SWE-RD-002..005, MC-01/02 |
| DV1-02 | Chạy profile được chọn cho0x19 và ECUReset0x11 simulator; đúng positive/NRC theo ECU fixture;0x11 không reset service TCU/MCU hoặc PN | ADA operation profile, MC-11, MN-17 |
| DV1-03 | Wrong request length/SID/DID/addressing/unknown target hoặc denied caller: từ chối trước main TX; giữ platform error khác ECU NRC | SWE-ADA-002/003, SWE-RD-001, MC-02 |
| DV1-04 | Inject wrong response SID/echo DID/length/source: ADA trả INVALID_RESPONSE, giữ raw bytes hợp lệ trong bounded result | SWE-ADA-008/011, VRD-04 |
| DV1-05 | ECU gửi valid final NRC31: trả ECU_NEGATIVE_RESPONSE và nguyên raw PDU, không đổi thành transport failure | SWE-ADA-009, SWE-RD-014/016 |
| DV1-06 | ECU gửi NRC78 rồi final positive: ADA tiếp tục existing receive context, counter main TX vẫn1; profile P2/P2* đúng mốc, không lặp request | SWE-ADA-009/010, SWE-RD-006/014/017, DP-009 |
| DV1-07 | PN start fail rồi thành công theo selected retry policy; permanent fail trả NETWORK_PREPARATION_FAILED, main TX0, không leak lease/acquire demand | SWE-ADA-006, MN-02/03/05/06/07 |
| DV1-08 | Extended-session preparation thất bại do NRC/invalid/timeout: main request chưa gửi; giữ lỗi bước session, release bounded resources | SWE-ADA-007, DP-002/006 |
| DV1-09 | Functional operation dùng completion policy cụ thể: positive đầu tiên hoặc collect-window được chọn; bảo toàn source nhiều ECU/bus; không mặc định all-or-fail | SWE-ADA-012, VRD-03/04, MC-06 |
| DV1-10 | ECU complete PDU4095bytes: SF/FF/CF/FC trace hợp lệ; MCU API16records, offsets0..3840, cuối255bytes; Remote ghép exact4095 không duplicate/truncate | SWE-RD-009..011, MC-07/08/09 |
| DV1-11 | Sau complete-PDU transport, trì hoãn MCU API sau2DATA chunks: Remote trả512verified bytes+expected4095+timeout/incomplete; không validate prefix như full PDU | SWE-RD-012/013, VRD-09, DP-014 |
| DV1-12 | Drop CF/FC trước complete ISO-TP PDU: MCU báo transport error, không tạo API prefix giả; phân biệt với DV1-11 | SWE-RD-013, MC-09, V-MTR timeout/sequence cases |
| DV1-13 | Corrupt API major/boot/handle/sequence/source/offset/total/end flags: Remote rejects integrity error; không ghi sai buffer hoặc false complete response | SWE-RD-009/020, VRD-07, MC-09 |
| DV1-14 | No ECU response, caller/assembly deadline và nested MCU wait: bounded return, timeout không auto-retry; Read/Close budgets giữ khác outer timer | SWE-ADA-010, SWE-RD-006..008/017/018, MC-03/04 |
| DV1-15 | Begin same owner/id/content trả same handle/replayed, TX không tăng; đổi content dưới cùng id trả ID_CONFLICT; lost reply query/reconcile không reissue | MC-05, SWE-RD-017 |
| DV1-16 | Read old retained cursor byte-identical; ACK future/unread bị reject; duplicate ACK safe; ACKed read CURSOR_EXPIRED; full-PDU credit chỉ free khi toàn PDU ACK | MC-07/08, SWE-RD-011 |
| DV1-17 | Cancel/Close repeated: first terminal cause/time bất biến, retention không kéo dài; close handle invalid; late frames guard/quarantine ngăn context reuse sai | MC-10, DP-007 |
| DV1-18 | MCU restart: boot UUID đổi, old tokens/handles/cursors bị STALE_GENERATION; không ghép old/new bytes hoặc tự replay UDS | SWE-RD-020/024, MC-10, MN-14 |
| DV1-19 | Wrong role/principal/delegation/owner, tampered auth và replay: rejected trước mutation/TX; token/key không xuất hiện trong log/evidence | MCU ICD roles, MC-11, MN-16 |
| DV1-20 | ADA burst/queue saturation: finite admissions, QUEUE_FULL rõ ràng theo selected profile, sequential execution, không thêm public progress API | SWE-ADA-005, DP-001/003 |
| DV1-21 | Lease shared holds/release/expiry/renew idempotency và deadline ngay trước readiness: no zombie lease/late admission, no implicit extension | MN-05/06/08/09/10/11/12 |
| DV1-22 | Fault/capacity boundaries: whole-PDU reserve,32PDU/64KiB/512descriptor/32events +reserved terminal,1024cache and64lease admission; reject rõ, no overwrite/leak | MC-07/12, MN-04/18 |
| DV1-23 | Maintenance exact functional3E80 only, authorized ADA, configured group/lease/rate; không tạo main transfer hoặc auto periodic traffic | MCU SendMaintenance, DP-004 |
| DV1-24 | Graceful signal shutdown/restart và disconnect trong Read: waiting calls unblock/bounded, targets/callbacks drained, no fake completion | MC-03/10, process ownership |

## 4. Assertion và fault-fixture requirements

Record decoder trong tester phải độc lập với serializer production: decode64bytes bằng explicit big-endian offsets, UUID raw16bytes và exact64+data_len. Pattern4095 đối chiếu bytes do fixture định nghĩa, không chỉ so length. Distinguish complete PDU subset, API prefix và no-PDU transport failure.

Counters cần tách main UDS TX, preparation/session TX và maintenance TX. Counter tổng packet không đủ chứng minh main request không bị retransmit. Fault injection chỉ dùng authenticated TEST_ADMIN và cấu hình khi inactive theo contract; không lạm dụng production API hoặc role string caller tự khai. Fault cần có bounds và deterministic seed/profile.

Timing assertions dùng CLOCK_MONOTONIC và absolute deadline. Healthy scheduling tolerance không tự nới ceiling đã chọn. Case chưa chạy stall/time-bound không được suy từ healthy request pass. Test duration cho lease120s, retention5s/tombstone300s hoặc soak10min cần ghi rõ đã thực thi hay chỉ unit-test với injected clock; không giả elapsed wall time.

## 5. Kết quả integration đã thực thi

Runner: [check_diagnostic_v1.py](https://github.com/Thanhnt-64/tcu-platform/blob/f22c1ca/tools/check_diagnostic_v1.py). Candidate là working tree sau MCU destructor hardening; input Git gồm published d8f17b2 và ADA draft local chưa publish, các WIP được gộp trước bàn giao. Tester không commit hoặc push. [Source hash manifest](evidence/diagnostic-v1-source-hashes.json) định danh source cuối; publication SHA do Git history/remote xác định. Không dùng WIP SHA thay final evidence hoặc user review.

Native binderSocket pin: `085a1526794403d66db5eba5a31c753cc67534bb`, source/gitlink không bị tester sửa. Build sử dụng downstream adapter cho bounded concurrent dispatch, bounded resolve và TCP_NODELAY; đây là thay đổi integration do root quản lý. GCC 14.2, binary `build/v1/{mcu-service,remotediag-service,ada-service,v1-client}` và `build/v1/binder/driver`.

Profile **SIMCAN-USERSPACE-V1** dùng frame bus UDP giữa MCU và ECU simulator process riêng. CAN SF/FF/CF/FC thực sự đi qua transport; API chunk/record không thay cho CAN frame. Main request, preparation và maintenance được đếm riêng trên trace. Keys chỉ ở environment của fixture processes; report/log không chứa auth keys hoặc network tokens.

Lệnh full suite đã chạy, exit **0**:

```bash
python3 tools/check_diagnostic_v1.py \
  --build-dir build/v1 \
  --driver build/v1/binder/driver \
  --simulator sourceCode/simulators/ecu_simulator.py \
  --report /workspace/scratch/diagnostic-v1-final-report-attempt10.json \
  --keep-artifacts /workspace/scratch/diagnostic-v1-final-artifacts-attempt10 \
  --fail-fast
```

Monotonic start `3130211027834`, end `3163029488590` ns; tổng thời gian 32,818 s. Sanitized report được lưu tại [full report](evidence/diagnostic-v1-full.json); per-process logs và CAN frame trace nằm trong artifacts directory. Các đường dẫn scratch thuộc Cloud environment hiện tại, không phải artifact hosting lâu dài. Phần kết quả và giới hạn ở tài liệu này được lưu trong Git.

| Case | Kết quả | Assertion thực tế / giới hạn |
|---|---|---|
| DV1-01 | PASS | VIN đúng 20 bytes, ECU_A source, đúng một main request; không còn usable lease sau kết quả |
| DV1-02 | PASS | `0x19` subfunction `01/02/03` có positive SID/subfunction đúng; `0x11` là response-only simulator. Không tuyên bố kiểm chứng toàn bộ DTC storage business |
| DV1-03 | PASS | Malformed/unknown/unsupported requests bị từ chối trước diagnostic CAN SF; CURRENT_TCU `22F190` trả BACKEND_UNAVAILABLE, không phát CAN hoặc fake local success |
| DV1-04 | PASS | Wrong DID bị ADA từ chối, raw response được giữ. Các corruption SID/length/source khác chưa chạy trong scenario này |
| DV1-05 | PASS | Valid NRC `0x31` giữ nguyên raw PDU và được phân biệt với platform/transport failure |
| DV1-06 | PASS | NRC `0x78` rồi final positive trên cùng context; main TX vẫn bằng 1 |
| DV1-07 | PASS | PN failure một lần rồi thành công có đúng 2 start attempts; permanent failure kết thúc trước main TX, không leak lease |
| DV1-08 | PASS | Extended-session NRC ngăn main request; giữ raw session NRC. Các session timeout/invalid variants chưa chạy |
| DV1-09 | PASS | Functional VIN dùng FIRST_POSITIVE; functional DTC collect-window giữ nguồn ECU_A/B/C trên hai bus |
| DV1-10 | PASS | Actual FF/CF/FC, exact 4095 bytes byte-for-byte, main request chỉ một lần; có 1 actual functional `3E80` tới CAN ID `7DF` khi extended session đang dùng |
| DV1-11 | PASS | Complete-PDU transport rồi chặn API sau 2 chunks: đúng 512 verified bytes / expected 4095 / timeout; prefix không bị coi là complete UDS PDU |
| DV1-12 | PASS | Drop CF không tạo complete PDU hoặc API prefix giả |
| DV1-13 | PASS | Inject record integrity fault bị reject trước positive result; chưa bao phủ mọi field corruption |
| DV1-14 | PASS | ECU im lặng: bounded timeout, main request phát đúng một lần |
| DV1-15/16 | PASS | Begin cùng ID/content trả cùng handle/replayed, TX không tăng; content conflict; immutable cursor replay; future ACK reject; duplicate ACK safe; ACKed read expired; Close idempotent |
| DV1-17 | PARTIAL | Pending Read không chặn query/control: whole-CLI query 11,0 ms, cancel 8,9 ms. Chưa đo strict MCU-method ceiling 100 ms hoặc đủ retention/guard/terminal-timestamp invariance |
| DV1-18 | PASS | MCU restart đổi boot UUID; token/expected boot cũ bị STALE_GENERATION; old lease không sống lại |
| DV1-19 | PARTIAL | Wrong role/HMAC key/network owner và expired admission bị reject trước side effect. Wire replay chưa chạy |
| DV1-20 | PASS | 12 calls đồng thời; QUEUE_FULL = 3, peak waiting queue = 8, active execution không vượt 1 |
| DV1-21 | PARTIAL | Acquire same token/one demand, content conflict và Renew idempotency. Chưa chờ expiry 120 s / tombstone 300 s hoặc mọi boundary ngay trước readiness |
| DV1-22 | PARTIAL | 64 leases được cấp, lease 65 bị reject, release xong live leases bằng 0. Cache exhaustion được chạy riêng bên dưới; PDU/byte/descriptor/event ceilings chưa exhaust |
| DV1-23 | PASS | Trusted ADA phát đúng functional `3E80`, không tạo main transfer; wrong role/payload và rate-limit call bị reject |
| DV1-24 | PARTIAL | SIGTERM MCU trong active long RX sau 9 CF, pending Read kết thúc bằng transport disconnect, MCU stop 7,3 ms; cả ba service dừng trong allowance 6 s. Strict bổ sung lần 11 chứng minh MCU exit 0 sau 8 CF / stop 3,4 ms; chưa chứng minh universal product bound 5 s hoặc mọi interleaving |
| KERNEL-CAN | BLOCKED | AF_CAN errno 97; không suy kernel SocketCAN/CAN_ISOTP PASS từ userspace transport |

### Network ID cache boundary chạy riêng

Lệnh sau đã chạy exit **0** với stack riêng. Không bật option này trong full suite, vì cache cố ý giữ đầy tới MCU restart:

```bash
python3 tools/check_diagnostic_v1.py --build-dir build/v1 \
  --driver build/v1/binder/driver --simulator sourceCode/simulators/ecu_simulator.py \
  --report /workspace/scratch/diagnostic-v1-capacity-attempt4.json \
  --keep-artifacts /workspace/scratch/diagnostic-v1-capacity-attempt4 \
  --only DV1-22 --exhaust-id-cache --fail-fast
```

Sanitized report: [capacity report](evidence/diagnostic-v1-capacity.json). Đã thực thi: 64 leases / từ chối lease 65 / post-release zero; giữ đúng 1024 network-ID cancellation tombstones; ID mới thứ 1025 trả RESOURCE_EXHAUSTED; replay ID đã giữ vẫn thành công, count không tăng, không tạo live lease. DV1-22 giữ PARTIAL vì chưa exhaust PDU/byte/descriptor/event limits hoặc chờ cache eviction 300 s.

### Local target không giả thành external success

Isolated DV1-03 lần 8 đã chạy exit **0**: local `22F190` trả BACKEND_UNAVAILABLE và không phát diagnostic CAN SF. Report `/workspace/scratch/diagnostic-v1-local-report-attempt8.json`, artifacts `/workspace/scratch/diagnostic-v1-local-artifacts-attempt8`; sanitized [local report](evidence/diagnostic-v1-local.json). Assertion này cũng có trong full run lần 10 hiện tại.

### Shutdown trong long receive và destructor path

Root self-review phát hiện lifetime hazard: transport callback giữ raw `this` trong khi member state có thể bị destroy trước transport reader. Root sửa MCU destructor để Stop rồi reset/join transport trước khi các members phía sau được destroy. Tester không sửa production.

Full run lần 10 đã chạy SIGTERM MCU trong active long RX sau 9 CF, pending Read bị ngắt, không có fake DATA/positive completion; MCU stop 7,3 ms. Sau full run chỉ tăng assertion yêu cầu **MCU exit 0**, để phân biệt graceful destruction với default SIGTERM termination; không đổi production hoặc luồng test. Isolated DV1-24 lần 11 exit **0**: sau 8 actual CF, pending Read đang chờ, MCU stop 3,4 ms, process exit 0, Read nhận transport disconnect; cả ba service dừng sạch. Report `/workspace/scratch/diagnostic-v1-shutdown-report-attempt11.json`, artifacts `/workspace/scratch/diagnostic-v1-shutdown-artifacts-attempt11`; sanitized [shutdown report](evidence/diagnostic-v1-shutdown.json).

DV1-24 vẫn PARTIAL: đây là một active-RX interleaving thực tế, chưa phải memory-sanitizer/soak proof, mọi callback interleaving, mọi disconnect condition hoặc universal shutdown bound 5 s. Full report giữ nguyên execution lần 10; strict exit-0 assertion có evidence bổ sung lần 11, không coi filtered run là full rerun.

### Oracle và giới hạn còn lại

`python3 tools/check_diagnostic_v1.py --check-record-vectors` đã PASS fixture VIN 20 bytes, pattern 4095 bytes và malformed header/type/flags/code/truncation checks. Decoder dùng explicit big-endian layout độc lập với production serializer. Đây là fixture/oracle evidence, không thay integration. `python3 -m py_compile tools/check_diagnostic_v1.py` cũng thành công.

PASS trong bảng chỉ áp dụng scenario đã nêu, không phải mọi biến thể của case plan ở phần 3. Các PARTIAL/BLOCKED cần tiếp tục ở increment sau. Local Diagnostic service cho CURRENT_TCU chưa được kết nối trong increment ba service này; không suy local UDS functionality từ external ECU simulator. HMAC fixture kiểm tra một số channel/role/ownership failures, không phải production key-management hoặc security assessment đầy đủ. Không tuyên bố ISO/ASPICE compliance.

## 6. Lịch sử lỗi và cách đóng

Giữ lại lỗi đã gặp để truy vết; không xóa failed run vì rerun đã pass.

| Observation | Xử lý và evidence sau sửa |
|---|---|
| Lần đầu DV1-01..09 PASS, DV1-10 FAIL `API_DEADLINE_EXCEEDED` sau khoảng 1618 ms | MCU đang đổi normal bounded no-data Read expiry thành API deadline. Root sửa: trả NO_DATA nếu absolute API deadline chưa thực sự hết. `/workspace/scratch/diagnostic-v1-report.json`, stdout `diagnostic-v1-run.log`; lần đầu không giữ per-process artifacts |
| Sau sửa NO_DATA, long request vẫn timeout sớm khoảng 2 s dù window 5 s còn thời gian | Timing logs xác nhận MCU queued NO_DATA reply lúc `02:52:26.535`, Remote RPC timer hết `26.553`, reply đến `26.554`; outer window còn 2930 ms. Root thêm downstream TCP_NODELAY và Read RPC reserve 40 ms gồm resolution/delivery; max wait 1000 ms và outer deadline giữ nguyên. Evidence `/workspace/scratch/diagnostic-v1-long-attempt3`; current full DV1-10/11 PASS |
| Standalone maintenance test ban đầu gửi API deadline 500 ms trái ICD tối đa 100 ms | Tester sửa fixture về 100 ms, giữ assertion role/payload/rate. Root cũng sửa total maintenance deadline của ADA. Rerun standalone PASS: `/workspace/scratch/diagnostic-v1-maintenance-attempt3.json`; full DV1-10 chứng minh actual periodic `3E80` |
| Long attempt 4 hết 5 s khi root đồng thời build hai native regression suites | Actual 585 CF tới đủ, nhưng FF→last CF mất 4915,8 ms; median CF gap 5,264 ms, 49 gaps trên 20 ms, max 46,62 ms. Root xác nhận CPU contention trên quota 2 CPU: lỗi điều phối reference-load test. Giữ stressed-load failure ở `/workspace/scratch/diagnostic-v1-long-attempt4`; isolated attempt 5 và full attempts 7/10 PASS với cùng STmin 5 ms / receive window 5 s. Không tăng timer hoặc nới assertion |
| Full run đầu sau TCP_NODELAY fail exact retry-count ở DV1-07 | Fixture inject network-start failure khi PN còn READY/STOPPING từ case trước; Acquire hủy STOPPING nên không cần start mới. Tester thêm precondition chờ OFF trước injection; expected counts giữ nguyên. Isolated `/workspace/scratch/diagnostic-v1-network-attempt6.json` và full attempts 7/10 PASS |
| Cache attempt khởi chạy đúng lúc root linker thay binary bị HARNESS EACCES | Không functional case nào chạy trong attempt đó; chờ build ready rồi chạy cache attempt 4 thành công. Không quy thành product regression |

Runner hỗ trợ `--only CASE_ID` lặp hoặc phân cách bằng dấu phẩy; report ghi rõ NOT_RUN cho case bị filter hoặc dừng sau lỗi. Mỗi lần dùng `--keep-artifacts` cần thư mục mới. Final full run được chạy ở healthy reference load; giữ riêng stress/timeout evidence, không suy bounded behavior dưới mọi tải.

## 7. Kiểm tra bổ sung của root — self-check, không thay test độc lập

Ngày2026-12-18, các auxiliary checks dưới đây chạy sau full7 và trước MCU destructor-only hardening. Native/legacy/validator source không đổi qua hardening; MCU production cuối được full10 và shutdown11 retest: native downstream v2 `transport_test`, `rpc_test`, `driver_test` exit0; `make test-v1-rpc` PASS trusted caller/reply và wrong-key rejection. `make check-config-declarations check-remotediag-declarations check-ada-declarations test-ada` exit0; `make test-remotediag` PASS real typed RPC/callback/SIGTERM. Validator unit `uds_validation_test.cpp` build C++17/warnings-as-errors và PASS positive/negative/pending/invalid vectors. Đây là regression/scope evidence, chưa full framework suite hoặc toàn product requirements.

[Launcher](https://github.com/Thanhnt-64/tcu-platform/blob/f22c1ca/tools/run_diagnostic_v1.py) smoke: VIN OK/1response, functional1901FF GROUP_ALL OK/3responses, long22F1A0 OK/1response4095bytes, CURRENT_TCU BACKEND_UNAVAILABLE/zeroresponses. Mỗi lượt tự khởi động/dừng đủ5process, keys chỉ env. Logs scratch `v1-native-v2-execution.log`, `v1-legacy-regression.log`, `v1-final-auxiliary.log`, `v1-demo-*.{json,log}` không phải permanent artifact hosting; summary + source digest được giữ ở Git. Structural checker và whitespace validation là kiểm tra tài liệu/source, không thêm runtime/conformance coverage.
