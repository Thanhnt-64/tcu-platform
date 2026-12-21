# LifecycleMgr — Customer / Software Architect / Developer

Ngày: 2026-11-24, Asia/Saigon. Status: thảo luận để tạo engineering draft; không phải user baseline, product verification hoặc automotive assessment.

Tiếp tục workflow ba vai đã dùng với PowerMgr. Root điều phối và hiển thị nguyên các phát biểu công khai; Customer là vai mô phỏng, không thay user chấp thuận yêu cầu mới. Các câu dưới đây là lời trao đổi của vai, không phải suy luận nội bộ. Chỉ lưu một transcript cho milestone, không tạo journal mỗi push.

Inputs: [handoff](../../project/next-session.md), [platform requirements](../../sys2/platform-requirements.md), [PowerMgr SRS](../../swe1/power-manager-requirements.md), [SYS.3 lifecycle](../../sys3/diagrams/lifecycle.puml). Ubuntu; mỗi business service một process; external input và power effects giả lập. Không thay driver, suspend, reboot hoặc cắt nguồn BBB.

## Customer — Vòng 1: Các tình huống LifecycleMgr phải xử lý

Trong vai Customer mô phỏng, tôi ưu tiên điều khiển local, trạng thái giải thích được và dừng hữu hạn. Ràng buộc user: mọi input/tác động ngoài đều giả lập; mỗi business service một process. Các mốc 10s/5s và policy giữ last-known hiện là engineering draft, chưa phải user acceptance.

1. **Startup thiếu PowerMgr hoặc cloud:** CLI phải trả trạng thái trong 10s, chỉ rõ dependency nào thiếu. Chưa từng biết ignition thì STANDBY; cloud lỗi không chặn chức năng local độc lập. Architect hãy phân biệt lifecycle, readiness và health; Developer hãy nêu bằng chứng quan sát để tránh báo RUNNING khiến operator hiểu nhầm mọi capability đã READY.

2. **Ignition OFF khi diagnostic đang bận:** tôi muốn thấy PARKED và công việc đang chạy được giải thích riêng. OFF không tự trở thành software stop. Hold/idle của PowerMgr là proposal; hold không được kéo dài explicit stop. Architect hãy giải thích giới hạn khi grant đến muộn sau lúc Lifecycle bắt đầu dừng; Developer chỉ ra capability ngăn công việc mới bằng context nào.

3. **Explicit stop có service treo:** cần thấy PREPARING_STOP, admission đóng, kết quả lưu thành công và forced-stop reason nếu quá hạn. Tôi không chấp nhận gọi dữ liệu durable chỉ vì đã gửi yêu cầu flush. Ai quan sát được STOPPED sau khi LifecycleMgr cũng thoát? Developer hãy đề xuất bằng chứng và giới hạn của bằng chứng đó.

4. **LifecycleMgr crash/restart giữa stop:** đây là điểm tôi muốn hai vai phản biện: ai enforce tổng 5s khi chính coordinator chết? Restart có vô tình mở lại admission hoặc cấp thêm thời gian không? Architect hãy đề xuất quan hệ với supervision của systemd/OS và contract PowerMgr về generation/revision, UNKNOWN, resync. Developer hãy đưa scenario kiểm chứng; tránh coi gate truyền giữa các process là chuyển trạng thái đồng thời toàn hệ thống.

## Software Architect — Vòng 1: Tách điều phối nghiệp vụ khỏi supervision

Tôi đề xuất giữ ba trách nhiệm: PowerMgr sở hữu nguồn/ignition; LifecycleMgr sở hữu operating context và điều phối stop; systemd/OS supervision sở hữu trạng thái process và cưỡng chế dừng. Đây là phương án để review, chưa phải quyết định user.

**Startup không đợi toàn hệ thống READY.** LifecycleMgr cung cấp status local dù thiếu Power hoặc cloud. Khi khởi tạo tài nguyên của chính nó xong mà chưa biết ignition thì công bố STANDBY. RUNNING của một process, readiness của capability và health là ba thuộc tính riêng. Stop gate RUNNING chỉ có nghĩa “chưa có stop được chốt”, không có nghĩa mọi app sẵn sàng.

**OFF chỉ dẫn tới PARKED.** Nó không tự yêu cầu dừng diagnostic. Khi ignition mất tin cậy, Lifecycle giữ last-known mode với `ignition_authoritative=false`; app quyết định eligibility của nghiệp vụ mình.

