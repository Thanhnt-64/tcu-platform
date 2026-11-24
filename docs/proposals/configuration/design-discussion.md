# ConfigMgr — Customer / Software Architect / Developer

Ngày: 2026-11-24, Asia/Saigon. Status: thảo luận để tạo engineering draft, không tự thành user baseline hoặc product verification.

User yêu cầu push LifecycleMgr rồi tiếp tục ConfigMgr. Lifecycle commit aa4f5a9 đã được push/verify trên project-setup trước phiên ConfigMgr. Root điều phối ba vai và lưu các phát biểu công khai; Customer là vai mô phỏng, không thay user chấp thuận đề xuất mới. Không ghi suy luận nội bộ hoặc tạo journal theo mỗi push.

Inputs: [SYS.2 configuration](../../sys2/platform-requirements.md), [service catalog](../../sys3/service-catalog.md), [PowerMgr](../../swe1/power-manager-requirements.md), [LifecycleMgr](../../swe1/lifecycle-manager-requirements.md). Ubuntu, CLI trước, business service/process độc lập, simulation only. ConfigMgr không tự restart toàn TCU hoặc tác động board power.

## Customer — Vòng 1: Các tình huống cấu hình cần xử lý

Tôi là **Customer mô phỏng**, nêu tình huống vận hành để Architect và Developer phản biện; trao đổi này chưa phải acceptance của user.

Ràng buộc user đã chốt: CLI trước; business service độc lập process; chạy Ubuntu BBB/laptop với dữ liệu và phần cứng mô phỏng. Config change không tự restart toàn TCU.

Tôi đề xuất bốn scenario để xây dựng SWE.1:

1. **Đổi HOT:** Operator đổi telemetry period hoặc network preference khi owner đang hoạt động. CLI phải cho biết revision đã persist và revision owner thực sự áp dụng. Owner cần xác định tác động lên chu kỳ hoặc công việc đang chạy.

2. **Đổi endpoint:** Operator sửa endpoint kèm secret reference. Nếu `RESTART_REQUIRED`, CLI phải chỉ rõ owner nào đang chờ và vẫn dùng revision nào. Không được báo `APPLIED` chỉ vì đã lưu hoặc phát event.

3. **Input lỗi và hai CLI:** Giá trị sai range bị từ chối, config hợp lệ trước vẫn giữ. Hai CLI dùng cùng expected revision phải thấy conflict rõ ràng. Retry cùng request ID cần phân biệt nội dung giống và khác.

4. **Failure và recovery:** Owner offline, storage đầy hoặc ConfigMgr restart giữa update. Operator cần thấy outcome từng owner, trạng thái `PARTIAL` khi phù hợp và phần chưa xác định. Startup config invalid phải hiện lỗi; không âm thầm đổi endpoint.

Architect cần trả lời: `desired`, `persisted`, `applied` nghĩa chính xác gì khi nhiều owner khác revision? `RESTART_REQUIRED` được áp dụng qua hành động nào khi không tự restart? Power epoch và Lifecycle stop deadline đã chạy phải giữ nguyên.

Developer cần phản biện: mất reply được truy vấn lại bằng chứng nào? Rollback là change mới hay khôi phục revision cũ; xử lý side effect ra sao? Secret reference mất quyền hoặc không tồn tại được báo thế nào mà không lộ plaintext?

Đây là đề xuất của agent để chuyển thành hành vi quan sát và kiểm thử được.

## Software Architect — Vòng 1: Tách cấu hình đã lưu khỏi cấu hình đang chạy

Tôi đề xuất ConfigMgr giữ catalog tĩnh, versioned, đi cùng deployment; owner không phải online để khai báo schema, tránh vòng startup. Config kiểm tra type/range/cross-field theo catalog; owner giữ runtime policy, authorization và resolve secret reference. Config không đọc plaintext; reference thiếu làm activation thất bại có reason.

Một change set persist nguyên tử, nhưng các owner apply độc lập. Desired là cấu hình đã commit, trùng persisted; yêu cầu chưa commit chỉ là candidate. Validation/storage failure giữ authoritative snapshot cũ; timeout chưa chứng minh commit thất bại. Không báo PERSISTED trước durable commit.

Store có store_id/revision bền vững. Mỗi owner có target_revision là lần cuối nội dung owner đổi; cập nhật Connectivity không nâng target Telemetry. ReportApplied ràng buộc owner_instance, target store/revision và snapshot digest. CLI hiển thị từng owner: target, applied, pending/error và độ xác nhận; Config restart hoặc owner offline phải resync, không suy event gửi thành công là APPLIED.

