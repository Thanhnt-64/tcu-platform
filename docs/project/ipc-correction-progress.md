# Diagnostic IPC correction — resume checkpoint

Status: IMPLEMENTATION/VERIFICATION COMPLETE trong selected engineering profile; chờ user review. Correction lưu một commit local trên `project-setup`, chưa push. Base published7174bc1 giữ nguyên. Commit chứa file này định danh corrected source; không dùng WIP SHA làm publication revision.

## User yêu cầu và kết quả

- MCU không còn nén nhiều statements/blocks trên một dòng. Root `.clang-format` và clang-format18.1.8 áp64owned C++files; không format submodule/vendor.
- MCU/Diagnostic có business Interface, typed native Proxy/Stub và `.cpp` implementation theo mẫu ADA. Remote/ADA cùng pattern. Public DTO ở từng flat `interface/Types.h`; consumers chỉ link public binding, không peer manager.
- Một implementation hiện hành mỗi service, một đường build/run/test. Đã xóa các IADAV1/ADAV1Mgr/IRemoteDiagV1/RemoteDiagV1 và oldlive runners. Stable profile/case labels V1/DV1/DV2 giữ để trace, không chọn parallel code.
- Xóa `sourceCode/common/v1` generic Runtime/Call/Invoke và vendored nlohmann. Không có JSON DOM hoặc alternate RPC core trong production. SQLite/downloader cũng gỡ; Diagnostic giữ durability bằng bounded binary atomic snapshot.
- `support/` chỉ primitive codec, clock/UUID/hex/digest và authenticated payload helpers. Process/Binder/registry/framing/routing/correlation/executor vẫn native binderSocket. Existing OpenSSL/Asio công khai trong [inventory](../../sourceCode/DEPENDENCIES.md), không thêm runtime library mới.
- `SKILL.md`/AGENTS yêu cầu main trực tiếp review. `Hook.md`, quality.mk và executable precommit có wiring thật; repo-local hook được cài bằng make install-hooks khi chốt. Không sửa global Git/Codex settings.

## Source và tài liệu hiện hành

- [Build/run/source map](../../sourceCode/diagnostic.md), [typed native design](../swe3/diagnostic-design.md), [PlantUML](../swe3/diagrams/diagnostic-native-binding.puml).
- [Independent verification](../verification/ipc-correction-verification.md), [main direct/self-review](../verification/ipc-correction-main-review.md), [requirement/code/test map](../verification/ipc-correction-trace.md).
- Native submodule pin085a152 sạch. `tools/prepare_binder.py` áp downstream additive deadline/context/dispatch/Stop APIs lên ignored build copy; marker theo pin+adapter hash. Upstream defaults vẫn serialized/two workers; diagnostic profile chọn16/concurrent với business admission riêng.
- Canonical build `make -j2 build-diagnostic`, output `build/diagnostic/bin/`. Unit entrypoint `make test-diagnostic-units`; launch `python3 tools/run_diagnostic.py`; regression `tools/check_diagnostic.py`, kernel host `tools/check_mcu_kernel.py`.
- Historical V1/V2 checkpoints/design/reports được đánh dấu historical, source links pin đúng commit. Không chuyển old PASS thành proof cho corrected source. Temporary module checkpoints đã gom vào file này/verification.

## Fresh evidence đã thực thi

- Full C++17/warnings-as-errors build PASS.
- Main focused units PASS: Diagnostic7state groups, actual wrapped-fsync pre/post-rename failures, injected kernel transport, realUDP STmin guard, ADA UDS validation. Module authors có sanitizer self-check riêng, không gắn nhãn main/independent nếu không phải.
- Full native upstream suite PASS: Looper/transport/protocol/RPC/Driver, separate-process API/events/rebind/death/shutdown/logging và14Python tool tests.
- Main real C++CLI local VIN/define/read, external VIN và functional GROUP_ALL1901FF/3ECUs PASS. Cả4services startup thiếu trusted config đều từ chối trước READY.
- Independent finalfast:17PASS groups; finalexternal:18PASS groups/19stable case IDs,5historical PARTIAL scope rows, noFAIL.
- Actual LONG PASS420.7s:120s lease expiry,1024Begin/1025reject, retained replay/noTX,300s tombstones, same-PN unrelated traffic/duplicateRelease không kéo anchor, firstRelease sau expiry140s không dời mốc,420s eviction/oldtoken reject.
-239source/test/tool/generated/binary hashes giữ nguyên suốt vòng cuối, independent và main đều đối chiếu. [Source hashes](../verification/evidence/ipc-correction-source-hashes.json), [stability/sanitization](../verification/evidence/ipc-correction-stability.json). Reports sanitized nằm trong docs/verification/evidence/ipc-correction-*.json; raw logs chỉ ignored local artifacts, không keys/tokens trong Git.
- Format/architecture/spec/diff checks và ConfigMgr declarations PASS.23Config/MCUtransport/test files được main kiểm byte-equivalent với formatter applied to original source; không đổi business trong format-only portions.
- Kernel runner thực thi exit77/BLOCKED: Cloud không AF_CAN protocol1/6, vcan và allocation gate. Injected/UDP tests không thay actual kernelwire. Host là Debian13.7/Linux6.18.64 x86_64/GCC14.2/OpenSSL3.5.7; target Ubuntu/BeagleBone Black chưa acceptance.

## Findings và review ownership

Authors: MCU `mcu_binder_cleanup`; Diagnostic `diag_binder_cleanup`; ADA/Remote `remote_ada_binder_cleanup`; test tooling/independent execution `binder_test_cleanup` rồi `binder_regression_resume`. Main sở hữu support/native adapter/build/CLI/quality/docs và trực tiếp review bindings/call path/locks/lifecycle/bounds/dependencies.

Main sửa auth failure mapping thành PermissionDenied ở4Stubs, validate trusted config trước publish, target-specific include order cho flat Types.h. Integration tìm/sửa Remote lowercase UUID→strict hex decode và ADA TesterPresent100ms budget (80+20ms reserve). Native build copy bổ sung upstream examples/tools để chạy đầy đủ regression.

Giữ exploratory FAIL evidence: external thiếu3E80 trước fix; finalfast đầu16PASS/1FAIL do harness bắt native Unavailable bằng exception/string runtime cũ. Tester thay bằng typed NativeStatusError và chỉ chấp nhận đúng Error-kind4/Unavailable4; shutdown/correlation/proof assertions vẫn giữ. Reversed two-bus canonical replay đã được thêm kiểm chứng; source vốn đúng qua reference-to-copied-args sort, không ghi thành producer bug hoặc giữ redundant patch.

Main review là direct/self-review, không independent architecture review và không user acceptance. Functional PASS không thay việc đối chiếu native middleware pattern và user constraints.

## Khi resume

Không còn longtest đang chạy khi bàn giao. Nếu phiên ngắt trước handoff, kiểm report/process trước rerun; lệnh cũ session74931 đã hoàn tất, không launch duplicate. Local WIP được amend thành một correction commit chưa publish; không amend7174bc1 hoặc forcepush/master merge. Chỉ push khi user yêu cầu trong scope correction này.

Bước tiếp theo là user review corrected interfaces/source layout và chỉ đạo publication. ConfigMgr vẫn declaration skeleton; apps MQTT/NTRIP/SOME-IP, DP-015 independent callers/Ethernet và whole-platform/ISO/BBB acceptance ngoài scope correction. Kernel actual-wire acceptance tiếp tục TASK-039 trên host phù hợp.