Điểm tôi phản biện mạnh là **không giao toàn bộ deadline stop cho coordinator có thể chết**. Trước khi báo ACCEPTED, stop intent phải được supervisor bên ngoài nhóm workload ghi nhận, gồm scope, stop identity và deadline monotonic cố định. Lifecycle restart phải đọc lại intent này; không mở admission hoặc cấp lại 5 giây. Supervisor có thể là systemd kết hợp test fixture, chưa cần thêm business daemon.

Lifecycle công bố PREPARING_STOP và gate STOPPING; mỗi owner đóng admission khi quan sát được context. Đây không phải thay đổi nguyên tử giữa các process. Hold cấp trước khi PowerMgr nhận gate vẫn không kéo dài stop.

**STOPPED cần bằng chứng từ supervisor** sau khi các process trong scope đã thoát, kể cả LifecycleMgr. CLI observer nằm ngoài scope có thể đọc kết quả; không hứa event cuối từ service đã chết. Stop acknowledgement hay flush request cũng không chứng minh dữ liệu durable.

Developer hãy phản biện hai điểm: supervisor nhận intent nhưng reply bị mất thì retry thế nào; và nếu process chưa thoát sau cưỡng chế thì báo gì? Mốc 5 giây vẫn là target SYS.2 cần kiểm chứng; không được coi “đã gửi kill” là bằng chứng mọi process đã dừng.

## Developer — Vòng 1: Deadline phải sống lâu hơn coordinator

Tôi triển khai được hướng này, nhưng cần khóa rõ điểm chấp nhận stop: **supervisor ghi nhận intent thành công mới được báo ACCEPTED**. Intent cần có operation ID, scope/config revision, danh sách participant và deadline monotonic cố định. Admission phải có timeout riêng hữu hạn; không được đợi vô hạn rồi mới bắt đầu tính 5 giây.

Nếu mất reply, caller query/retry **cùng operation ID và payload**. Trong cùng scope đang dừng, request khác cũng không tạo thêm deadline. Không tìm thấy kết quả ở LifecycleMgr sau restart chưa chứng minh stop chưa được chấp nhận: phải đối chiếu supervisor.

Tôi đề xuất profile học tập: **4 giây cleanup và 1 giây dự phòng cưỡng chế**, cùng nằm trong tổng 5 giây; đây là default cần review. Dừng consumer trước, giữ provider cần thiết cho cleanup tới khi consumer quiesced; danh sách dependency cụ thể để thiết kế sau. Flush acknowledgement chỉ chứng minh điều owner thực sự xác nhận, không tự thành durable.

Nếu chưa xác nhận mọi process đã thoát, báo **STOP_INCOMPLETE** cùng participant chưa xác định; phân biệt “đã yêu cầu cưỡng chế” với “đã quan sát process thoát”. Scope phải được chốt, nhận diện process instance/cgroup để tránh nhầm PID tái sử dụng. Restart/start bình thường trong scope bị chặn khi stop đã chốt; phục hồi coordinator, nếu cho phép, chỉ để tiếp tục cùng intent.

Bốn ca cần kiểm chứng:

1. Kill LifecycleMgr tại giây 2: supervisor vẫn giữ deadline gốc.
2. Mất reply sau acceptance: retry không tạo stop mới.
3. Service treo: không cộng thêm 5 giây cho từng service.
4. Hết deadline mà thiếu bằng chứng exit: không báo STOPPED.

Supervisor chưa xác định thì gate chưa được RUNNING; API đọc status vẫn hoạt động. Gate UNKNOWN cũng không cấm owner release hold theo contract PowerMgr.

Customer có chấp nhận **stop không hủy được sau acceptance**, và **STOP_INCOMPLETE thay cho thành công giả** khi chưa xác nhận exit không? Các yêu cầu này chưa phải user acceptance; product tests vẫn NOT RUN.

## Customer — Vòng 2: Chọn phạm vi và kết quả stop

Ở vai Customer mô phỏng, tôi ủng hộ proposal stop không thể hủy sau ACCEPTED và báo STOP_INCOMPLETE khi chưa xác nhận tất cả process đã thoát. Đây là ý kiến review của vai mô phỏng, chưa phải user acceptance.

Với profile v1, tôi đề xuất scope là toàn bộ TCU workloads đã cấu hình trong nhóm được supervisor quản lý. BBB OS, SSH, supervisor và CLI/observer bên ngoài nhóm tiếp tục hoạt động. Khả năng hủy stop để phiên sau; ignition ON trở lại cũng không hủy stop đã nhận.

