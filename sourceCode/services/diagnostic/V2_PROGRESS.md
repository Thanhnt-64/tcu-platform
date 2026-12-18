# Local Diagnostic V2 — module handoff

Owner hiện tại `/root/local_diag_v2_resume`, tiếp quản first pass sau quota reset. Chỉ sửa `sourceCode/services/diagnostic/**`; root giữ common/build/ADA/Remote/launcher, tester độc lập giữ V2 runner.

Status: production và unit test **READY FOR INTEGRATION**, không commit/push. Main macro `TCU_DIAGNOSTIC_V2_MAIN`, native trait DiagnosticApi/id0x1301/name tcu.diagnostic, state directory env `TCU_DIAG_STATE_DIR`. [README](README.md) có exact operations/admin schema, semantics và source trace.

Đã hoàn thiện first-pass code, explicit corrupt-store ResetFixture recovery, file/sidecar regular-file <=1MiB checks trước load, SQLite max_page_count/readback +length/SQL limits, progress deadline/Stop và bounded recovery artifact count. Handler admission cap100ms, busy20ms; không claim universal hard real-time fsync. API không đổi so với contract root đã forward: same-request coherent `did_lengths` và source CURRENT_TCU.

Unit command trong README đã compile exit0 và chạy PASS cả5nhóm: catalog/DTC/2C/suppression/auth/deadline/rollback; durable restart/RAM reset/concurrent writer-reader views; corrupt failure+explicit recovery+recovery fault original preserved; oversized file no reseed;12capture capacity/invalid dataset atomicity/zero encoding. Unit giữ assert enabled, không compiler -DNDEBUG. Chưa sanitizer hoặc independent process evidence trong module này; root/tester phải chạy suite sau rebuild latest DiagnosticState.cpp.

Không chỉnh nguồn production tiếp khi root freeze test nếu không có failure cụ thể. Nếu phát hiện bug: báo root, lưu reproduction/evidence, sửa trong module, yêu cầu rebuild/scope rerun. Last compile binary `build/v1/diagnostic-state-test`; generated state directories tự cleanup bởi RAII.