HOT chỉ APPLIED sau owner xác nhận hiệu lực thực tế. RESTART_REQUIRED giữ applied cũ đến khi owner thực sự restart/reload hợp lệ rồi report; Config không restart service. Với change set trộn HOT và RESTART_REQUIRED trong cùng owner, tôi đề xuất snapshot nguyên khối, tất cả chờ restart. Customer cần chọn phương án này hay tracking từng field; chưa coi đề xuất là quyết định.

Rollback nên là change set mới chứa giá trị cũ, revision tăng; không quay ngược lịch sử. Owner quyết định job đang chạy pin cấu hình nào. Power không reset hold/epoch budget; Lifecycle giữ manifest/deadline đã pin, không mở lại admission bởi config/restart.

Developer, xin làm rõ hai fault contract:

1. Commit xong mất reply: lưu request ID, content binding và kết quả thế nào để retry không tạo revision mới?
2. ACK apply đến muộn từ instance/target cũ: đối chiếu thế nào để không ghi đè trạng thái hiện tại?

Mốc 1 giây hiện tại chỉ dành validation đơn giản, không phải toàn bộ apply. Đây là đề xuất contract SWE.1, chưa đủ điều kiện bắt đầu code.

## Developer — Vòng 1: Commit, retry và xác nhận apply

Tôi đồng ý hướng owner, nhưng cần khóa các điểm sau trước SWE.1:

Commit phải lưu nguyên tử config và kết quả request, rồi mới trả PERSISTED. Mất reply/restart: retry nguyên ID, expected revision, payload phải trả kết quả cũ. History có giới hạn; cần `not_after` bất biến để replay muộn không tạo effect mới; không thấy cache không chứng minh chưa commit. Crash/integrity và fsync cần chứng cứ; rename không tự chứng minh durability.

ReportApplied cần authenticated current owner-instance/epoch, sequence, target store/revision và digest. Chỉ target còn current mới được đánh APPLIED; target revision của owner không tăng do owner khác đổi. Sau Config restart/disconnect, kiến thức applied là UNKNOWN đến handshake/resync; APPLIED lưu trước chỉ là lịch sử. Runtime revision cũ vẫn có thể quan sát riêng. Bỏ ACK cũ chưa đủ: desired mới có thể commit trước activation cũ; cần monotonic owner-commit/fencing và công bố race khi owner chưa nhận target.

Defaults versioned R0 chỉ cho store chưa từng tồn tại; store invalid phải fail-closed với reason. Secret reference thiếu/quyền lỗi thuộc owner: giữ applied cũ, báo lỗi không lộ plaintext. Rollback là changeset revision mới và compensation; không hoàn tác ECU jobs/side effects. Active job pin snapshot; giữ Power budget và Lifecycle scope/deadline đang chạy.

Tôi đề xuất năm test, tất cả chưa chạy:

1. Hai CLI cùng expected revision; invalid range bị từ chối; chỉ một commit hợp lệ.
2. Kill quanh commit/fsync, disk-full, reply-loss rồi restart/retry; không commit một nửa hoặc nhân đôi.
3. History hết hạn, changed payload/cũ expected revision và replay muộn; không phát sinh effect ngoài envelope.
4. Owner offline/reconnect và Config restart; old-instance ACK, delayed activation, target mới; UNKNOWN và actual/current target không bị nhập nhằng.
5. Mixed HOT/restart, secret missing, rollback khi Power hold/Lifecycle stop đang chạy; chỉ actual owner apply/restart tạo APPLIED, budget/deadline giữ nguyên.

Hai câu hỏi gửi Customer: Trong một owner, HOT và RESTART_REQUIRED chung changeset có cùng chờ restart theo toàn snapshot không? Owner offline có được persist desired trước, rồi chờ apply khi reconnect không?

## Customer — Vòng 2: Chọn phạm vi v1

Ở vai **Customer mô phỏng**, tôi đề xuất profile v1 sau; đây chưa là acceptance của user.

1. **Mixed HOT và RESTART_REQUIRED trong cùng owner:** chọn cả snapshot chờ restart. Operator dễ hiểu owner đang dùng snapshot nào; đổi lại, trường HOT bị trì hoãn. Theo dõi từng trường linh hoạt hơn nhưng tăng trạng thái và nguy cơ tổ hợp chưa kiểm chứng. Cần hiển thị rõ lý do chờ và revision cũ đang áp dụng.

2. **Owner offline:** cho phép persist desired nếu catalog triển khai đủ để validate change set. Sau commit, owner ở trạng thái pending tới reconnect; owner vẫn có thể báo apply failure. Đổi lại, operator phải kiểm tra kết quả apply sau đó. Contract nào cần validation trực tiếp từ owner phải công bố ngoại lệ này.

