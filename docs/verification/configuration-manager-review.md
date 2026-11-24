# ConfigMgr — Developer role document review

Ngày: 2026-11-24, Asia/Saigon. Reviewer: delegated Developer AI agent, đọc bản thảo của Software Architect và các chỉnh sửa của root moderator. Đây là review tài liệu giữa các vai AI, không phải user acceptance, independent automotive assessment hoặc product verification.

Phạm vi: [ConfigMgr SRS](../swe1/configuration-manager-requirements.md), [CONFIG-OWNER-1](../swe1/configuration-owner-contract.md), [fixture catalog](../swe1/configuration-reference-catalog.md), [system addendum](../sys2/configuration-control-addendum.md), [boundary](../swe1/diagrams/configuration-boundary.puml) và [update/recovery](../swe1/diagrams/configuration-update-recovery.puml). Các nguồn này vẫn là **Proposed**.

## Disposition

Sau khi đọc lại chỉnh sửa của root, không còn mâu thuẫn bắt buộc sửa trước khi publish **bản đề xuất** trong phạm vi review này. Không suy ra baseline, ready-to-code hoặc runtime Pass. Hành vi runtime của toàn bộ package: **NOT VERIFIED / NOT RUN**.

Các ranh giới chính được diễn đạt nhất quán:

- Một atomic durable commit gồm desired config và operation receipt; CAS kiểm tra expected global revision tại write boundary. Desired chỉ đổi sau commit, không phải sau validation hoặc event delivery.
- `not_after` giới hạn admission mới, không giới hạn thời điểm fsync hoàn tất. Lost reply/timeout sau admission có thể là `OUTCOME_UNKNOWN`; exact retained retry/query dùng cùng identity và receipt, không tạo lần commit thứ hai. History vắng/hết hạn không chứng minh no effect.
- Owner nhận full target và so với confirmed actual. R1 đổi endpoint rồi R2 chỉ đổi HOT interval vẫn chờ restart nếu endpoint còn khác actual R0. Per-owner target revision không đổi khi chỉ owner khác thay đổi; APPLIED cần current authenticated owner evidence, không dùng report cũ làm proof cho target mới.
- ConfigMgr không restart owner/TCU hoặc bảo đảm activation nguyên tử giữa các process. Owner giữ local switch, job pins và secret resolution; Power budget và Lifecycle stop scope/deadline/latch không bị config reset. Fixture không tự thành adoption của app thật.

## Findings và author revision

| ID | Nguồn / nội dung | Disposition tài liệu và evidence còn thiếu |
|---|---|---|
| CFG-REV-001 | **Chỉnh sửa do root đưa vào trước review này**, không phải phát hiện mới của reviewer: ordinary MQTT endpoint không được mang userinfo/query/fragment hoặc path khác `/`. [Catalog §3](../swe1/configuration-reference-catalog.md#3-static-validation-và-ví-dụ-từng-key) giới hạn scheme/host/optional port/trailing slash và giữ credential ở reference riêng. | Đã review, nhất quán với SWE-CFG-028 và SYS-CFM-007; chặn cách nhúng credential qua các thành phần URI được nêu. Parser/validation/disclosure runtime **NOT VERIFIED**. |
| CFG-REV-002 | **Chỉnh sửa do root đưa vào trước review này**: explicit authorized pre-start provisioning tạo R0 trước normal workload activation. SWE-CFG-026, SRS §5 và CONFIG-OWNER-1 §§7–8 cho Lifecycle đọc committed R0 để self-init, tránh vòng chờ Config/Lifecycle. | Đã review. Bootstrap chỉ dùng trusted defaults trong fresh-install authority; ordinary ProposeChange vẫn bị chặn khi Lifecycle UNKNOWN/STOPPING. Existing missing/corrupt store không được bootstrap/reset lại. Provisioning marker, authorization và crash behavior còn CP-002/003; runtime **NOT VERIFIED**. |
| CFG-REV-003 | Reviewer ghi nhận wording cũ của SWE-CFG-013: “unknown/expired/wrong-clock request không được admit” có thể bị hiểu là cấm mọi operation mới, trái admission protocol. Root đã sửa requirement, reviewer đọc lại câu sửa trong source. | Đã làm rõ ở mức tài liệu: operation chưa biết chỉ được xét admission trong current store/clock và trước `not_after`; expired hoặc clock sai/chưa xác định bị từ chối, retained receipt vẫn query được. Nhất quán SRS §3, CONFIG-OWNER-1 §7, SYS-CFM-003 và VCFG-16. Runtime **NOT VERIFIED**. |

Không biến disposition trên thành kết quả kiểm thử. Review notes không tự thay requirement hoặc đóng gate.

## Gates và evidence boundary

CP-001 vẫn cần user review profile, whole-owner tradeoff và numerical limits. CP-002/003 cần durable config+receipt/recovery/provisioning/history proof và IPC/auth/content/session/fencing binding. CP-004 cần byte accounting, quota/compaction feasibility và measurements trên environment xác định; các mức 64KiB, 16 queued +1 in-flight, 256 receipts/120s, store 1MiB và 8 observers chỉ là proposal. CP-005 giữ migration/reset/restore unsupported; CP-006 cần từng real owner adopt schema, job pins và activation/effect-failure contract. Gate owners và resolution nằm ở [SRS §9](../swe1/configuration-manager-requirements.md#9-traceability-gates-và-review-status).

Evidence đã thực hiện: đọc và đối chiếu các nguồn trong scope, kiểm tra logic commit/retry/reconcile/activation/stop, và đếm trực tiếp definition rows bằng Python regex: **36 SWE-CFG IDs duy nhất, 38 VCFG procedures duy nhất, 6 fixture keys thuộc 3 fixture owners**. Các số đếm không chứng minh tính đúng runtime.

Không chạy implementation, IPC, fault injection, disk-crash tests, resource benchmarks hoặc BBB actions; không render/check PlantUML engine trong review này. VCFG-01..38 và CFGV-01..06 là procedures/expected vectors, toàn bộ **NOT RUN**. Structural/tool evidence do root thực hiện sau tích hợp phải được ghi riêng, không gán thành product Pass hoặc assessment độc lập.

## Root — structural/tool evidence

Ngày2026-11-24: `python3 tools/check_specs.py` PASS:355 local Markdown links,423 unique SYS/SWE IDs,21 PlantUML envelopes toàn repo. Hai source Config mới đã được engine PlantUML1.2025.2 `-checkonly` kiểm tra: exit0, chỉ có Fontconfig cache-directory warning. Đây là syntax/structure checks, không phải runtime tests.

`git diff --cached --check` PASS trước single-commit handoff. Không chạy implementation, hardware actions hoặc product tests; các CP gates trong SRS vẫn giữ nguyên sau publication.