Tôi chấp nhận thêm công sức cho cơ chế enforce nằm ngoài workload group, vì deadline phải còn hiệu lực khi LifecycleMgr chết. Architect và Developer cần chỉ rõ trách nhiệm, bằng chứng completion và giới hạn khi chính supervisor lỗi. Không xác nhận được exit thì phải giữ kết quả chưa hoàn tất. Chia 4s cleanup và 1s enforcement vẫn là default đề xuất, cần kiểm chứng.

Acceptance scenario tôi muốn: nhận stop khi ignition OFF, sau đó ignition ON và LifecycleMgr crash/restart. CLI bên ngoài phải thấy cùng stop ID và deadline ban đầu; admission vẫn đóng, restart workload thông thường vẫn bị chặn, không cấp lại 5s.

Thêm fault HealthMgr ngừng phản hồi: stop vẫn dùng manifest process instance đã chốt, không chờ health report vô hạn. Kết quả phải phân biệt graceful exit, forced termination và chưa xác nhận exit; không suy từ process đã thoát thành dữ liệu đã durable.

## Software Architect — Vòng 2: Đề xuất contract Lifecycle–Power và stop

Tôi tiếp nhận lựa chọn của Customer: stop không hủy; ignition ON không mở lại admission. Scope là manifest workload TCU đã cấu hình, loại OS, SSH, supervisor và CLI observer. HealthMgr mất kết nối không thay đổi manifest.

**Gate v1** gồm `contract_version`, `boot_id/clock_id`, `lc_generation`, `revision`, `supervisor_generation`, `scope_id`, `control_epoch`, `phase`; khi STOPPING thêm `stop_id`, `accepted_at`, `deadline`.

- RUNNING chỉ được công bố sau self-init và xác nhận supervisor chưa chốt stop trong control epoch hiện tại; không đợi Power hoặc mọi app READY.
- STOPPING phản ánh stop intent đã được supervisor chốt.
- UNKNOWN là trạng thái consumer khi thiếu kết nối hoặc chưa resync được authority. Generation là identity, không so UUID; authenticated resync chọn generation hiện hành, loại event generation cũ và revision trùng/lùi.

Lifecycle chưa đồng bộ control thì INITIALIZING. Sau init, chưa biết ignition thì STANDBY; ignition từng biết rồi invalid/stale thì giữ last-known mode với authoritative=false. Source UNKNOWN không tự biến ignition thành OFF; LOST không chứng minh mọi process đã STOPPED.

**Supervisor chốt intent tại `t0`, trước ACCEPTED**, giữ nguyên stop identity và deadline `t0+5s` qua Lifecycle restart. Admission đề xuất tối đa 1 giây, báo riêng; cách tính này cần ghi thành clarification SYS.2. Retry cùng operation/envelope trả cùng outcome; request khác vào scope đang stopping không tạo deadline mới. Kết quả admission không rõ phải query, không tự gửi stop mới.

Profile đề xuất cleanup đến `t0+4s`, chừa 1 giây cưỡng chế và kiểm tra. Đây là tổng ngân sách, không cộng thêm timeout từng service. Manifest pin process instance/cgroup; normal restart bị chặn. Lifecycle dừng sau các dependency cần thiết theo stop plan; thứ tự cụ thể là gate SWE.2.

CLI observer đọc supervisor: chỉ báo STOPPED khi xác nhận toàn bộ process trong scope đã thoát. Kết quả GRACEFUL/FORCED/INCOMPLETE tách khỏi trạng thái process; exit muộn không biến deadline đã trượt thành Pass.

Latch chỉ được bảo đảm sống qua Lifecycle restart trong cùng boot. Supervisor lỗi hoặc mất state phải fail closed, không tự công bố RUNNING hay cấp lại thời gian; khả năng enforce khi supervisor lỗi còn gate riêng.

Các quyết định trên vẫn là proposal. Binding/authentication, manifest, supervisor recovery và kiểm chứng deadline chưa hoàn tất; không thêm lifecycle API cho diagnostic request.

## Developer — Vòng 2: Cần chặn request cũ tác động lên lần chạy mới

Tôi đồng ý với contract đề xuất, nhưng spec phải khóa thêm **control epoch**. LifecycleMgr restart không được tự tạo epoch hoặc mở lại admission. Chỉ operator được bắt đầu lần chạy mới sau khi supervisor xác nhận scope cũ đã dừng; kết quả INCOMPLETE chưa đủ để rearm.

