# SYS.2 addendum — Configuration persistence và owner activation

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

Document: SYS-CFM-ADD-001. Version: 0.1. Ngày: 2026-11-24, Asia/Saigon. Status: **Proposed engineering refinement**, chưa user baseline, chưa runtime verification.

## 1. Nguồn và phạm vi

Nguồn: [SYS-CFG-001..007](platform-requirements.md), [SYS.1 STK-018/019/020](../sys1/stakeholder-requirements.md), [SYS.3 catalog](../sys3/service-catalog.md), [PowerMgr](../swe1/power-manager-requirements.md), [LifecycleMgr](../swe1/lifecycle-manager-requirements.md), [trao đổi ba vai](../proposals/configuration/design-discussion.md).

User đã chọn CLI, service/process độc lập, cấu hình có validation/persistence và owner-specific behavior. Store/revision model, whole-owner activation, durable operation receipt, trusted static catalog và fixture profile dưới đây là đề xuất của các agent, không tự gán thành user acceptance.

## 2. Hai ranh giới phải phân biệt

Một change set có thể được commit nguyên khối vào config store, nhưng việc áp dụng giữa các owner không phải transaction toàn hệ thống. **Desired = persisted authoritative snapshot** sau commit; proposal trước commit là candidate, không phải current configuration. `PERSISTED` không chứng minh owner đang dùng cấu hình đó.

`not_after` đề xuất là mốc giới hạn admission của operation chưa biết, trước write transaction. Khi operation đã admit, fsync/commit có thể vượt caller deadline; timeout có thể là `OUTCOME_UNKNOWN`, không chứng minh rollback/no effect. Mốc1s trong SYS-CFG-003 là target validation đơn giản, không phải persistence hoặc owner activation deadline.

## 3. Refined system requirements

| ID | Hành vi hệ thống được đề xuất | Existing parents / rationale | Verification intent |
|---|---|---|---|
| SYS-CFM-001 | Catalog type/range/cross-field/default/apply-policy/owner/sensitivity phải versioned và trusted từ deployment, không yêu cầu owner online để khai báo. Validate toàn candidate trước mutation; không đủ owner-dependent validation thì chưa commit và báo reason | SYS-CFG-002/005/006 | Invalid field/cross-field, startup without owner, unsupported schema |
| SYS-CFM-002 | Một atomic durable commit lưu config và operation outcome; mới được báo PERSISTED. Store identity/revision sống qua manager restart; per-owner target revision chỉ đổi khi nội dung owner đổi. Failure đã xác định trước commit giữ authoritative snapshot cũ | SYS-CFG-001/004 | Atomic commit, global vs owner revisions, crash/disk full |
| SYS-CFM-003 | Update dùng authenticated principal, expected store/revision, immutable operation/content/not_after và CAS tại write boundary. Exact retry không tạo revision mới; in-flight retry không tạo writer song song. Unknown/expired history phải reconcile, không suy chưa commit hoặc blind replay | SYS-CFG-003/004, STK-020 | Concurrent CLIs, lost reply/restart, late replay, in-flight timeout |
| SYS-CFM-004 | Owner nhận complete target snapshot và apply độc lập. HOT cần actual owner confirmation; RESTART_REQUIRED chờ activation hợp lệ, Config không tự restart. Whole-owner v1 trộn HOT/restart chờ restart; policy so candidate với actual confirmed runtime, không chỉ so desired trước. Kết quả từng owner và PARTIAL phải quan sát được | SYS-CFG-004/005/007 | Mixed update, pending restart followed by HOT, partial/offline apply |
| SYS-CFM-005 | Report phải xác thực current owner instance/reconcile session, sequence và target store/revision/digest. Actual runtime cũ được phản ánh riêng, không đánh APPLIED/APPLY_FAILED cho target mới bằng old-target report. Mất link/manager restart làm current applied knowledge UNKNOWN tới resync; historical APPLIED không phải live proof | SYS-CFG-001/004/005 | Delayed report/activation, session replacement, instance restart |
| SYS-CFM-006 | Static validation đủ thì có thể persist khi owner offline rồi pending activation. Chỉ authorized clean first initialization tạo versioned R0; missing/corrupt initialized store không tự reset defaults. Store recovery, unsupported schema/migration phải có lỗi rõ; không âm thầm đổi endpoint hoặc tạo store identity mới | SYS-CFG-004/006, STK-020 | Clean bootstrap vs deleted/corrupt store, offline owner, manager recovery |
| SYS-CFM-007 | Secret dùng reference và owner resolution, không đưa plaintext vào store/CLI/log. Operator rollback là change mới revision tăng, không tự bù side effect hoặc restart. Owner giữ active-job snapshot policy; config không reset Power budget, Lifecycle stop scope/deadline hoặc mở admission đang stopping | SYS-CFG-001/005/007, SYS-PWR-007, SYS-LCM-005/008 | Secret unavailable, rollback, pinned jobs/hold/stop |
| SYS-CFM-008 | CLI/status/read/observe/mutations/history/storage phải có finite bounds và overflow behavior; current desired và confidence/reason từng owner phân biệt rõ. Sau khi quan sát stop, từ chối new mutation; in-flight commit/outcome xử lý hữu hạn theo owner stop contract, không giả fsync luôn kịp deadline | SYS-CFG-001/003, SYS-OPS-001/006/009..013, SYS-LCM-005 | Resource saturation, slow observers, stop during commit, authority loss |

Allocation: [ConfigMgr SRS](../swe1/configuration-manager-requirements.md), [owner semantic contract](../swe1/configuration-owner-contract.md), [reference fixture catalog](../swe1/configuration-reference-catalog.md). Tất cả planned product scenarios NOT RUN.

## 4. Impact và gates

- Một `configuration-service` process là owner store/schema contract; owner service vẫn giữ runtime activation và private business state. Không có cross-process write trực tiếp config DB hoặc callback phụ thuộc MQTT.
- Fixture catalog chỉ để học/kiểm chứng core contract; không tự buộc Telemetry/MQTT/Connectivity thật nhận key hoặc cross-field rule mới trước SRS của chúng.
- Storage implementation, durable-commit proof, provisioning/recovery, IPC/auth/content binding, resource measurements và owner adoption là CP gates. Không chọn DB, thread model hoặc framework tại addendum này.
- Factory reset/catalog migration chưa thuộc v1: trả unsupported thay vì silent reset. No whole-TCU restart, Linux route mutation hoặc physical board action từ ConfigMgr.
