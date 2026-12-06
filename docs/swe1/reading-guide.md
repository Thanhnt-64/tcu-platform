# Cách đọc và trình bày service spec

Ngày: 2026-12-06, Asia/Saigon. User chọn bố cục dễ hiểu sau khi review mẫu SWE-CFG-008. Đây là quy ước biên tập; không tự chốt các engineering profiles hoặc đóng các điểm thiết kế còn mở.

## Bắt đầu từ nghiệp vụ

Đầu mỗi tài liệu có mục **Vai trò của tài liệu**: service làm gì, phối hợp với ai và các thuật ngữ cần biết. Sau đó đọc tiêu đề yêu cầu và mục đích của nó trước khi xem điều kiện kỹ thuật.

Mỗi yêu cầu có mã ổn định và được trình bày theo ba phần:

- **Mục đích nghiệp vụ:** vấn đề cần giải quyết hoặc tác động cần tránh.
- **Yêu cầu chính xác:** các điều kiện và kết quả bắt buộc; dùng câu ngắn, tách những nghĩa vụ có thể đọc độc lập.
- **Giới hạn và xử lý lỗi:** các điều bị cấm, trường hợp từ chối hoặc thông tin phải giữ khi có lỗi. Chỉ có phần này khi yêu cầu có nội dung tương ứng; giới hạn vẫn có thể nằm ngay trong điều kiện bắt buộc để tránh mất phạm vi áp dụng.

Theo lựa chọn của user, **không thêm mục ví dụ hoặc cách kiểm chứng vào từng yêu cầu**. Các procedure, vectors và hồ sơ kiểm chứng đã có được giữ ở phần riêng. Bảng truy vết được thu gọn sau nhóm yêu cầu; mở khi cần tìm nguồn SYS/STK, case hoặc gate tương ứng.

Mã `SWE-...` định danh một yêu cầu. `SYS-...`/STK là nguồn yêu cầu. Mã `VCFG`, `VNET`, `VVD`, `VPOS` và các nhóm khác chỉ hồ sơ kiểm chứng theo từng service. Một liên kết tới case không chứng minh case đã chạy; `NOT RUN` vẫn giữ nguyên ý nghĩa.

## Phân biệt các loại tài liệu

| Loại | Nội dung cần đọc để hiểu vai trò |
|---|---|
| Service SRS | Service chịu trách nhiệm gì, phải đáp ứng hành vi nào và xử lý lỗi ra sao |
| Contract/ICD | Các bên cùng tuân theo ý nghĩa gì khi gọi API, gửi dữ liệu và xác nhận kết quả |
| Catalog | Danh mục dữ liệu, kiểu, encoding, nguồn, default và quy tắc hợp lệ |
| Profile | Tập khả năng, cấu hình và giới hạn cụ thể chọn cho bản mô phỏng |

API names, field names, enum/error codes và byte layouts giữ nguyên để người implement đối chiếu được. Bảng mapping/encoding/quota phù hợp để tra cứu các giá trị song song; bảng dài không được dùng để nén nhiều nghĩa vụ của một requirement vào một ô.

## Thuật ngữ chung

| Thuật ngữ | Nghĩa dùng trong bộ spec |
|---|---|
| Owner | Thành phần chịu trách nhiệm về một dữ liệu hoặc resource; trong Config là service áp dụng nhóm cấu hình của mình |
| Snapshot | Bản chụp một trạng thái tại một điểm quan sát; không tự hứa các phép đo vật lý xảy ra đồng thời |
| Revision | Phiên bản tăng trong phạm vi được định nghĩa; cần biết thuộc store, owner hay generation nào |
| CAS/expectedRevision | So phiên bản hiện tại với phiên bản người gọi dựa vào; chỉ cho ghi nếu khớp, bảo vệ trước thay đổi đồng thời |
| Instance/generation | Danh tính một lần chạy hoặc thế hệ nguồn; không dùng thứ tự PID/UUID để chọn nguồn mới |
| Authoritative/authority | Nguồn hoặc trạng thái đã được đúng bên có quyền xác nhận; thiếu authority không đồng nghĩa giá trị chắc chắn sai |
| Reconcile/resync | Đối chiếu/đồng bộ lại trạng thái và danh tính hiện tại sau startup, mất kết nối hoặc restart |
| Admission | Thời điểm hệ thống chấp nhận bắt đầu xử lý công việc mới; khác thời điểm nhận bytes hoặc hoàn tất tác động |
| Deadline/expiry | Mốc cuối tuyệt đối; callback xử lý muộn không tự kéo dài hiệu lực |
| Monotonic/UTC | Clock dùng đo khoảng thời gian / giờ lịch; chỉ so timestamp trong miền clock đã xác nhận tương thích |
| Idempotent/exact retry | Gửi lại cùng thao tác hợp lệ không tạo tác động thứ hai trong phạm vi lịch sử/identity mà contract bảo đảm |
| Receipt | Kết quả của một yêu cầu được giữ để tra cứu/gửi lại; receipt thành công không tự chứng minh trạng thái hiện tại còn đúng |
| Atomic/nguyên tử | Với thay đổi dữ liệu: các phần cùng thành công hoặc cùng không được commit; với snapshot: không trộn các phần của nhiều bản trạng thái |
| Durable/persisted | Dữ liệu đã lưu theo bảo đảm storage được quy định; khả năng phục hồi qua từng loại sự cố vẫn cần bằng chứng kiểm chứng |
| Fence | Điều kiện kiểm tra để ngăn thao tác từ context đã cũ; với Observe còn là ranh giới nối snapshot và successor stream |
| Coalescing/latest state | Gộp nhiều thay đổi để giữ bản trạng thái mới nhất; không hứa giữ mọi event trung gian |
| Bounded/quota | Giới hạn đồng thời theo số lượng, bytes và thời gian; giới hạn serialized payload chưa phải bằng chứng RSS |
| Pinned/immutable | Giữ cố định trong phạm vi thao tác hoặc run đã khai báo; retry/reconnect không tự đổi identity, scope hoặc budget |
| Historical/unknown | Dữ liệu đã từng được xác nhận / hiện chưa xác nhận được; không dùng lịch sử làm bằng chứng đang chạy |
| Grace/guard/drain | Khoảng chờ cho reconnect / khoảng bảo vệ trước reuse / xử lý hết hoặc hủy công việc đang giữ theo giới hạn |

## Giữ chính xác khi viết dễ hiểu hơn

Ngôn ngữ đơn giản vẫn phải giữ đầy đủ điều kiện, thứ tự thao tác, đơn vị, giới hạn, quyền sở hữu, phạm vi clock/generation và hành vi khi lỗi. Những điểm còn mơ hồ được ghi riêng để thảo luận; biên tập không phải quyền tự đổi business.

Các giá trị profile còn Proposed vẫn cần review/đo theo gate hiện có. Peer reviews của revision trước là lịch sử đánh giá trong phạm vi cũ; đợt biên tập này có [hồ sơ tự đối chiếu riêng](../verification/spec-readability-review.md), không thay product tests hoặc independent review mới.
