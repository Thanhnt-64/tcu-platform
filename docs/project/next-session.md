# Handoff — Power / Connectivity / VehicleData

Đọc [SKILL.md](../../SKILL.md), [status](status.md), [checkpoint](core-services-progress.md), [source/demo guide](../../sourceCode/core-services.md) và [verification/trace](../verification/core-services-verification.md).

User giao tiếp tục ba service sau diagnostic correction a6c1095 đã push. Main tự implement/test/direct review; không có yêu cầu agents hoặc push cho increment mới. Một business service/process, native typed binderSocket theo ADA, layout/dependencies/format đúng project convention. Submodule vẫn pin085a152 sạch.

## Có gì để review/chạy

- PowerMgr: canonical source/ignition, quality/origin,60s epoch, finite15s holds/32global/8owner, immutable120s outcomes, advisory eligibility.
- VehicleData: original CAN speed/fuel decoder, last-valid/ingress freshness, finite ingress bucket; Power typed current-read/cache confidence. CAN input là IPC fixture, chưa SocketCAN ingest.
- Connectivity: independent path readiness/two-target probes/3failures/30srecovery, bounded override/fences, selected/simulated/verified tách nhau. ScopedLinux có netlink/FIB/unbound UDPcanary/uncertain-ACK reconciliation; chỉ pinned isolated namespace, không host route write.
- C++CLI, interactive launcher và separate-process test suite. Reverse listener handshake initial→Activate→latest với explicit continuity lease. Không generic RPC, dependency runtime mới hoặc alternate version source tree.
- Units13groups/ASAN+UBSAN13groups/native9groups và existing diagnosticfast17groups PASS. Actual Linux runner exit77BLOCKED, chưa chạy privileged branch/target UbuntuBBB. Xem reports/hash/limits trong verification; không claim whole-SWE Verified.

```sh
make -j2 build-core-services
python3 tools/run_core_services.py
```

## Bước tiếp theo

1. User review source/API/business theo source guide; dùng demo `status`, `wifi-down`, `wifi-up`, `hold-test` để quan sát. Giữ fixed profile và callback semantics trong [SWE.2](../swe2/core-services-architecture.md).
2. Nếu user giao push, kiểm worktree/commit rồi publish đúng một core increment mới trên project-setup. Không amend a6c1095 hoặc merge master. Nếu resume giữa chừng, checkpoint có commands/finding/remaining, đừng dựa vào câu “PASS” để bỏ qua final checks.
3. TASK-042 cần isolated Ubuntu có NET_ADMIN/NET_RAW/SYS_ADMIN để chạy `python3 tools/check_connectivity_linux.py`. Không nới môi trường Cloud để tự nhận actual route PASS. Thêm fault/ACK/drift/restart/publish timing theo trace; runner cơ bản chưa thay full NET-SIM-1.
4. TASK-043/028: ConfigMgr runtime rồi real owner adoption, Lifecycle/supervisor và Health integration, measured resource/byte quotas; scope riêng cần được chọn cho increment sau. Không fill Config business ngầm.
5. TASK-024 giữ broader verification strategy; TASK-039 vẫn MCU kernel acceptance. Chỉ rerun checks theo impact; không tự chạy lại420s diagnostic retention khi old business/wire/hash không đổi.

Git/checkpoint giữ lịch sử; numeric defaults vẫn engineering proposal, self-review không là independent/user acceptance. Các app MQTT/NTRIP/SOME-IP và DP-015 tiếp tục deferred.
