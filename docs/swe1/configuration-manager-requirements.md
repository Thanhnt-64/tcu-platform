# ConfigMgr — Software requirements v0.1

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

## Vai trò của tài liệu

ConfigMgr quản lý danh mục cấu hình, kiểm tra và lưu thay đổi, cung cấp cấu hình cho service sử dụng và theo dõi service đã xác nhận áp dụng bản nào.

CLI yêu cầu thay đổi; ConfigMgr giữ cấu hình đã lưu; owner tự áp dụng vào runtime rồi báo kết quả. ConfigMgr không thực hiện nghiệp vụ hoặc restart thay owner.

**Thuật ngữ cần biết.**

- **Owner:** service sử dụng và chịu trách nhiệm áp dụng một nhóm cấu hình.
- **Candidate/desired/actual:** bản đang đề xuất / bản đã lưu bền vững / bản owner xác nhận đang dùng.
- **Receipt/revision:** biên nhận kết quả của một yêu cầu / phiên bản của dữ liệu đã lưu.
- **Reconcile/HOT/RESTART_REQUIRED:** đối chiếu lại trạng thái / đổi lúc chạy / cần đường kích hoạt tương đương restart đã khai báo.

*Biên tập cách trình bày ngày 2026-12-06. Đọc [quy ước trình bày spec](reading-guide.md); các ID, giới hạn và trạng thái Proposed/deferred vẫn giữ phạm vi đã ghi.*

Status: Proposed engineering draft, 2026-11-24; chưa user baseline, chưa implementation hoặc product verification.
Author: Software Architect agent; đầu vào Customer/Developer agents và root moderator qua [trao đổi ba vai](../proposals/configuration/design-discussion.md).
Customer trong mô phỏng đã chọn whole-owner snapshot v1; lựa chọn đó không thay user acceptance đối với toàn bộ profile hoặc từng business owner.

## 1. Mục tiêu, nguồn và ranh giới

