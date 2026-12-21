# PowerMgr — trao đổi Customer / Software Architect / Developer

Ngày: 2026-11-22, Asia/Saigon. Status: thảo luận thiết kế để tạo engineering draft; không phải user acceptance hoặc baseline.

User yêu cầu ba agent đóng vai Customer, Software Architect, Developer và hiển thị toàn bộ phát biểu trao đổi trên chat. Root điều phối, chuyển nguyên phát biểu giữa các vai và lưu tại đây. Customer là người đặt yêu cầu **mô phỏng**; đề xuất mới của vai này không phải quyết định của user thật. Đây là các phát biểu công khai của từng vai, không phải suy luận nội bộ.

Inputs: [SYS.2 platform](../../sys2/platform-requirements.md), [SYS.3 service catalog](../../sys3/service-catalog.md), [signal quality](../../sys2/vehicle-data.md). Hardware/external signals giả lập; Ubuntu; mỗi business service một process. Không có thử nghiệm nguồn/suspend/reboot trên BBB thật.

## Customer — Vòng 1: Tôi cần hệ thống làm được gì?

Tôi giữ các ràng buộc user đã thống nhất: nguồn và ignition độc lập; mọi tín hiệu và tác động phần cứng đều giả lập; mất nguồn đột ngột thì chấp nhận mất dữ liệu chưa lưu. Các ưu tiên dưới đây là **đề xuất của vai Customer mô phỏng**, chưa phải quyết định của user.

**Ưu tiên đầu tiên là biết đúng tình trạng nguồn.** Khi ignition chuyển ON→OFF nhưng nguồn vẫn có, tôi cần quan sát được hai trạng thái riêng. Khi ngừng gửi ignition hoặc gửi dữ liệu lỗi, hệ thống phải phân biệt “không biết giá trị hiện tại” với “xe đã OFF”. Tôi muốn kiểm chứng được cả lúc khởi động chưa có dữ liệu và lúc nguồn tín hiệu bị mất giữa chừng.

**Ưu tiên thứ hai là ứng xử có giới hạn khi xe tắt máy.** Ví dụ telemetry đang lưu bản ghi, hoặc diagnostic đang xử lý request: workload có thể xin thêm thời gian trước khi mô hình chuyển sang trạng thái tiết kiệm điện. Tuy nhiên, một service lỗi không được giữ hệ thống thức mãi. Tôi đề nghị cân nhắc *hold có thời hạn*, nhưng cần Architect giải thích PowerMgr hay LifecycleMgr quản lý nó; tránh hai bên cùng quyết định dừng.

**Ưu tiên thứ ba là giải thích được quyết định.** CLI cần cho biết nguồn và ignition đang thế nào, dữ liệu còn tin cậy không, ai đang giữ hoạt động và giữ đến lúc nào. Tôi cần thông tin để học và debug, không chỉ một nhãn “ACTIVE”.

Tôi chưa yêu cầu mô phỏng toàn bộ wake-up từ modem, RTC hay GPIO ngay. Architect hãy đề xuất phần nào cần trong increment đầu; Developer hãy chỉ ra trường hợp hold hết hạn, service chết hoặc PowerMgr restart có thể gây sai hành vi. Những tình huống đó phải có kết quả kiểm chứng rõ trong spec.

## Software Architect — Vòng 1: Giữ ranh giới để hệ thống mở rộng được

Tôi đồng ý ưu tiên quan sát đúng nguồn, nhưng cần làm rõ: **ignition OFF, đủ điều kiện nghỉ và mất nguồn là ba việc khác nhau**. Hold chỉ trì hoãn một quyết định nghỉ theo chính sách; nó không tạo điện dự phòng, không ngăn mất nguồn và không được kéo dài yêu cầu software stop quá deadline 5 giây.

Tôi đề xuất phân công:

- **PowerMgr:** sở hữu nguồn, ignition và chất lượng dữ liệu; nếu bổ sung hold thì sở hữu cả thời hạn và quyết định *đủ điều kiện nghỉ*.
- **LifecycleMgr:** sở hữu operating context và điều phối dừng service. PowerMgr không gọi dừng từng ứng dụng.
- **Adaptation/simulator:** cung cấp input và mô phỏng tác động phần cứng. Chưa giao thêm điều khiển nguồn cho MCU hiện tại.

