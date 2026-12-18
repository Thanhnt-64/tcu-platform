# MCU V2 checkpoint

Owner: mcu_v2_resume. Production và tests hiện READY/FROZEN để root build/integrate; không commit/push tại agent.

- `ICanTransport`, kernel implementation, SIMCAN adaptation và MCUMgr integration hiện có.
- Resume đã sửa Arm rollback qua janitor, thread-start exception cleanup, bus-off notify active transfer +MCU PN epoch/lease revoke, raw-send-unconfirmed failclosed để tránh late-echo reuse.
- Focused test `tests/kernel_transport_test.cpp` compile/run PASS. ASAN+UBSAN focused binary `build/mcu-v2/kernel-transport-test-asan` PASS với leak/error halting. Không thay đổi timers/assertions để pass.
- Host test `tests/kernel_transport_host_test.cpp` compile PASS; execute Cloud exit77 (vcan unavailable).
- `tools/check_mcu_kernel_v2.py` + `sourceCode/simulators/kernel_ecu_simulator.py` syntax PASS, Cloud execute exit77/BLOCKED, report build/mcu-v2/kernel-host-report.json. Actual kernel integration NOT RUN vì thiếu AF_CAN.
- Root owns final build/independent suite/docs global; kiểm V1 SIMCAN regression sau production changes. Xem README để commands và limitations. Nếu root/tester phát hiện bug mới thì sửa producer trước, chạy lại affected tests; không tự claim full kernel acceptance.

Final review fix theo root: SIMCAN reserved FC STmin guard24 đã thêm, focused peerUDP thật PASS (`80/F0/FA/FF` noCF; `05/F1` accepted). Production FROZEN lần cuối sau guard; root cần relink MCU trước independent regression. Không mở rộng business thêm.

## Final tombstone review correction

Theo independent long-run finding, root cho phép source-only fix sau khi exploratory long3 đã kết thúc (không compile/relink trong lúc tester cleanup):

- Bỏ reset timestamp cho mọi canceled/failed acquisition cùng PN khi một transfer bất kỳ nhả guard. Chỉ vòng `t->leaseTokens` được cập nhật lúc related final pin thực sự nhả.
- Purge hiện đã xét chính `lease.pins`, không dùng shared `nets.pins`; giữ nguyên để traffic/token khác không giữ tombstone không liên quan.
- Release timestamp chỉ được tạo/cập nhật khi pending demand hoặc ACTIVE lease vừa kết thúc, hoặc chưa có timestamp. Duplicate Release, Release của expired/revoked lease và cancellation đã terminal không dời anchor.

Reason-check theo state (inspection, chưa thay executable evidence): unknown cancel tạo timestamp một lần; PENDING/ACTIVE→canceled ghi thời điểm kết thúc; replay không đổi; expired/failed đã terminal giữ mốc cũ; related held transfer nhả sau cùng ghi thời điểm final hold end. Root/tester chịu trách nhiệm final rebuild và actual120s/300s rerun với valid IDs +same-PN unrelated traffic/duplicate-release regression. Không claim fix đã runtime-verified chỉ từ review này.
