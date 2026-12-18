# Handoff — corrected diagnostic native IPC

Đọc [SKILL.md](../../SKILL.md), [status](status.md), [checkpoint](ipc-correction-progress.md), [main review](../verification/ipc-correction-main-review.md) và [independent verification](../verification/ipc-correction-verification.md).

Implementation correction đã hoàn tất trong engineering profile và lưu một commit local, chưa push. User chưa review corrected source. Base published7174bc1 giữ nguyên; không rewrite lịch sử đã chia sẻ.

## Trạng thái

- Cả4services dùng business Interface/Proxy/Stub có `.cpp` theo mẫu ADA và native binderSocket. Một manager/service; không generic common runtime, nlohmann, SQLite hoặc duplicate *V1 managers.
- Root format/skill/hook, current build/run guide, native adapter và dependency inventory đã đồng bộ. ConfigMgr business vẫn declaration-only.
- Fresh fast17PASS, external18PASSgroups/19IDs và actual420.7s LONG PASS;239frozen hashes stable. Focused units/native upstream suite/main C++CLI/Config declarations/quality checks PASS. Historical PARTIAL rows được cross-map; không giả mọi SWE clause Verified.
- Cloud kernel actualwire BLOCKED/exit77; target Ubuntu/BBB chưa test. Không longtest đang chạy hoặc production failure còn unresolved trong selected regression.

## Làm tiếp

1. User review [MCU interface](../../sourceCode/services/mcu/interface/IMCUMgr.h), [Diagnostic interface](../../sourceCode/services/diagnostic/interface/IDiagnosticMgr.h) và implementation/call path trong [source guide](../../sourceCode/diagnostic.md).
2. Nếu được giao push: kiểm remote/working tree và chỉ publish một correction commit mới trên project-setup. Không amend published7174bc1, forcepush hoặc merge master.
3. Chỉ chạy lại checks theo impact của thay đổi mới. Không rerun421s suite nếu code/assertions/hash không đổi và không có concern mới.
4. Tasks tiếp theo theo [backlog](backlog.md): TASK-039 cần host kernel phù hợp; ConfigMgr implementation, apps và DP-015 vẫn scope riêng. Đừng dùng diagnostic correction để tự fill business ngoài phần được giao.

Historical rationale xem [V1 checkpoint](diagnostic-v1-progress.md), [V2 checkpoint](diagnostic-v2-progress.md), [ConfigMgr SWE.3](../swe3/configuration-manager-detailed-design.md) và [DP register](../proposals/diagnostic/open-points.md). Commands cũ chỉ áp dụng checkout cũ.