Chất lượng ignition phải tái sử dụng contract đã có: `value_status = UNAVAILABLE/FRESH/STALE`, `last_input_status = NONE/VALID/INVALID`; tuổi tính từ sample hợp lệ cuối. Sample lỗi không biến thành OFF hoặc làm dữ liệu cũ thành fresh.

**Tôi phản biện việc đưa hold vào mà chưa xác định nó đang giữ điều gì.** Nếu chưa có chính sách nghỉ thì một danh sách hold chỉ để hiển thị sẽ chưa tạo ra nghiệp vụ rõ ràng. Với increment đầu, tôi đề xuất mô phỏng kết quả `idle_eligible`, tách khỏi mode `PARKED`: hết hold có thể làm hệ thống đủ điều kiện nghỉ, nhưng không tự tắt TCU. Việc thực thi sleep/wake thật để sau.

Ba điểm cần hai vai trả lời:

1. **Customer:** kết quả “đủ điều kiện nghỉ”, có lý do và thời điểm, đã đủ cho bài học đầu chưa, hay cần thực thi một trạng thái nghỉ giả lập?
2. **Customer:** khi ignition stale, có chấp nhận chặn quyết định nghỉ tự động để tránh suy diễn OFF không?
3. **Developer:** làm sao loại hold cũ sau restart và ngăn quyết định nghỉ dùng snapshot đã lỗi thời khi một hold mới vừa được cấp?

Phần hold/idle này là đề xuất mở rộng SYS.2/3, phải ghi rõ impact; chưa coi là phạm vi user đã chốt.

## Developer — Vòng 1: Tôi triển khai được, nhưng cần khóa vài lỗ hổng

Tôi ủng hộ increment đầu chỉ công bố `idle_eligible`. Chưa thực thi sleep thì chưa cần một giao thức điều phối sleep hoàn chỉnh, nhưng spec phải ghi rõ: **snapshot đủ điều kiện nghỉ không phải giấy phép tắt nguồn**.

Hold có thời hạn vẫn chưa đủ để đáp ứng câu “không giữ hệ thống thức mãi”. Service có thể renew hoặc liên tục xin hold mới. Tôi đề nghị Customer xác định **giới hạn tổng thời gian trì hoãn trong một đợt ignition OFF**, áp dụng chung cho các owner; hết giới hạn thì hold không tiếp tục chặn eligibility. Con số cụ thể sẽ là default mô phỏng, cần review.

Về restart và cạnh tranh, tôi đề xuất:

- Hold gắn với identity đã xác thực, instance của owner và generation của PowerMgr; restart làm token cũ vô hiệu.
- Retry sau mất reply phải nhận lại kết quả của cùng operation, không tạo thêm hold.
- Tại `now >= expires_at`, hold đã hết hạn; renew đến đúng hạn phải bị từ chối.
- Snapshot có generation, revision và thời hạn hiệu lực. Một hold mới phải được phản ánh trong quyết định mới; consumer không được dùng snapshot cũ để thực thi sleep sau này.
- Mất kết nối adapter chỉ là mất khả năng quan sát, **không tự suy ra nguồn LOST**.

Tôi muốn đưa sáu tình huống vào acceptance:

1. Startup chưa có input: dữ liệu unavailable, không tự suy ra OFF hoặc đủ điều kiện nghỉ.
2. OFF hợp lệ rồi input lỗi/stale: giữ last value và timestamp, chặn idle tự động.
3. Hold hết hạn hoặc owner chết: mất quyền giữ theo giới hạn đã định, không treo vô hạn.
4. PowerMgr restart: token cũ bị từ chối, consumer đồng bộ generation mới.
5. Acquire và expiry sát nhau, kèm mất reply: kết quả xác định, không nhân đôi hold.
6. Hold đang tồn tại nhưng harness inject LOST hoặc yêu cầu software stop: LOST vẫn abrupt; software stop vẫn chịu tổng deadline 5 giây.

Customer có chấp nhận giới hạn trì hoãn chung không? Architect cần xác định ai cung cấp ranh giới “một đợt OFF”, đặc biệt khi ignition stale rồi hồi phục.

## Customer — Vòng 2: Chọn phạm vi có ích và kiểm chứng được