Tôi đồng ý nghĩa authoritative desired chỉ đổi sau durable commit; storage failure trước commit giữ snapshot cũ. Mất reply cần báo outcome chưa xác định, cho phép query cùng operation ID; không vội báo thất bại. `PERSISTED` chưa là `APPLIED`; nhiều owner có kết quả khác nhau phải hiện outcome riêng và `PARTIAL`.

Rollback nên là commit mới, cần operator action; không tự bù side effect hay restart. Secret resolution lỗi phải thấy reason nhưng giữ last-known applied phù hợp. Power budget và Lifecycle deadline đang chạy vẫn được pin.

Đề xuất kiểm chứng v1 bằng catalog và owner fixtures; tên owner thật có thể provisional, chưa buộc app áp dụng contract trước SRS của nó.

## Software Architect — Vòng 2: Revision, activation và failure contract

Tôi ghi nhận Customer chọn v1: một snapshot nguyên khối/owner; trộn HOT và RESTART_REQUIRED thì toàn snapshot chờ restart, chấp nhận HOT bị chậm.

Store giữ store_id bền vững qua Config restart, global revision tăng mỗi commit; owner_target_revision chỉ đổi khi nội dung owner đổi. Actual runtime giữ owner_instance và store/revision/digest đang chạy; có thể cũ hơn target. APPLIED chỉ đúng khi actual khớp target hiện tại.

Activation gồm PENDING_RECONCILE, WAIT_RESTART, APPLYING, APPLIED, APPLY_FAILED; confidence riêng LIVE/HISTORICAL/UNKNOWN. Mất link giữ last report như lịch sử, current thành UNKNOWN. Config restart đổi manager_instance, buộc authenticated reconcile trước LIVE; report ràng buộc reconcile epoch, owner_instance và sequence tăng, reject phiên cũ/report lùi.

R1 đổi endpoint đang WAIT_RESTART, rồi R2 chỉ patch HOT cùng owner: phải so toàn snapshot R2 với CURRENT_APPLIED, không so với desired R1. Endpoint vẫn khác runtime nên R2 tiếp tục WAIT_RESTART. Baseline chưa xác nhận thì PENDING_RECONCILE, không tự HOT-apply.

Owner serialize activation; mỗi target đã nhận nâng max_seen_revision trong store hiện tại. Ngay trước local activation kiểm tra target không cũ hơn max_seen và instance vẫn đúng. ACK muộn có thể cập nhật actual cũ nhưng không đánh dấu desired mới APPLIED. Commit mới chưa tới owner vẫn có thể chạy đua với activation cũ; report phản ánh runtime thật, không hứa atomicity xuyên process.

Catalog deployment cho phép persist khi owner offline nếu đủ validation; thiếu kiểm tra owner-dependent thì VALIDATION_PENDING hoặc reject rõ reason, chưa commit. Desired chỉ đổi sau atomic durable commit cấu hình cùng operation result. Writer serialize admission; transaction recheck expectedRevision bằng CAS; exact retry trả cùng kết quả, không tạo revision mới.

not_after là admission ceiling cho operation chưa biết trước write-transaction. Khi đã admit, disk/fsync có thể vượt caller deadline: timeout trả OUTCOME_UNKNOWN và query cùng identity; không hứa cancel/rollback hoặc commit xong trước expiry. Cần phân biệt điểm admission với durable commit; rename không chứng minh durability. Mốc 1 giây chỉ áp dụng validation đơn giản.

Chỉ store mới sạch được bootstrap R0 nguyên tử với defaults/source/version rõ; store hỏng không reset defaults. Fixture catalog v1 có key/type/bounds/owner mẫu, chưa ép app nhận policy. Secret resolution lỗi giữ old applied và reason. Rollback là operator commit mới, không undo side effect; Power/Lifecycle giữ budget/scope/deadline đã pin.

## Developer — Vòng 2: Report cũ, writer đang commit và software stop

Cần khóa mapping report: report target cũ chỉ cập nhật actual nếu sequence còn mới trong session hiện hành; không chuyển activation target mới sang APPLIED/APPLY_FAILED. Config restart giữ store/revision, desired và operation history, nhưng confidence về owner trở UNKNOWN tới resync. ACK xác nhận runtime snapshot; active jobs vẫn có thể pin revision cũ theo owner policy.

Request ID phải ràng buộc store_id, principal và immutable envelope. Sau restore hoặc thiếu operation record, không suy chưa commit; không tự tạo store/R0 mới. Với một writer, request đã admission nhưng chưa có durable outcome phải giữ in-flight/UNKNOWN, không chạy retry song song hoặc loại record đang cần chỉ để nhận request mới. History hết hạn cần lỗi typed và reconcile; không blind replay.