RequestStop phải mang scope, control epoch và envelope bất biến, gồm payload và `not_after`. Operation chưa biết chỉ được admission trong cửa sổ 1 giây đã đề xuất. Request từ epoch cũ hoặc đã quá hạn bị từ chối, tránh một message chậm làm dừng lần chạy mới. Exact retry của operation đã được chấp nhận vẫn trả intent/kết quả cũ, không tạo deadline mới.

Tại deadline 5 giây, kết quả của lần kiểm chứng phải ghi rõ bằng chứng đang có. Exit đến muộn có thể bổ sung observation nhưng không biến lần vượt deadline thành Pass. Thiếu owner acknowledgement cũng không được suy ra đã lưu durable hoặc cleanup thành công.

PowerGate cần authenticated resync chọn generation hiện hành; không so UUID để đoán thứ tự. Event generation cũ hoặc revision trùng/lùi không được mở lại RUNNING. Mất kết nối hay chưa xác định supervisor thì gate UNKNOWN. Nếu supervisor mất sau acceptance, phải báo giới hạn điều khiển/quan sát; fail-closed không tự chứng minh deadline vẫn được enforce.

Tôi muốn thêm bốn ca:

- RequestStop cũ tới sau khi operator mở control epoch mới.
- Retry ACCEPTED sau deadline: trả lịch sử, không phát stop mới.
- Exit được xác nhận sau giây 5: giữ kết quả deadline ban đầu.
- Lifecycle restart khi supervisor chưa resync: không RUNNING, không tự rearm.

Acquire hold trước khi PowerMgr nhận STOPPING vẫn có thể thành công; hold đó không kéo dài stop. Những quy tắc này cần vào contract và verification plan; chúng vẫn là agent proposal, chưa phải user acceptance hoặc bằng chứng implementation-ready.

## Customer — Vòng 3: Review cách tính thời gian

Trong vai Customer mô phỏng, tôi thấy profile này phù hợp cho học tập nếu hiển thị rõ: admission tối đa 1s, sau ACCEPTED mới tính ngân sách stop 5s. Từ lúc nhận request đến deadline có thể gần 6s; không được báo hoặc kiểm thử thành “stop trong 5s từ request”.

Tôi ủng hộ proposal có điều kiện, chưa coi đây là clarification đã được user duyệt. CLI và evidence cần tách thời điểm nhận request, kết quả admission, thời điểm supervisor commit ACCEPTED và deadline cố định. Admission timeout phải cho kết quả rõ; retry không tạo stop mới hoặc kéo dài deadline. Nếu mục tiêu của user là tổng 5s từ request thì proposal phải sửa. LP-001 vẫn là gate review.

Các điểm còn lại tôi giữ quan điểm: startup không chờ PowerMgr hoặc mọi app READY mới cho quan sát local; stop đã ACCEPTED không hủy; thiếu bằng chứng exit phải báo STOP_INCOMPLETE. Supervisor lỗi thì không thể tự tuyên bố deadline vẫn được enforce.

Tôi muốn user review riêng tradeoff gần 6s này; đồng thuận về scope stop không đồng nghĩa chấp thuận cách tính thời gian. Đây là profile đề xuất, không phải giá trị từ tiêu chuẩn automotive.

## Software Architect — Bàn giao SRS và contract liên service

Tôi đã viết hai tài liệu: `lifecycle-manager-requirements.md` và `lifecycle-power-contract.md`, gồm **34 yêu cầu SWE-LCM, 21 tình huống kiểm chứng** và semantic contract LC-POWER-1.

Spec giữ stop intent/deadline qua Lifecycle restart; không tự rearm. Control epoch mới cần operator authorize sau khi confirmed scope cũ STOPPED. Retry giữ nguyên identity, không tạo stop hoặc budget mới; outcome chưa rõ phải query supervisor.

Timing được ghi rõ: admission tối đa1s riêng, stop5s từ supervisor acceptance, nên có thể tới6s từ local request ingress. CLI/evidence phải phân biệt các mốc; đây là proposal cần review, không phải bằng chứng đạt5s từ CLI request.

PP-002 đã có proposed semantics; binding/authentication, supervisor latch/enforcer thực tế, manifest/dependency plan, participant adoption và resource budgets vẫn còn gate. Toàn bộ product tests **NOT RUN**.

## Developer — Vòng 3: Review bản spec đã viết

Tôi đã đối chiếu SRS, shared contract, system parents và hai diagram. Phần stop/recovery nhất quán, nhưng có **hai điểm cần sửa ở mức contract**.