ConfigMgr là một business service/process riêng `configuration-service` trên Ubuntu BBB; laptop chạy CLI và simulation fixtures theo setup hiện có.
Giữ application tách khỏi platform; adapter/simulator tách dưới business logic. Không mua hoặc điều khiển phần cứng/nguồn thật.
Nguồn: [SYS.2 §4](../sys2/platform-requirements.md#4-configuration), [system clarification](../sys2/configuration-control-addendum.md), [SYS.3 catalogue](../sys3/service-catalog.md).
Contract normative cho owner nằm trong [CONFIG-OWNER-1](configuration-owner-contract.md); [catalog v1](configuration-reference-catalog.md) chỉ là reference/test fixture.
[Boundary source](diagrams/configuration-boundary.puml) và [update/recovery source](diagrams/configuration-update-recovery.puml) là PlantUML; không suy diagram là evidence thực thi.

ConfigMgr sở hữu deployed schema catalogue, private durable desired store, request receipts và projection của owner reports.
Owner sở hữu runtime configuration, business validation không biểu diễn tĩnh, activation, jobs đang chạy và secret resolution; ConfigMgr không đọc secret plaintext.
ConfigMgr không restart owner/TCU, không resolve route hoặc MQTT nghiệp vụ, không làm transaction apply toàn hệ thống.
Class/thread/database/framework/IPC encoding chưa được chọn; gọi tên transaction/fsync ở đây mô tả guarantee cần chứng minh.

## 2. Quyết định, thuật ngữ và authority

| Nội dung | Authority / giới hạn |
|---|---|
| Một business service/process, application và adapter riêng; Ubuntu BBB+laptop; simulation trước | User constraints hiện có |
| Type/range/owner/sensitivity/apply policy, CAS, persist khác apply, không global restart | SYS-CFG-001..007 draft hiện có; không tự nâng thành user baseline |
| Desired chỉ sau durable commit; whole-owner snapshot; mixed HOT+RESTART_REQUIRED cùng owner chờ restart | Customer agent chọn trong thảo luận v1; cần user review trong package |
| Tất cả numerical limits tại §7 | Engineering proposals mới, chưa user accepted hoặc đo feasibility |
| Owner-specific validation, job pinning, restart safety | Contract cần từng owner adopt; reference fixture không sửa ngầm SRS của app thật |

`candidate` là snapshot được tính từ patch, chưa authoritative. `desired` là snapshot đã durable commit, bằng `persisted`; persistence failure xác định không đổi cả hai.
`store_id` định danh durable configuration lineage; `global_revision` tăng mỗi commit sau bootstrap R0, không quay lùi khi operator rollback.
`owner_target_revision` là global revision cuối làm thay đổi nội dung owner; update owner khác không nâng revision này.
`target_ref = {store_id, owner_target_revision, snapshot_digest}` tham chiếu full owner snapshot; schema/catalog version đi cùng snapshot.
`actual_ref` là owner-report về cấu hình runtime thật, có thể cũ hơn target; event delivery hoặc write-store không phải activation evidence.
`LIVE` là current authenticated session đã reconcile; `HISTORICAL` là report cũ còn giữ; `UNKNOWN` là không xác nhận được actual hiện tại.
`APPLIED` không chứng minh business dependency khỏe, job cũ đã chuyển cấu hình, hay external side effects được rollback.

## 3. Semantic APIs và trạng thái quan sát

| API | Nội dung / điều kiện |
|---|---|
| GetCatalog | Deployed schema/catalog version; key/type/bounds/owner/sensitivity/apply policy/default source; không cần owner online |
| GetConfig | Coherent desired/persisted store revision; owner targets, actual non-sensitive values/reference/confidence/instance, activation/reason và observation age |
| ValidateChange | Candidate và typed static/cross-field errors; không commit, không giữ expectedRevision như reservation |
| ProposeChange | Authenticated immutable envelope; admission/CAS/durable result; có thể trả receipt hoặc OUTCOME_UNKNOWN |
| GetChangeResult | Query cùng operation identity; immutable commit receipt cộng current observations cho pinned target set; không suy absence là no effect |
| ObserveConfigChange | Initial/reconnect full latest snapshot và manager generation; bounded coalesced notifications, không guarantee mọi intermediate event |
| ReportApplied | CONFIG-OWNER-1 actual/attempt report từ owner đã xác thực; không phải quyền sửa desired hoặc schema |

Envelope v1 bind principal, request_id, store_id, expectedRevision, catalog version, canonical patch/content và immutable boot_id/clock_id/not_after.
Canonical content fingerprint bao gồm toàn immutable envelope; cùng ID khác nội dung là REQUEST_CONFLICT, không phải retry hợp lệ.
Lookup retained receipt/in-flight identity sau authentication và store/content check, trước xét admission deadline/CAS mới; retry cùng request không chạy song song.
Nếu unknown operation đủ điều kiện mới, serialize admission và recheck CAS trong write-transaction trước commit; không chấp nhận last-writer-wins.
not_after là admission ceiling trước write-transaction cho unknown operation, không phải lời hứa disk commit kết thúc trước mốc đó.
Admission/commit markers và recovery phải phân biệt queued, admitted/in-flight, durable committed và terminal rejection; exact representation là CP-002/003.
Receipt cùng thay đổi desired phải commit nguyên tử; chỉ sau confirmed durability mới trả COMMITTED/PERSISTED.
Timeout sau admission có thể vẫn commit muộn: trả OUTCOME_UNKNOWN, query cùng identity; không hứa cancellation hoặc tự rollback.
Definitive persistence failure chỉ trả khi xác nhận config+receipt chưa commit; lỗi I/O không xác định outcome phải giữ UNKNOWN và phục hồi trước mutation mới.

| Plane | State / ý nghĩa |
|---|---|
| Request | VALIDATING / VALIDATION_PENDING / QUEUED / IN_FLIGHT / COMMITTED / REJECTED / OUTCOME_UNKNOWN; candidate chưa là desired |
| Owner activation | PENDING_RECONCILE / WAIT_RESTART / APPLYING / APPLIED / APPLY_FAILED, luôn gắn target_ref |
| Current actual knowledge | LIVE hoặc UNKNOWN; last report có thể giữ HISTORICAL và timestamp, không tự giữ APPLIED hiện hành khi mất session |
| Change summary | APPLIED / PARTIAL / UNKNOWN / APPLY_FAILED / SUPERSEDED / PENDING theo pinned affected targets và priority trong owner contract |

## 4. Software requirements

Mỗi ID dưới đây là một requirement definition; system parents mới được giải thích trong system clarification, không thay các SYS-CFG cũ âm thầm.


<a id="swe-cfg-001"></a>
### SWE-CFG-001 — Tách ConfigMgr thành service độc lập

**Mục đích nghiệp vụ.** Cho phép đọc cấu hình và lỗi cục bộ ngay cả khi các service khác chưa hoạt động.

**Yêu cầu chính xác.**

- ConfigMgr phải chạy trong process riêng.
- API catalog, trạng thái và lỗi cục bộ phải phục vụ được khi app, broker hoặc owner chưa READY.


<a id="swe-cfg-002"></a>
### SWE-CFG-002 — Cung cấp sẵn danh mục cấu hình

**Mục đích nghiệp vụ.** Tránh vòng chờ giữa ConfigMgr và các service cần cấu hình để khởi động.

**Yêu cầu chính xác.**

- Schema phải thuộc catalog tin cậy, có phiên bản và được triển khai cùng hệ thống.
- Khởi tạo và kiểm tra tĩnh không được chờ owner đăng ký khi đang chạy.


<a id="swe-cfg-003"></a>
### SWE-CFG-003 — Từ chối toàn bộ thay đổi có dữ liệu sai

**Mục đích nghiệp vụ.** Giữ cấu hình hiện tại hợp lệ thay vì lưu một phần yêu cầu.

**Yêu cầu chính xác.**

- Mỗi key phải xác định kiểu, miền giá trị, owner, mức nhạy cảm, giá trị mặc định/nguồn và chính sách HOT hoặc RESTART_REQUIRED.
- Key lạ, sai kiểu, ngoài miền hoặc vi phạm điều kiện giữa các field phải làm toàn bộ change set bị từ chối trước khi lưu.


<a id="swe-cfg-004"></a>
### SWE-CFG-004 — Kiểm tra thử mà chưa lưu thay đổi

**Mục đích nghiệp vụ.** Cho người gọi biết yêu cầu có hợp lệ trước khi đề nghị lưu.

**Yêu cầu chính xác.**

- ValidateChange không được thay đổi cấu hình.
- Kiểm tra tĩnh đơn giản có mục tiêu <=1 s ở tải tham chiếu.
- Mốc này không phải thời hạn hoàn tất ghi disk hoặc áp dụng tại owner.


<a id="swe-cfg-005"></a>
### SWE-CFG-005 — Xử lý kiểm tra cần owner tham gia

**Mục đích nghiệp vụ.** Tránh lưu cấu hình khi chưa kiểm tra được điều kiện nghiệp vụ bắt buộc.

**Yêu cầu chính xác.**

- Nếu chưa có kết quả kiểm tra phụ thuộc owner, phải trả VALIDATION_PENDING hoặc từ chối rõ ràng.

**Giới hạn và xử lý lỗi.**

- Chỉ được lưu khi owner offline nếu các quy tắc đã triển khai đủ kiểm tra toàn bộ bản đề xuất.


<a id="swe-cfg-006"></a>
### SWE-CFG-006 — Phân quyền đọc, sửa và báo áp dụng

**Mục đích nghiệp vụ.** Đảm bảo mỗi bên chỉ sửa hoặc xác nhận phần dữ liệu được giao.

**Yêu cầu chính xác.**

- Thao tác thay đổi, query và report phải xác thực danh tính và quyền tương ứng.
- Owner chỉ được báo cho owner đã liên kết với danh tính đó.
- quyền report không cho phép sửa desired hoặc catalog.


<a id="swe-cfg-007"></a>
### SWE-CFG-007 — Giữ nguyên nội dung của một yêu cầu

**Mục đích nghiệp vụ.** Ngăn một request ID bị dùng lại để thực hiện nội dung khác.

**Yêu cầu chính xác.**

- ProposeChange phải liên kết request identity với toàn bộ nội dung và dấu kiểm tra nội dung bất biến.
- Cùng identity nhưng khác nội dung, store hoặc context phải bị từ chối trước khi có tác động.


<a id="swe-cfg-008"></a>
### SWE-CFG-008 — Tránh ghi đè thay đổi dựa trên phiên bản cũ

**Mục đích nghiệp vụ.** Bảo vệ thay đổi vừa được lưu trước yêu cầu sử dụng dữ liệu cũ.

**Yêu cầu chính xác.**

- expectedRevision là phiên bản cấu hình mà người gọi dựa vào khi tạo yêu cầu. Với yêu cầu mới, nó phải khớp global revision hiện tại của store, tức phiên bản của toàn bộ kho cấu hình.
- ConfigMgr phải kiểm tra phiên bản và ghi trong cùng transaction xử lý tuần tự. Không để một yêu cầu khác đổi phiên bản xen giữa hai bước; đây là điều kiện CAS.

**Giới hạn và xử lý lỗi.**

- Nếu phiên bản không khớp, phải báo CONFIG_CONFLICT và giữ nguyên desired, tức cấu hình đã lưu. Không ghi receipt của yêu cầu này thành COMMITTED.


<a id="swe-cfg-009"></a>
### SWE-CFG-009 — Lưu cấu hình và kết quả yêu cầu cùng nhau

**Mục đích nghiệp vụ.** Giúp phục hồi được cả cấu hình lẫn kết quả xử lý sau sự cố.

**Yêu cầu chính xác.**

- Một change set hợp lệ phải lưu bền vững toàn bộ thay đổi desired cùng operation receipt trong một commit nguyên tử.
- Sau phục hồi không được có một phần key hoặc một phần owner đã lưu còn phần khác chưa lưu.


<a id="swe-cfg-010"></a>
### SWE-CFG-010 — Chỉ coi cấu hình đã lưu là desired

**Mục đích nghiệp vụ.** Tránh báo cấu hình mới đã có hiệu lực trong kho trước khi ghi thành công.

**Yêu cầu chính xác.**

- Desired phải bằng bản cấu hình đã commit bền vững.
- Trước commit chỉ có candidate.

**Giới hạn và xử lý lỗi.**

- Khi đã xác định chắc chắn lỗi validation hoặc storage không commit, phải giữ bản cấu hình có thẩm quyền trước đó.


<a id="swe-cfg-011"></a>
### SWE-CFG-011 — Phân biệt phiên bản toàn kho và từng owner

**Mục đích nghiệp vụ.** Giúp owner nhận biết đúng thay đổi của mình qua restart và thay đổi của service khác.

**Yêu cầu chính xác.**

- store_id phải ổn định qua ConfigMgr restart.
- Global revision tăng mỗi commit. owner_target_revision và digest chỉ đổi cho owner có nội dung thay đổi.


<a id="swe-cfg-012"></a>
### SWE-CFG-012 — Trả lại kết quả khi gửi lại cùng yêu cầu

**Mục đích nghiệp vụ.** Tránh thực hiện và ghi một thao tác hai lần khi người gọi chưa nhận được phản hồi.

**Yêu cầu chính xác.**

- Nếu exact retry còn receipt, phải trả lại cùng receipt bất biến.
- không được tạo admission hoặc write-transaction thứ hai.

**Giới hạn và xử lý lỗi.**

- Nếu operation đang xử lý, retry chỉ tham gia chờ hoặc query operation đó.


<a id="swe-cfg-013"></a>
### SWE-CFG-013 — Phân biệt hạn nhận việc với hạn ghi disk

**Mục đích nghiệp vụ.** Tránh hứa hủy thay đổi chỉ vì người gọi đã hết thời gian chờ.

**Yêu cầu chính xác.**

- not_after chỉ giới hạn việc nhận operation mới.
- Operation chưa biết chỉ được xét admission trong store/clock hiện tại và trước not_after.
- Request hết hạn hoặc clock sai/chưa xác định không được nhận.
- receipt còn giữ vẫn query được.
- Operation đã nhận không tự rollback hoặc cancel khi deadline qua.


<a id="swe-cfg-014"></a>
### SWE-CFG-014 — Báo chưa rõ kết quả khi mất phản hồi

**Mục đích nghiệp vụ.** Giúp người gọi đối chiếu kết quả trước khi tạo thay đổi tiếp theo.

**Yêu cầu chính xác.**

- Mất reply, kết quả disk chưa xác định hoặc caller timeout sau admission phải được biểu diễn OUTCOME_UNKNOWN.
- Phải recovery/query cùng identity trước quyết định tiếp.
- không tìm thấy receipt chưa chứng minh rằng thao tác chưa commit.


<a id="swe-cfg-015"></a>
### SWE-CFG-015 — Xử lý lịch sử hết hạn mà không thực hiện lại mù quáng

**Mục đích nghiệp vụ.** Giữ giới hạn bộ nhớ mà vẫn tránh lặp lại thao tác cũ.

**Yêu cầu chính xác.**

- Phải báo rõ lịch sử/cache hết hạn.
- Một change mới cần đối chiếu trạng thái và expectedRevision mới.

**Giới hạn và xử lý lỗi.**

- Không được phát lại identity đã hết hạn hoặc xóa receipt còn hiệu lực/operation đang xử lý để nhận yêu cầu mới.


<a id="swe-cfg-016"></a>
### SWE-CFG-016 — Cấp đầy đủ cấu hình của một owner

**Mục đích nghiệp vụ.** Giúp owner quyết định áp dụng dựa trên cấu hình thực sự đang chạy.

**Yêu cầu chính xác.**

- Mỗi owner phải nhận full target snapshot bất biến.
- Phải so toàn bộ target với actual hiện tại đã được xác nhận, không chỉ so patch hoặc desired trước đó.


<a id="swe-cfg-017"></a>
### SWE-CFG-017 — Chờ restart nếu còn field cần restart

**Mục đích nghiệp vụ.** Tránh áp dụng một phần cấu hình khiến các field cùng owner không còn nhất quán.

**Yêu cầu chính xác.**

- HOT chỉ được báo APPLIED sau khi owner xác nhận actual.

**Giới hạn và xử lý lỗi.**

- Nếu bất kỳ field RESTART_REQUIRED nào còn khác actual, toàn bộ snapshot của owner phải WAIT_RESTART tới khi có cách kích hoạt an toàn đã khai báo.


<a id="swe-cfg-018"></a>
### SWE-CFG-018 — Giao restart cho đúng thành phần

**Mục đích nghiệp vụ.** Giữ ConfigMgr tập trung vào cấu hình và tránh khởi động lại hệ thống ngoài ý muốn.

**Yêu cầu chính xác.**

- ConfigMgr không được restart owner hoặc TCU.
- Kích hoạt cấu hình cần restart phải dùng generation owner mới hoặc cách tái khởi tạo tương đương restart đã được owner khai báo và review.
- không tùy tiện coi HOT reload là restart.


<a id="swe-cfg-019"></a>
### SWE-CFG-019 — Phân biệt khởi tạo mới và runtime chưa rõ

**Mục đích nghiệp vụ.** Cho phép service mới nhận cấu hình đầy đủ mà không né quy tắc restart của service đang chạy.

**Yêu cầu chính xác.**

- Owner NOT_INITIALIZED mới, đã xác thực, được khởi tạo lần đầu từ full desired rồi report.
- Với runtime đã tồn tại nhưng chưa rõ actual, phải đối chiếu lại trước khi chọn HOT hoặc báo actual.


<a id="swe-cfg-020"></a>
### SWE-CFG-020 — Chặn kích hoạt bản đã bị owner biết là cũ

**Mục đích nghiệp vụ.** Giảm nguy cơ owner áp dụng cấu hình lỗi thời khi có nhiều cập nhật gần nhau.

**Yêu cầu chính xác.**

- Owner phải xử lý kích hoạt cục bộ tuần tự và kiểm tra current instance cùng max-seen target fence ngay trước activation.
- Commit đồng thời mà owner chưa quan sát được không được mô tả là đã bị chặn bởi một cơ chế áp dụng nguyên tử xuyên process.


<a id="swe-cfg-021"></a>
### SWE-CFG-021 — Chỉ nhận báo cáo từ đúng owner và phiên

**Mục đích nghiệp vụ.** Tránh báo cáo giả, cũ hoặc sai thứ tự làm sai trạng thái áp dụng.

**Yêu cầu chính xác.**

- ReportApplied phải liên kết owner_instance, manager/reconcile session, report sequence tăng, phiên bản store/catalog và actual target/digest.
- Report giả, lỗi thời hoặc sequence lùi không được thay đổi hiểu biết hiện tại.


<a id="swe-cfg-022"></a>
### SWE-CFG-022 — Gắn kết quả với đúng bản cấu hình

**Mục đích nghiệp vụ.** Tránh lấy thành công hoặc thất bại của bản cũ để kết luận cho bản mới.

**Yêu cầu chính xác.**

- Report actual cũ từ phiên hiện hành đã xác thực chỉ được cập nhật sự thật runtime đó.

**Giới hạn và xử lý lỗi.**

- Không được đánh dấu target mới APPLIED hoặc APPLY_FAILED từ kết quả của target cũ.


<a id="swe-cfg-023"></a>
### SWE-CFG-023 — Hạ mức xác nhận khi mất kết nối

**Mục đích nghiệp vụ.** Giữ cấu hình bền vững nhưng không trình bày báo cáo cũ như trạng thái đang chạy hiện tại.

**Yêu cầu chính xác.**

- ConfigMgr restart, session disconnect hoặc owner stop phải làm mất current LIVE.
- Giữ report cuối là HISTORICAL và current UNKNOWN tới khi đối chiếu lại có xác thực.
- không làm mất durable desired hoặc receipt.


<a id="swe-cfg-024"></a>
### SWE-CFG-024 — Theo dõi riêng kết quả từng owner

**Mục đích nghiệp vụ.** Cho phép nhìn rõ phần đã áp dụng và phần còn chờ trong một thay đổi nhiều service.

**Yêu cầu chính xác.**

- Commit nhiều owner phải công bố kết quả từng owner.
- summary là PARTIAL khi mới có một phần được xác nhận áp dụng.

**Giới hạn và xử lý lỗi.**

- Không có transaction kích hoạt hoặc tự rollback toàn hệ thống.


<a id="swe-cfg-025"></a>
### SWE-CFG-025 — Phân biệt lỗi áp dụng với actual chưa rõ

**Mục đích nghiệp vụ.** Tránh báo cấu hình cũ vẫn chạy khi thay đổi đã gây tác động một phần.

**Yêu cầu chính xác.**

- Phải tách lý do activation failure khỏi mức xác nhận actual.
- tác động một phần hoặc chưa rõ phải giữ history và current UNKNOWN.

**Giới hạn và xử lý lỗi.**

- Chỉ được giữ old actual LIVE nếu owner xác nhận runtime chưa đổi.


<a id="swe-cfg-026"></a>
### SWE-CFG-026 — Khởi tạo R0 bằng quyền cấp phát riêng

**Mục đích nghiệp vụ.** Giúp hệ thống khởi động mà vẫn phân biệt máy mới với kho cấu hình đã mất.

**Yêu cầu chính xác.**

- R0 defaults chỉ được tạo nguyên tử trong context fresh-install/provisioning đã xác thực, trước normal workload, có source DEFAULTS và version rõ.
- không dùng ProposeChange thường làm đường vượt bootstrap.

**Giới hạn và xử lý lỗi.**

- Không đợi Lifecycle RUNNING để tạo cấu hình Lifecycle cần đọc.
- Chỉ thiếu file chưa chứng minh fresh install.


<a id="swe-cfg-027"></a>
### SWE-CFG-027 — Giữ lỗi kho cấu hình hiển thị rõ

**Mục đích nghiệp vụ.** Tránh thay cấu hình đã mất hoặc hỏng bằng defaults mà người dùng không biết.

**Yêu cầu chính xác.**

- Store hiện hữu bị corrupt/missing hoặc schema/catalog không hỗ trợ phải báo NOT_READY kèm reason và giữ bằng chứng phục hồi.
- bootstrap thất bại không được báo PERSISTED.

**Giới hạn và xử lý lỗi.**

- Không âm thầm fallback defaults/endpoint.


<a id="swe-cfg-028"></a>
### SWE-CFG-028 — Quản lý tham chiếu secret thay cho giá trị secret

**Mục đích nghiệp vụ.** Giảm nguy cơ lộ thông tin nhạy cảm qua API và log.

**Yêu cầu chính xác.**

- Chỉ lưu/hiển thị secret reference hoặc bản che thông tin.
- Owner tự resolve secret.
- Reference thiếu hoặc bị từ chối phải có activation reason.
- không gửi secret plaintext qua Config API hoặc log.


<a id="swe-cfg-029"></a>
### SWE-CFG-029 — Khôi phục giá trị cũ bằng thay đổi mới

**Mục đích nghiệp vụ.** Giữ lịch sử và bảo vệ thay đổi đồng thời khi người dùng muốn quay lại cấu hình trước.

**Yêu cầu chính xác.**

- Operator rollback phải là change set mới qua validation, CAS và persistence.
- Revision không giảm.
- không tự hoàn tác tác động bên ngoài hoặc rollback owner khác.


<a id="swe-cfg-030"></a>
### SWE-CFG-030 — Giữ cố định chính sách của công việc đang chạy

**Mục đích nghiệp vụ.** Tránh thay đổi cấu hình làm kéo dài quyền hoạt động hoặc hạn dừng đã cam kết.

**Yêu cầu chính xác.**

- Owner spec quyết định job/config pins.
- Config hoặc restart không được reset Power hold/epoch budgets, hay manifest/deadline/admission latch đã giữ cố định của Lifecycle.


<a id="swe-cfg-031"></a>
### SWE-CFG-031 — Ngừng nhận thay đổi khi hệ thống đang dừng

**Mục đích nghiệp vụ.** Cho phép đọc và tra cứu kết quả trong lúc giới hạn công việc mới.

**Yêu cầu chính xác.**

- Sau khi quan sát Lifecycle STOPPING hoặc authority UNKNOWN, phải từ chối mutation mới.
- Read, validate và query vẫn được phép.
- commit đã nhận có thể hoàn tất hoặc UNKNOWN trong stop budget.


<a id="swe-cfg-032"></a>
### SWE-CFG-032 — Giới hạn hàng đợi và lịch sử

**Mục đích nghiệp vụ.** Ngăn request hoặc client chậm làm tài nguyên tăng vô hạn.

**Yêu cầu chính xác.**

- Queues, payloads, history, storage và observers phải hữu hạn theo profile đã review.
- không queue vô hạn hoặc xóa receipt sớm.

**Giới hạn và xử lý lỗi.**

- Khi đầy phải từ chối trước admission/effect.


<a id="swe-cfg-033"></a>
### SWE-CFG-033 — Cho đọc đồng thời desired và actual

**Mục đích nghiệp vụ.** Giúp CLI biết đang muốn dùng cấu hình nào và service đã xác nhận bản nào.

**Yêu cầu chính xác.**

- Read/observe phải trả phiên bản nhất quán, target/actual không nhạy cảm, mức xác nhận, reason, age, source và partial summary.
- Reconnect phải đồng bộ full current snapshot.
- event không phải apply ACK, desired không thay actual.


<a id="swe-cfg-034"></a>
### SWE-CFG-034 — Từ chối reset hoặc migration chưa hỗ trợ

**Mục đích nghiệp vụ.** Tránh tạo kho mới ngầm để che mất dữ liệu hoặc khác phiên bản.

**Yêu cầu chính xác.**

- Factory reset, store restore và migration ngoài deployed v1 được hỗ trợ phải trả rõ UNSUPPORTED hoặc STORE_NOT_READY.

**Giới hạn và xử lý lỗi.**

- Không tạo lineage/R0 ngầm.


<a id="swe-cfg-035"></a>
### SWE-CFG-035 — Yêu cầu owner thật nhận contract rõ ràng

**Mục đích nghiệp vụ.** Tránh lấy fixture làm bằng chứng service sản phẩm đã hỗ trợ cấu hình.

**Yêu cầu chính xác.**

- Catalog tham chiếu và tên test-owner không tự trở thành app adoption.
- Mỗi real owner phải chốt schema, business/cross-field checks và job/restart/effect contract trước implementation liên quan.


<a id="swe-cfg-036"></a>
### SWE-CFG-036 — Ghi bằng chứng đúng phạm vi kiểm chứng

**Mục đích nghiệp vụ.** Giúp phân biệt chất lượng tài liệu với hành vi đã được chạy thử.

**Yêu cầu chính xác.**

- Kiểm chứng restart/recovery/fault phải lưu chính xác software/catalog/store revisions, môi trường và quan sát.
- Spec hoặc static review không được ghi product Pass hoặc chứng minh BBB feasibility.


<details>
<summary>Truy vết nguồn yêu cầu và hồ sơ kiểm chứng hiện có</summary>

| Mã yêu cầu | System parent | Verification |
|---|---|---|
| [SWE-CFG-001](#swe-cfg-001) | SYS-CFM-001/008; SYS-CFG-001 | VCFG-01/27 |
| [SWE-CFG-002](#swe-cfg-002) | SYS-CFM-001; SYS-CFG-002/006 | VCFG-01/02 |
| [SWE-CFG-003](#swe-cfg-003) | SYS-CFM-001; SYS-CFG-002 | VCFG-02/03 |
| [SWE-CFG-004](#swe-cfg-004) | SYS-CFM-001/008; SYS-CFG-003 | VCFG-03/30 |
| [SWE-CFG-005](#swe-cfg-005) | SYS-CFM-001/006; SYS-CFG-002/005 | VCFG-04 |
| [SWE-CFG-006](#swe-cfg-006) | SYS-CFM-003/005/007; SYS-CFG-001 | VCFG-05 |
| [SWE-CFG-007](#swe-cfg-007) | SYS-CFM-003; SYS-CFG-003 | VCFG-06/07 |
| [SWE-CFG-008](#swe-cfg-008) | SYS-CFM-002/003; SYS-CFG-003 | VCFG-08 |
| [SWE-CFG-009](#swe-cfg-009) | SYS-CFM-002; SYS-CFG-004/005 | VCFG-09/10 |
| [SWE-CFG-010](#swe-cfg-010) | SYS-CFM-002/006; SYS-CFG-004 | VCFG-03/09/11 |
| [SWE-CFG-011](#swe-cfg-011) | SYS-CFM-002; SYS-CFG-001/003 | VCFG-12/13 |
| [SWE-CFG-012](#swe-cfg-012) | SYS-CFM-003; SYS-CFG-003 | VCFG-14/15 |
| [SWE-CFG-013](#swe-cfg-013) | SYS-CFM-003; SYS-CFG-003/004 | VCFG-16 |
| [SWE-CFG-014](#swe-cfg-014) | SYS-CFM-003/006; SYS-CFG-004 | VCFG-10/14/17 |
| [SWE-CFG-015](#swe-cfg-015) | SYS-CFM-003/008; SYS-CFG-003 | VCFG-17/18 |
| [SWE-CFG-016](#swe-cfg-016) | SYS-CFM-004; SYS-CFG-002/004/005 | VCFG-19/20 |
| [SWE-CFG-017](#swe-cfg-017) | SYS-CFM-004; SYS-CFG-004/007 | VCFG-19/20/21 |
| [SWE-CFG-018](#swe-cfg-018) | SYS-CFM-004/007; SYS-CFG-007 | VCFG-21/29 |
| [SWE-CFG-019](#swe-cfg-019) | SYS-CFM-004/005/006; SYS-CFG-004/006 | VCFG-22 |
| [SWE-CFG-020](#swe-cfg-020) | SYS-CFM-004/005; SYS-CFG-005 | VCFG-23 |
| [SWE-CFG-021](#swe-cfg-021) | SYS-CFM-005; SYS-CFG-001/004 | VCFG-24/25 |
| [SWE-CFG-022](#swe-cfg-022) | SYS-CFM-005; SYS-CFG-004/005 | VCFG-24 |
| [SWE-CFG-023](#swe-cfg-023) | SYS-CFM-005/006; SYS-CFG-001/004 | VCFG-13/25/26 |
| [SWE-CFG-024](#swe-cfg-024) | SYS-CFM-004/005; SYS-CFG-005 | VCFG-27 |
| [SWE-CFG-025](#swe-cfg-025) | SYS-CFM-004/005; SYS-CFG-004 | VCFG-28/29 |
| [SWE-CFG-026](#swe-cfg-026) | SYS-CFM-001/006; SYS-CFG-006 | VCFG-31 |
| [SWE-CFG-027](#swe-cfg-027) | SYS-CFM-006; SYS-CFG-006 | VCFG-11/32 |
| [SWE-CFG-028](#swe-cfg-028) | SYS-CFM-007; SYS-CFG-001/007 | VCFG-05/29 |
| [SWE-CFG-029](#swe-cfg-029) | SYS-CFM-007; SYS-CFG-003/005 | VCFG-33 |
| [SWE-CFG-030](#swe-cfg-030) | SYS-CFM-007; SYS-CFG-005/007 | VCFG-34 |
| [SWE-CFG-031](#swe-cfg-031) | SYS-CFM-008; SYS-CFG-004/005 | VCFG-35 |
| [SWE-CFG-032](#swe-cfg-032) | SYS-CFM-008; SYS-CFG-003/004 | VCFG-18/36 |
| [SWE-CFG-033](#swe-cfg-033) | SYS-CFM-005/008; SYS-CFG-001 | VCFG-01/25/36 |
| [SWE-CFG-034](#swe-cfg-034) | SYS-CFM-006/008; SYS-CFG-006 | VCFG-32/37 |
| [SWE-CFG-035](#swe-cfg-035) | SYS-CFM-001/007/008; SYS-CFG-002/005 | VCFG-38 |
| [SWE-CFG-036](#swe-cfg-036) | SYS-CFM-006/008; SYS-CFG-004/006 | VCFG-09/10/13/30 |

</details>


## 5. Recovery, initialization và activation

Trusted deployment catalogue có đủ local defaults/type/cross-field rules để ConfigMgr tự init control interface, không cần owner online rồi owner lại đợi ConfigMgr.
Fresh-install authority là provisioning/operator context được xác thực; ownership và durable marker chống mất-store phải chốt tại CP-002 trước code.
V1 chọn explicit pre-start provisioning để tạo R0 trước normal TCU workload activation. Lifecycle có thể đọc committed config để self-init; ordinary ProposeChange vẫn chặn khi gate UNKNOWN/STOPPING. Bootstrap chỉ tạo store mới được cấp quyền với deployed defaults, không phải đường ghi arbitrary patch hoặc reset existing lineage.
File/path trống, rename hoặc config record không đọc được không cho phép suy ra máy mới; previously-initialized lineage mất store phải STORE_NOT_READY.
Bootstrap ghi store_id, schema/catalog/defaults version, source DEFAULTS, R0 và initial owner targets cùng atomic durable state; fail thì NOT_READY.
Normal restart đọc/recover cùng store và receipts trước nhận mutation; không nâng global revision chỉ vì process restart.
Store/canonical-format recovery chưa xác định phải fail closed cho mutation; read/error/query vẫn trả reason, không invent authoritative desired mới.
Đổi catalog không hỗ trợ, restore hoặc reset là unsupported v1; policy cấp store_id mới/migration phải thay đổi được review, không reuse lineage để che regression.

Owner fresh generation phải khai báo NOT_INITIALIZED qua authenticated reconcile; cold initialization full desired là đường hợp lệ cho RESTART_REQUIRED fields.
Owner đang chạy nhưng ConfigMgr mất knowledge phải báo runtime fact, không được tự nhận fresh cold-start để né restart policy.
Nếu current baseline LIVE: full target diff có restart field => WAIT_RESTART cho cả snapshot; chỉ HOT differences mới xét owner HOT policy.
Ví dụ R1 đổi MQTT endpoint, R2 patch publish interval: so R2 với current runtime thấy endpoint vẫn khác, do đó R2 vẫn WAIT_RESTART.
Một owner switch không chứng minh owner khác đã switch; ConfigMgr không giữ global apply lock hoặc rollback owner đã chạy khi owner khác lỗi.
Failure trước activation có thể giữ confirmed old actual; failure giữa partial effects phải UNKNOWN tới owner reconcile, không khẳng định runtime unchanged.
Service readiness/remote endpoint health độc lập với config APPLIED; owner contract phải định nghĩa khi local activation được xác nhận, không hứa remote Internet khỏe.

## 6. Semantic errors

Tên dưới đây mô tả semantic outcome; wire encoding/IDL tại CP-003. Error có request identity nếu hợp lệ, owner/key path an toàn và reason không chứa secret.

| Error / outcome | Ngữ nghĩa và effect |
|---|---|
| INVALID_REQUEST / UNKNOWN_KEY / TYPE_RANGE_ERROR / CROSS_FIELD_ERROR | Reject toàn candidate; không partial persist/apply |
| AUTH_DENIED / OWNER_IDENTITY_MISMATCH | Caller thiếu quyền hoặc owner/session không được bind; không mutation |
| CATALOG_UNSUPPORTED / OWNER_VALIDATION_REQUIRED | Schema không hỗ trợ hoặc cần owner validation; pending phải explicit, chưa là desired |
| CONFIG_CONFLICT / REQUEST_CONFLICT / STORE_MISMATCH | CAS mismatch / cùng ID khác immutable content / sai lineage; không silent overwrite |
| ADMISSION_EXPIRED / CLOCK_DOMAIN_MISMATCH | Unknown operation không được admission mới; retained receipt query không tạo effect |
| CONFIG_BUSY / RESULT_CAPACITY / STORAGE_CAPACITY | Pre-admission resource rejection; không evict in-flight/unexpired operation |
| STORAGE_FAILED / STORE_NOT_READY / OUTCOME_UNKNOWN | Chỉ STORAGE_FAILED khi no-commit đã xác định; uncertainty cần recovery/query, không suy rollback |
| HISTORY_EXPIRED / RESULT_NOT_KNOWN | Không có đủ retained evidence; không chứng minh no commit, không blind retry mutation |
| RECONCILE_REQUIRED / STALE_REPORT / SECRET_REFERENCE_UNAVAILABLE | Knowledge/session hoặc owner activation reason; không sửa desired thành config khác |
| STOPPING / LIFECYCLE_AUTHORITY_UNKNOWN / UNSUPPORTED | New admission bị chặn hoặc reset/restore/migration không hỗ trợ; read/query độc lập |

## 7. Proposed finite learning profile — chưa accepted/chưa đo

Các giới hạn này là proposal để review/fault injection, không phải số đo BBB hoặc user requirement mới. CP-001/004 phải đóng trước affected code.

| Tài nguyên | Engineering proposal và overflow rule |
|---|---|
| Catalogue / change | Tối đa 64 keys, 16 owners; 16 patched keys/request; encoded request và full observed config snapshot mỗi loại <=64KiB, kiểm tra cả byte/key count; accounting gồm desired/actual references và non-sensitive values |
| Mutation work | 16 queued +1 in-flight; queue payload tổng <=1MiB, in-flight payload <=64KiB; queue-full reject trước admission, queued deadline hết thì không admit |
| Durable receipt history | <=256 entries, <=2KiB/entry; giữ tối thiểu 120s theo monotonic trong cùng boot từ terminal commit; persisted history qua manager restart |
| Receipt reservation | Reserve slot/bytes trước admit; in-flight không bị evict/expire, complete receipt giữ đủ retention; cache-full reject new operation, exact retry/query không cần slot mới |
| Private durable store | Tổng budget đề xuất <=1MiB kể cả metadata/snapshot/receipts và transient persistence footprint; backend/compaction feasibility phải chứng minh, không vượt quota ngầm |
| Observers | <=8; mỗi observer một latest-state snapshot <=64KiB + <=2KiB metadata; coalesce hoặc disconnect/resync, không xếp mọi event |
| Time | Simple validation target <=1s tại standard load là draft hiện có; owner offline có thể pending vô thời hạn có status, không hứa bounded end-to-end activation |

Sau boot khác, receipt còn giữ chỉ chứng minh historical outcome; unknown old-clock envelope không được admission. Retention/compaction qua boot cần CP-002 xác nhận, không tự tính age bằng UTC.
History hết hạn không cho phép mutate lại cùng expired identity; operator reconcile desired/actual rồi tạo request mới với current expectedRevision nếu vẫn cần change.
Byte accounting gồm immutable envelope, canonical values/digest và status metadata; limits không chỉ đếm objects. Không chọn thread count hoặc DB để giả chứng minh budget.
Lifecycle stop không đợi owner apply/restart; ConfigMgr dừng admission khi biết STOPPING và báo commit evidence/UNKNOWN đúng, không hứa fsync hoàn tất trong 5 s.

## 8. Verification scenarios — procedures only, toàn bộ NOT RUN

| Case | Procedure / expected observations |
|---|---|
| VCFG-01 | Startup thiếu broker/owner; GetCatalog/GetConfig/Observe trả local schema/status/default source và owner UNKNOWN, không startup cycle; khi LIVE hiển thị đúng actual non-sensitive values, không lấy desired thay |
| VCFG-02 | Unknown key, wrong type, bounds, cross-field invalid; reject toàn change, existing target/actual không đổi |
| VCFG-03 | Một patch nhiều fields có một invalid; ValidateChange không reserve/CAS, không partial persist; đo simple-validation target riêng |
| VCFG-04 | Owner offline: static-valid candidate được persist; owner-dependent check thiếu thì VALIDATION_PENDING/reject, không giả validated |
| VCFG-05 | Unauthorized mutation/foreign ReportApplied và secret-pattern scan CLI/log/error; không effect hoặc plaintext |
| VCFG-06 | Retry cùng ID nhưng patch/expectedRevision/not_after/catalog/principal khác; REQUEST_CONFLICT hoặc auth rejection trước effect |
| VCFG-07 | Sai store_id hoặc unknown old boot/clock; reject new admission; retained historical query không mutation |
| VCFG-08 | Hai CLI cùng expectedRevision: đúng một commit, CLI còn lại CONFIG_CONFLICT; không lost update |
| VCFG-09 | Disk full/quota trước và trong commit; chỉ trả no-commit failure sau xác nhận; target+receipt atomic, không ghi partial owner |
| VCFG-10 | Crash tại prepare/write/flush/commit/reply boundaries; recover nguyên snapshot+receipt hoặc old state, uncertain explicit; rename chưa là durability evidence |
| VCFG-11 | Bootstrap persistence failure và normal storage I/O uncertainty; không PERSISTED/default fallback; NOT_READY/recovery rõ |
| VCFG-12 | Chỉ đổi Connectivity; global revision tăng, Telemetry target revision/digest không đổi |
| VCFG-13 | Config restart sau commit; same store/revision/receipt, actual UNKNOWN + historical report tới fresh reconcile |
| VCFG-14 | Drop reply sau durable commit rồi manager restart và exact retry; một receipt/revision, query trả cùng pinned target set |
| VCFG-15 | Retry khi operation còn queued/in-flight; join/query một operation, không parallel admission/second commit |
| VCFG-16 | Queue tới not_after; chưa admit thì expire. Admit trước deadline rồi delay fsync/reply qua deadline: UNKNOWN hoặc eventual receipt, không rollback promise |
| VCFG-17 | Receipt hết retention/không có history và delayed retry; absence không proof no effect; expired identity không tạo revision mới |
| VCFG-18 | Fill queue/receipt capacity, giữ in-flight qua retention; reject new operation, không early eviction, retained retry vẫn query được |
| VCFG-19 | HOT Telemetry period/Connectivity preference; CLI chỉ APPLIED sau confirmed actual và quan sát timer/route fixture thực sự đổi |
| VCFG-20 | R1 endpoint RESTART pending rồi R2 HOT interval cùng owner; full-current-actual diff vẫn WAIT_RESTART, không áp endpoint qua HOT patch |
| VCFG-21 | Mixed HOT+RESTART same owner; cả snapshot chờ explicit safe restart/reinitialize; generation/report đúng mới APPLIED, không TCU restart |
| VCFG-22 | Fresh NOT_INITIALIZED owner cold-init full target; unknown existing runtime phải reconcile, không kẹt cold-start hoặc bypass restart |
| VCFG-23 | Owner thấy R2 trước local activation R1: fence chặn R1. R2 commit chưa tới owner: R1 có thể activate, report actual cũ và desired R2 pending |
| VCFG-24 | Late old-target report với new seq/current session chỉ đổi actual fact; lower seq/old-session drop, không mark target mới APPLIED/APPLY_FAILED |
| VCFG-25 | Disconnect/reconnect/manager-instance replacement/queued old reports; historical giữ nguyên, LIVE chỉ sau authenticated full reconcile |
| VCFG-26 | Owner stop/instance replacement khi target từng APPLIED; current UNKNOWN, old historical không chứng minh current runtime |
| VCFG-27 | Một commit ba owners: một HOT applied, một offline, một WAIT_RESTART; summary PARTIAL theo pinned refs, không automatic rollback |
| VCFG-28 | Prepare failure giữ confirmed old runtime; riêng partial-effect activation failure phải UNKNOWN, không giả atomic external undo |
| VCFG-29 | Missing/denied secret ref: owner reason, no plaintext/no endpoint fallback; old actual chỉ LIVE nếu owner xác nhận, fresh owner NOT_READY |
| VCFG-30 | Standard load trên actual environment: validation/status/byte/RSS/CPU observations; chưa có số đo thì NOT RUN, không claim feasibility |
| VCFG-31 | Authenticated pre-start fresh provisioning bootstrap R0/defaults/source atomically trước Lifecycle RUNNING; Lifecycle đọc được R0 để self-init, ordinary mutation khi gate UNKNOWN vẫn bị chặn; empty path đơn thuần không được bootstrap |
| VCFG-32 | Existing initialized store mất file/corrupt hoặc unsupported catalog; fail closed, không R0/reset/fallback endpoint |
| VCFG-33 | Operator chọn old values làm change mới; new global revision và normal CAS/apply, không undo external side effect/owner khác |
| VCFG-34 | Running job pin, active Power hold/epoch, Lifecycle stop manifest/deadline; config/restart không reset scope/budget/latch |
| VCFG-35 | Observe STOPPING/UNKNOWN rồi new mutation, read/query và admitted slow commit; reject new, không fake 5s fsync hoặc kéo dài stop |
| VCFG-36 | Oversized bytes, slow/full observer, notification gaps; bounded reject/coalesce/disconnect và full resync, không unbounded event queue |
| VCFG-37 | Request factory reset/restore/migration; explicit UNSUPPORTED, same durable lineage không silent R0 |
| VCFG-38 | Inspect every real owner adoption record; fixture không tự chứng minh Telemetry/MQTT/Connectivity app requirements hoặc jobs/restart safety |

## 9. Traceability, gates và review status

Nguồn SYS-CFM-001..008 được giữ trong bảng truy vết thu gọn sau các yêu cầu. SYS-CFG-001..007 vẫn là các parent cụ thể; không bị bỏ hoặc đổi nghĩa bởi việc biên tập cách đọc.
[Power SWE-PWR-027](power-manager-requirements.md) và [Lifecycle SWE-LCM-029](lifecycle-manager-requirements.md) giữ owner-pinned policy/scope/deadline; CONFIG-OWNER-1 không thay contract stop.

| Gate | Owner / resolution trước affected implementation |
|---|---|
| CP-001 | User + Customer review whole-owner tradeoff, reference catalog và mọi proposed numerical limits; agent agreement không là user acceptance |
| CP-002 | Architect + Developer: atomic durable store/config+receipt, canonical storage/digests, crash recovery, provisioning authority/marker, quota/compaction và history qua boot |
| CP-003 | Architect + Developer: IPC/auth principal/store/content binding, manager/reconcile/owner identities, monotonic sequence, local fencing và admission/commit markers |
| CP-004 | Developer + platform: finite byte budgets, actual Ubuntu/kernel inventory, standard-load validation/status target và measured capacity; không bound owner-offline apply |
| CP-005 | User + Architect: catalog deployment compatibility; restore/reset/migration unsupported v1, cần explicit scoped change trước enable |
| CP-006 | Từng owner + Architect: real-key adoption, job pins, safe cold-start/restart-equivalent path, local config-switch/effect-failure semantics; Power/Lifecycle invariants giữ nguyên |

Peer-agent document review: [review artifact](../verification/configuration-manager-review.md), ghi đúng reviewer/status khi có; author self-check không thay peer review hoặc independent automotive assessment.
Product tests, disk-crash guarantees, runtime fences, BBB performance và hardware behavior: **NOT RUN**. Chưa đủ điều kiện tuyên bố SWE.1 baseline hoặc ready-to-code.