Khi quan sát STOPPING, Config phải từ chối mutation mới. Commit đang chạy có thể hoàn tất trong cleanup budget còn lại hoặc để outcome chưa rõ; không tuyên bố fsync luôn đạt deadline 5s. Owner đã stopped không cung cấp live apply proof. Desired vẫn persisted; APPLIED lịch sử phải tách confidence, không xuất như bằng chứng runtime hiện tại.

Tôi đề xuất bốn ca, đều chưa chạy:

1. Clean bootstrap tạo versioned R0; store corrupt hoặc schema không hỗ trợ báo lỗi, không ghi defaults đè lên.
2. Reply-loss/restart/restore, history đầy và exact retry lúc writer đang commit; một durable outcome, không commit kép.
3. Target cũ báo muộn sau target mới; owner restart rồi secret reference mất quyền; activation/confidence đúng, job đang chạy giữ pinned snapshot.
4. STOPPING xen giữa admission, durable commit và owner apply; mutation mới bị từ chối, deadline cũ giữ nguyên, không giả live APPLIED.

Ba phần deferred: migration/factory reset phải trả lỗi unsupported rõ; binding và crash-durability cần evidence; finite resource profile phải chốt trước code, gồm keys/owners, queue, retained operations và byte caps. Đây là gate triển khai, chưa phải giá trị đã đo hoặc user acceptance.

## Customer — Bàn giao catalog mẫu

Đã viết [configuration-reference-catalog.md](../../swe1/configuration-reference-catalog.md), gồm 105 dòng cho profile `CFG-SIM-1`.

Catalog có sáu key thuộc ba fixture owner: telemetry, connectivity và mqtt. Mỗi key có schema ID, type, unit, default, range, apply policy, sensitivity và ví dụ hợp lệ/lỗi. Quy tắc `parked_period_ms >= active_period_ms` chỉ phục vụ fixture, chưa áp đặt lên Telemetry thật.

Endpoint được validate cú pháp, không DNS lookup hay kết nối mạng. Credential chỉ là logical reference, không chứa secret thật; reference chưa tồn tại có thể qua static validation rồi thất bại tại owner apply.

Sáu planned vectors bao gồm atomic rejection, input sai và tình huống endpoint chờ R1 rồi period HOT đổi tại R2 nhưng cả owner vẫn chờ restart. Defaults chỉ khởi tạo clean R0, không che store invalid.

Đây là đề xuất Customer/BA mô phỏng, chưa xác nhận app thật adoption hoặc user acceptance. Product tests chưa chạy; không thay file khác hoặc thao tác Git.

## Root — Chốt package để review/publish

User yêu cầu chốt và push ConfigMgr. SRS đã có36SWE-CFG và38VCFG scenarios; owner contract và catalog đi cùng, chưa có product test. Root bổ sung hai clarification trước peer review cuối:

- Endpoint fixture chỉ có scheme/host/port, không userinfo/query/fragment hoặc path khác `/`, để ordinary config không nhận inline credential.
- Explicit fresh-install R0 provisioning diễn ra trước normal workload activation; Lifecycle đọc committed R0 để self-init. Runtime ProposeChange vẫn chặn khi Lifecycle gate UNKNOWN/STOPPING; không dùng bootstrap để bypass gate hoặc reset existing store.

Các con số resource profile là engineering proposals, chưa đo trên BBB. Publication không tự chuyển CP gates hoặc toàn bộ profile thành accepted baseline. Final peer-agent review được lưu riêng và phát biểu công khai tiếp theo được giữ dưới đây.

## Developer — Review cuối trước publish

Tôi đã hoàn tất Developer review cho 36 yêu cầu SWE-CFG, 38 procedure VCFG, owner contract, catalog sáu key/ba fixture owner và hai sơ đồ. Hồ sơ nằm tại [configuration-manager-review.md](../../verification/configuration-manager-review.md). Sau chỉnh sửa của root, tôi không thấy mâu thuẫn cần chặn publish bản Proposed trong phạm vi này.

Hai chỉnh sửa URI và bootstrap R0 do root đưa vào đã được review: catalog quy định từ chối các thành phần URI có thể nhúng credential; thiết kế provision R0 trước workload activation, còn mutation thông thường vẫn bị chặn khi Lifecycle UNKNOWN/STOPPING. Root cũng đã làm rõ câu admission của SWE-CFG-013 sau nhận xét của reviewer.

Atomic config+receipt, CAS, exact retry và whole-owner comparison với actual được diễn đạt nhất quán. Các gate durability, provisioning, authentication/fencing, resource measurements và real-owner adoption vẫn mở. Đây là review tài liệu giữa các vai AI: runtime **NOT VERIFIED**, product procedures **NOT RUN**; chưa có user baseline hoặc assessment độc lập.
