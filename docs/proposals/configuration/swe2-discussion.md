# ConfigMgr SWE.2 — Q&A và decision record

Ngày bắt đầu: 2026-12-05, Asia/Saigon. Participants: user và assistant. Status: thảo luận đang mở, chưa architecture baseline hoặc SWE.2 peer review.
Đọc cùng [architecture working draft](../../swe2/configuration-manager-architecture.md), [SWE.1](../../swe1/configuration-manager-requirements.md), [owner contract](../../swe1/configuration-owner-contract.md) và [fixture catalog](../../swe1/configuration-reference-catalog.md).

## Working agreement cho vòng này

User chọn ConfigMgr/SWE.2 trước và yêu cầu hỏi–đáp để học business. Assistant đưa tình huống cụ thể, giải thích current spec, tradeoff và đề xuất; user phản biện hoặc chọn behavior theo nhu cầu. Sau đó cùng chuyển behavior thành architecture/interface/state/verification decisions. Câu trả lời và agreement ghi theo đúng phạm vi, không suy toàn profile được user accept.

Không hỏi hàng loạt database/class/thread choices trước khi hiểu business. Mỗi vòng tập trung một vấn đề chính; thiếu kiến thức được giải thích ngay trong chat. Các điểm khác đủ đầu vào vẫn có thể phân tích độc lập, không tự quyết câu hỏi còn đang chờ user.

## CFG-AQ-001 — Latest desired state khi owner mất kết nối

**Status:** WAITING_FOR_USER. **Nguồn đề xuất:** assistant dựa trên SWE.1 draft; chưa là user decision.

Owner là process sử dụng configuration, ví dụ một timer fixture. ConfigMgr giữ desired đã lưu; owner xác nhận actual runtime. Giả sử quyền, normal-runtime admission, static validation, CAS và storage đều hợp lệ; owner chỉ mất kết nối với ConfigMgr, chưa nhận/activate target trung gian.

Teaching example dùng existing `fixture.telemetry.active_period_ms`; đây là timer fixture, chưa implement Telemetry app. `parked_period_ms=10000` vẫn nằm trong full owner snapshot, nên cả active2000 và5000 đều thỏa rule active<=parked. Exact increment fixture chưa được chốt.

| Mốc | Hành động / fact |
|---|---|
| R0 | Owner trước đó xác nhận active1000ms; sau disconnect, current actual knowledge UNKNOWN và report1000 chỉ historical |
| R1 | CLI đổi active2000ms, durable commit thành công; desired là2000, chưa được gọi APPLIED nếu thiếu current owner evidence |
| R2 | CLI đổi tiếp active5000ms với current expected revision, commit thành công trong lúc owner vẫn unreachable |
| Reconnect | Owner current session được xác thực và reconcile; cần quyết định có phải activate2000 trước5000 hay nhận latest full target5000 |

**Assistant recommendation:** owner nhận latest full target R2 và activate5000; receipt của R1/R2 vẫn được giữ/query theo existing bounded history contract, không yêu cầu thực hiện intermediate2000 chỉ để replay lịch sử. Đây là desired-state model, tách khỏi queue các business commands bắt buộc thực hiện lần lượt.

Current SWE.1 basis: SWE-CFG-009/010/011/016/022/023/033; CONFIG-OWNER-1 §§2–3/9. Khi current LIVE actual khớp R2, R2 có thể APPLIED; operation R1 vẫn giữ immutable commit outcome nhưng applied observation có thể SUPERSEDED theo summary precedence. Trong lúc owner còn UNKNOWN, không tự nhảy summary sang confirmed SUPERSEDED/APPLIED.

**Câu hỏi gửi user:** với case owner chưa nhận/apply các bản trung gian khi offline, bạn có đồng ý nó lấy và áp dụng latest snapshot5000ms khi kết nối lại, còn các lần đổi trước vẫn tra cứu được kết quả lưu theo history contract?

**Tradeoff:** bỏ intermediate activation giúp tránh chạy cấu hình đã bị thay thế; nếu cần mỗi lần đổi gây một tác vụ bắt buộc thì phải mô tả command/job semantics riêng, phân tích impact lên requirements/queues/recovery trước khi đổi model. Nếu target R1 đã được nhận/đang activate, local fencing và concurrent-commit visibility là tình huống khác sẽ bàn tiếp; không claim global atomic switch.

**Architecture implications đang phân tích:** desired store khác owner-state projection; operation history không là owner apply FIFO; reconnect cần current-snapshot/session protocol; notification phải có snapshot-to-successor fence/resync để không bỏ latest state.

**User response / decision:** pending. Chưa đóng CP-001/003/006 hoặc chốt component/schema/database.

## Các vòng dự kiến tiếp theo

Whole-owner HOT/RESTART_REQUIRED; API success/timeout/retry/CAS; startup R0/recovery; caller/owner identity và snapshot/Observe protocol; component/execution/storage/deployment; resource allocation và integration verification. Thứ tự có thể điều chỉnh theo câu hỏi của user, không yêu cầu trả lời tất cả ngay.

## 2026-12-06 — User chọn cách trình bày spec

User yêu cầu giải thích ConfigMgr, vai trò owner contract và một số requirements trước khi tiếp tục thiết kế. Sau khi review mẫu SWE-CFG-008 gồm purpose/example/exact rule/error/verification, user chọn bỏ example và verification trong từng requirement, áp dụng cách viết dễ hiểu cho mọi service specs có cùng vấn đề. [Quy ước](../../swe1/reading-guide.md) và [đối chiếu biên tập](../../verification/spec-readability-review.md) ghi thay đổi. Đây là agreement về cách trình bày, chưa phải câu trả lời CFG-AQ-001, CP-001 hoặc quyết định lưu trữ/IPC binding.