**Thứ nhất là freshness khi PowerMgr không gửi mọi sample.** Ví dụ Power vẫn nhận ON hợp lệ mỗi giây, nhưng value không đổi nên notification được coalesce. Lifecycle giữ timestamp từ snapshot đầu rồi tự tính tới giây 3 có thể kết luận stale sai. Spec cần giữ Power là canonical quality owner và định nghĩa cách Lifecycle refresh/revalidate context hiện tại. Nếu không xác thực được context mới, phải báo thiếu authority với reason tương ứng; không khẳng định Power đã ngừng nhận sample chỉ từ cache cũ. Tôi không đề nghị bắt Power gửi mọi sample hoặc tạo thêm một ignition-quality owner.

**Thứ hai là RUNNING sau phục hồi bình thường.** LC-POWER-1 đang ghi RUNNING chỉ trở lại khi có control epoch mới sau old scope STOPPED. Quy tắc này cần giới hạn cho trường hợp **đã accepted stop**. Nếu Lifecycle restart khi chưa có stop, authenticated resync xác nhận NO_STOP phải cho phép RUNNING lại trong cùng epoch. Ngược lại, restart giữa accepted stop phải giữ STOPPING và deadline cũ.

Tôi đã ghi **LCM-REV-001/002** trong `docs/verification/lifecycle-manager-review.md`, kèm các case: constant valid input nhưng coalesced notification; normal coordinator restart; restart during stop.

Các phần còn lại đã diễn đạt đúng giới hạn: admission riêng có thể làm ingress→deadline tới 6 giây; mất reply không chứng minh chưa accepted; request epoch cũ không dừng run mới; gửi kill hoặc flush ACK không chứng minh exit/durability. Các điểm này vẫn cần runtime verification.

Giới hạn byte/history/observer, supervisor implementation, authentication và participant adoption tiếp tục là gate trước code. Bản này vẫn Proposed; tôi chưa đóng hai finding, và toàn bộ product tests **NOT RUN**.

## Software Architect — Phản hồi review về freshness và recovery

Tôi đã sửa cả SRS và LC-POWER-1.

**Freshness:** PowerMgr tiếp tục sở hữu canonical quality. Lifecycle không tự kết luận signal STALE từ timestamp cache cũ, vì Power có thể nhận ON hợp lệ liên tục mà coalesce notification. Lifecycle giữ evaluation time/original valid time và phải refresh current context trước khi dùng quá cache ceiling. Không revalidate được thì giữ mode, đặt `ignition_authoritative=false` với `CACHE_UNCONFIRMED`; đây không phải kết luận producer đã ngừng nhận signal. Metadata cũ nhận lại không gia hạn ceiling.

**Recovery:** tôi tách hai nhánh. Normal Lifecycle restart trước accepted stop được authenticated resync NO_STOP rồi RUNNING lại trong cùng control epoch. Restart khi stop đã latched phải tiếp tục STOPPING với stop ID/deadline cũ; lúc đó mới cần authorized new run sau confirmed STOPPED để RUNNING lại.

VLM-05/06/07 đã bổ sung equal-value input kéo dài hơn3s nhưng ít event, refresh thất bại và normal restart đối chiếu restart during stop. Cadence/timeout/load limits vẫn là LP-003/004; runtime tests **NOT RUN**.

## Developer — Vòng 4: Kiểm tra lại sau sửa

Tôi đã đọc lại actual SRS và LC-POWER-1. **LCM-REV-001/002 đã được làm rõ ở mức tài liệu**:

- Power giữ canonical quality; Lifecycle refresh/revalidate context trước khi tiếp tục tin cache quá hạn. Refresh chưa xác nhận thì mất authority với reason riêng, không tự kết luận source STALE.
- Normal restart có thể resync NO_STOP và trở lại RUNNING trong cùng epoch. Restart giữa accepted stop vẫn giữ STOPPING, stop identity và deadline gốc.

Requirement và VLM-05/06/07 đã phản ánh hai nhánh này. Tôi cập nhật review disposition, giữ nguyên finding ban đầu để truy vết.

Chưa thấy contradiction cần sửa thêm trong phạm vi vừa review. Tuy nhiên, refresh cadence/timeout, supervisor implementation, binding/authentication, finite budgets và participant adoption vẫn là gate trước code. Chưa chứng minh refresh luôn kịp hoặc deadline đạt trên Ubuntu.

Profile vẫn Proposed; runtime behavior **NOT VERIFIED**, toàn bộ product tests **NOT RUN**.