Tôi đề xuất v1 gồm nguồn, ignition, hold có thời hạn và quyết định `idle_eligible`. Quyết định này cho biết “đủ điều kiện nghỉ theo chính sách”; chưa làm service ngủ hay dừng. Nhờ vậy vẫn học được quản lý quyền sử dụng tài nguyên mà không cần giả lập điện năng tiêu thụ.

Tôi phản biện cách “chỉ cần giá trị OFF còn FRESH”: nếu sample mới nhất bị lỗi, dùng OFF trước đó để cho phép nghỉ có thể che mất vấn đề đầu vào. Tôi đề xuất chỉ đủ điều kiện khi nguồn AVAILABLE, adapter kết nối, ignition OFF/FRESH và `last_input_status=VALID`. INVALID vẫn giữ giá trị cùng tuổi dữ liệu, nhưng chặn quyết định idle mới. Không dữ liệu, disconnected hoặc stale cũng chặn; chúng không được suy diễn thành LOST.

Hold cần giới hạn **tổng thời gian trì hoãn trong một lần đỗ xe**, thay vì chỉ TTL từng token: nếu cứ renew hoặc xin token mới được thì service lỗi vẫn giữ mãi. Parking epoch chỉ đổi sau khi có ignition hoạt động hợp lệ rồi trở lại OFF; lỗi đầu vào không mở lại ngân sách. Developer cần xử lý restart để tránh vô tình cấp lại toàn bộ ngân sách.

Một ca nghiệm thu: OFF hợp lệ → có hold nên chưa eligible → hold hết hạn và đầu vào vẫn hợp lệ thì eligible; nếu sample INVALID đến trước đó, phải báo bị chặn do chất lượng.

Tôi chấp nhận chưa mô phỏng sleep thực, wake từ modem hay đo battery. Đây là thống nhất đề xuất giữa các agent, còn chờ user review.

## Software Architect — Vòng 2: Đề xuất contract để Developer kiểm chứng

Tôi giữ phạm vi Customer vừa chọn: **nguồn + ignition + hold hữu hạn + `idle_eligible`**. Chưa thực thi sleep/wake. Điều kiện ignition lỗi chặn *idle eligibility*, không thay đổi quy tắc LifecycleMgr giữ last-known operating mode khi dữ liệu mất tin cậy.

**Một parking epoch bắt đầu khi PowerMgr quan sát ignition hợp lệ từ ACC/ON/START chuyển sang OFF.** Tôi đề xuất ngân sách 60 giây tính theo thời gian trôi qua từ chuyển tiếp đó, dùng monotonic clock. Đây là giới hạn chung của epoch, không phải tổng TTL của các hold. OFF lặp lại, invalid, stale hoặc adapter reconnect không khởi động lại đồng hồ.

**Sau PowerMgr restart, không phục hồi hold và không cấp lại ngân sách chỉ vì nhận OFF.** Chọn phương án đơn giản: trạng thái khởi động OFF có ngân sách hold bằng 0; phải quan sát active ignition rồi OFF mới mở epoch mới. Tradeoff: workload mất quyền xin trì hoãn sau restart trong lúc xe đang OFF. Đổi lại, chưa cần lưu epoch xuống đĩa hoặc giải bài toán deadline qua reboot. Đây là lựa chọn đề xuất cần user review.

API semantic gồm:

- `GetPowerContext` và `ObservePowerContext`: snapshot kèm Power generation, revision, clock domain, quality, epoch, hold summary và lý do eligibility.
- `AcquireHold(work_key, request_id, ttl)`, `RenewHold`, `ReleaseHold`: identity lấy từ caller đã xác thực; token gắn owner instance và Power generation. TTL mặc định tối đa 15 giây, deadline không vượt cuối epoch. `now >= expiry` nghĩa là hết hạn.
- Mỗi owner/work key chỉ có một hold. Retry cùng request ID và payload trả cùng kết quả trong cửa sổ idempotency; payload khác báo conflict. Cache hữu hạn, đầy thì từ chối mutation mới trước khi tạo tác dụng. Hết cửa sổ retry phải query/resync, không tự đổi request ID để cấp lại.

Tôi đề xuất tối đa 32 hold, 8 hold/owner; các số này là simulation defaults, chưa phải số đo.

LifecycleMgr công bố stop gate có generation/revision. Khi gate STOPPING, PowerMgr từ chối acquire/renew; hold không trì hoãn deadline stop. LifecycleMgr không chờ PowerMgr hoặc hold hết hạn mới tiếp tục dừng. Gate chưa xác định cũng chặn mutation, nhưng API đọc nguồn vẫn hoạt động.

Developer hãy phản biện hai điểm: race giữa stop gate và acquire; và owner disconnect/reply loss có thể để lại hold lâu hơn giới hạn nào. Vì v1 chưa thực thi sleep, `idle_eligible` là kết quả tại một revision, chưa phải giấy phép thực thi bất biến.

## Developer — Vòng 2: Các giới hạn rõ hơn, nhưng còn ba điểm cần khóa

Tôi triển khai được profile TTL tối đa 15 giây, cap chung 60 giây và 32 hold. Các giá trị này vẫn là **default mô phỏng đề xuất**, chưa phải kết quả đo hoặc user acceptance.

**Thứ nhất, stop gate không tạo tính nguyên tử giữa hai process.** LifecycleMgr có thể đã bắt đầu dừng nhưng PowerMgr chưa nhận event, nên vẫn cấp hold theo snapshot cũ. Tôi đề nghị contract nói đúng giới hạn: PowerMgr từ chối acquire/renew **sau khi quan sát stop gate**; hold vừa được cấp trước đó không làm LifecycleMgr chờ thêm. Caller cũng không được coi acquire thành công là quyền tiếp tục nhận công việc trong lúc stopping.

**Thứ hai, supply cần contract riêng.** Với v1, tôi đề xuất harness cung cấp trạng thái `AVAILABLE/LOST` được giữ cho tới lần thay đổi tiếp theo, kèm generation/revision; không cần heartbeat điện áp. Adapter disconnect làm tình trạng nguồn hiện tại thành “không xác định”, không tự đổi thành LOST. Harness vẫn có thể kill workload trước khi PowerMgr kịp báo event LOST.

**Thứ ba, epoch phải tính theo chuyển trạng thái đã quan sát.** Nếu last valid là OFF, stale rồi nhận OFF lại thì giữ epoch cũ. Nếu last valid là ON rồi sau khoảng gián đoạn nhận OFF, đó là thời điểm *quan sát* chuyển trạng thái mới; không khẳng định thời điểm xe thực sự tắt máy. Startup/restart nhận OFF đầu tiên vẫn có budget bằng 0 như đề xuất.

Tôi bổ sung các ca kiểm chứng:

- `t=0`: quan sát ON→OFF; hold 15 giây. Không renew thì tại `t=15` hết hạn; renew đúng hạn bị từ chối.
- Tiếp tục gửi OFF hợp lệ mỗi giây; renew/reacquire không vượt `t=60`. OFF lặp lại không mở cap mới.
- Sample cuối ở `t=0`: ngay tại `t=3` đã STALE, idle bị chặn; input lỗi không gia hạn freshness.
- PowerMgr restart giữa epoch: token cũ invalid, không cấp lại 60 giây.
- Mất reply acquire: retry cùng operation không thêm hold. Sau cửa sổ dedup phải trả lỗi rõ; không thực thi lại như request mới.

Architect cần khóa cách nhận biết operation đã quá cửa sổ retry, cùng hai ranh giới supply/epoch trên, trước khi gọi spec đủ rõ để implement.

## Customer — Vòng 3: Chấp nhận giới hạn của profile học tập

Tôi chấp nhận đề xuất **restart khi đang OFF thì ngân sách hold bằng 0**, trong phạm vi chỉ công bố eligibility. Đổi lại, hệ thống không cần khôi phục timer qua restart và không cấp lại quyền trì hoãn vô hạn. Nếu sau này eligibility dẫn tới sleep thật, phải review lại: cách này có thể làm workload vừa khởi động mất cơ hội hoàn tất công việc.

CLI phải giải thích được hold bị từ chối vì không còn ngân sách, gồm trường hợp startup/restart khi OFF; không được trả thành công rồi cấp token vô hiệu. Các con số 60 giây, TTL tối đa 15 giây và giới hạn token là **profile agent đề xuất**, chưa được user duyệt.

Ca nghiệm thu tôi cần: restart lúc OFF → token cũ vô hiệu, xin hold mới bị từ chối; nhận active hợp lệ rồi OFF hợp lệ → mở epoch mới và có thể cấp hold trong ngân sách.

Giới hạn 60 giây chỉ giới hạn **quyền trì hoãn của hold**. Nó không bảo đảm hệ thống đủ điều kiện nghỉ sau 60 giây: ignition lỗi, stale hoặc dependency chưa rõ vẫn có thể chặn eligibility.

Hãy ghi riêng sleep/wake thực và việc user review profile vào danh sách còn mở.

## Software Architect — Vòng 3: Chốt đề xuất kỹ thuật sau phản biện

Developer nói đúng: stop gate qua IPC không tạo transaction nguyên tử với LifecycleMgr. PowerMgr chỉ từ chối acquire/renew **sau khi quan sát STOPPING**. Hold cấp trước thời điểm đó không cản Lifecycle dừng và không cấp quyền bắt đầu công việc sau stop. Gate mang generation/revision để loại thông báo cũ.

Tôi bổ sung cơ chế chống retry muộn: mỗi mutation mang Power generation, owner instance, epoch và `not_after` tuyệt đối trong cùng monotonic clock domain. Cửa sổ admission đề xuất tối đa 1 giây. **Operation ID phải ràng buộc với toàn bộ envelope**, gồm deadline; giữ ID nhưng sửa deadline là envelope không hợp lệ. Cách mã hóa cụ thể để SWE.2 chọn.

Cache đề xuất 256 kết quả, giữ 120 giây, không đẩy bỏ sớm để nhận mutation mới. Retry còn cache trả kết quả lịch sử kèm trạng thái resource hiện tại: “đã từng cấp” không đồng nghĩa hold còn hiệu lực. Request không còn cache mà `now >= not_after` bị từ chối trước tác dụng. Muốn release sau đó phải tạo operation mới cho token hiện có; không acquire lại như một cách retry. Cache đầy thì từ chối admission mới.

Về epoch: chuyển **last-valid active → OFF được quan sát** trong cùng producer generation có thể mở epoch dù giữa hai sample có khoảng mất dữ liệu. Đồng hồ bắt đầu lúc nhận OFF, không khẳng định đó là thời điểm xe thực sự tắt. Last-valid OFF → stale → OFF giữ epoch cũ. Producer restart làm mất căn cứ chuyển tiếp, vô hiệu epoch cũ; phải quan sát active mới rồi OFF mới được cấp ngân sách.

Nguồn do harness chốt AVAILABLE/LOST theo generation/revision, không có heartbeat giả. Mất kết nối adapter làm nguồn hiện tại UNKNOWN, chặn idle và acquire/renew; không suy ra LOST. Harness có thể kết thúc workload trước khi event LOST được giao.

`idle_eligible` cần nguồn AVAILABLE, adapter kết nối, ignition OFF/FRESH/last-input VALID, stop gate RUNNING đã biết và không có hold hiệu lực. Cap 60 giây giới hạn quyền giữ của hold; quality thiếu vẫn có thể chặn idle lâu hơn.

Snapshot có revision và mốc đánh giá lại theo freshness/hold/epoch. Mốc đó chỉ hỗ trợ refresh, không bảo đảm không có thay đổi mới. Contract này sẵn sàng đưa thành **draft để review**; chưa baseline, chưa có product test Pass. Class, thread và IPC binding vẫn thuộc SWE.2.

## Software Architect — Bàn giao bản nháp

Đã hoàn thành và dừng sửa `docs/swe1/power-manager-requirements.md`: 242 dòng, 32 yêu cầu SWE-PWR, 17 tình huống VPWR, bộ lỗi và PP-001..005.

Phạm vi PWR-SIM-1, giới hạn/recovery/idempotency và stop race được ghi rõ; defaults còn Proposed, product tests NOT RUN. Chưa commit/push.

## Developer — Vòng 3: Review bản spec đã viết

Tôi đã đối chiếu SRS, system addendum và hai diagram. Phân công nghiệp vụ nhất quán: PowerMgr quản lý input và hold; LifecycleMgr giữ quyền điều phối dừng. Tôi vẫn yêu cầu làm rõ ba điểm trước khi triển khai phần liên quan.

**Một là thứ tự generation/revision.** Chỉ ghi “có generation” chưa ngăn được một message cũ tới muộn. Spec cần nói rõ: sau resync, chỉ nhận generation đang được xác thực là hiện hành; không so UUID để đoán cái nào mới hơn. Revision cũ hoặc trùng không được tạo thêm hiệu ứng. Đặc biệt, RUNNING từ Lifecycle generation cũ không được mở lại gate đã STOPPING. Khi gate disconnect hoặc đổi generation, phải trở về UNKNOWN cho tới khi đồng bộ được snapshot hiện tại.

**Hai là thứ tự xử lý retry.** Một acquire thành công được retry sau khi hold hết hạn phải trả **kết quả lịch sử cùng tình trạng hiện tại**, không bị diễn giải thành cấp mới. Cần phân biệt lookup operation đã ghi nhận với admission của operation chưa biết. Operation thuộc Power generation cũ vẫn bị loại; hết thời gian lưu thì không được suy ra “chắc chắn chưa thực hiện”.

**Ba là token trên CLI.** Aggregate status nên hiển thị một hold identifier dùng để debug, không hiển thị opaque token dùng cho mutation. API đã xác thực của owner có thể trả token của chính owner đó; log và CLI quan sát chung thì không.

Tôi cũng muốn giữ một ca kiểm chứng dễ bỏ sót: gate hoặc source trở thành UNKNOWN thì acquire/renew bị chặn, nhưng owner vẫn có thể yêu cầu release theo contract identity/envelope. Nếu cache đầy và release bị từ chối trước tác dụng, hold vẫn hết hạn theo deadline cũ.

Tôi đã ghi các finding trong `docs/verification/power-manager-review.md`, kèm severity, hướng sửa và ca kiểm chứng. Các giới hạn byte, observer, owner-history, latency và RSS vẫn là gate trước code, không được coi là đã chứng minh bounded memory chỉ vì có giới hạn 32 hold.

Bản này phù hợp để user review đề xuất. Tôi chưa đóng các finding trên; toàn bộ product tests vẫn **NOT RUN**.

## Software Architect — Phản hồi review của Developer

Tôi đã sửa SRS để làm rõ ba vấn đề:

- **Ordering:** resync có xác thực chọn active generation; UUID không dùng để so thứ tự. Event từ generation cũ hoặc revision trùng/lùi bị loại, không tạo epoch hay làm mới freshness. Sample mới dù cùng giá trị vẫn cần revision mới. Gate disconnect trở thành UNKNOWN đến khi resync.
- **Retry:** xác thực, kiểm tra Power generation và envelope trước; exact cached retry trả lịch sử cùng tình trạng token hiện tại. Chỉ operation chưa biết mới xét deadline/admission. Grant cũ không được hồi sinh sau expiry hoặc STOPPING; thiếu cache record không chứng minh request chưa từng thực hiện.
- **Token:** CLI/ListHolds/log dùng `debug hold_id`, không lộ mutation token. Owner API được trả token của chính caller.

Tôi cũng ghi rõ: source/gate UNKNOWN không cấm release hợp lệ. Nếu cache đầy khiến release bị từ chối, hold vẫn hết hạn theo deadline cũ. Các tình huống kiểm chứng đã bổ sung duplicate/reordered events, retry sau đóng epoch, stop race và kiểm tra token trong log.

Structural inspection đạt; Developer cần review lại bản sửa. Profile vẫn Proposed, user chưa duyệt; PP-002/003/004 còn mở và product tests **NOT RUN**.

## Developer — Vòng 4: Kiểm tra lại sau sửa

Tôi đã đọc lại SRS. Các finding **PWR-REV-001/002/003/005 đã được làm rõ ở mức tài liệu**: bỏ message thuộc generation cũ, xác định thứ tự xử lý retry, tách debug identifier khỏi mutation token, và cho phép release khi source/gate không khả dụng.

Các thay đổi cũng đã đi vào requirement và tình huống kiểm chứng tương ứng. Tôi đã cập nhật disposition trong `docs/verification/power-manager-review.md`, giữ nguyên finding ban đầu để truy vết.

Tôi chưa thấy mâu thuẫn bắt buộc sửa thêm trong phạm vi vừa review. Tuy nhiên, **PWR-REV-004 vẫn là gate trước code**: cần chốt giới hạn byte/observer/history, latency và ngân sách tài nguyên; PP-002/003 còn phần interface, authentication và binding.

Đây vẫn là profile đề xuất chờ user review, đặc biệt các mốc 15/60 giây và hành vi sau restart. Kết luận review không phải bằng chứng triển khai đúng; toàn bộ product tests vẫn **NOT RUN**.
