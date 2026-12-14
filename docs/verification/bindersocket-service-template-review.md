# binderSocket — Review service template v0

**Cập nhật:** 2026-12-15, Asia/Saigon, tiếp phiên bắt đầu 2026-12-14. **Reviewer:** assistant, đọc source và chạy existing upstream tests; đây là self-review.

**Phạm vi:** pull upstream dev mới, push cùng phần làm phẳng header của TCU và đánh giá ví dụ service template. User chưa yêu cầu sửa framework hoặc chốt template cuối cùng.

- Source được review: [dev@085a1526794403d66db5eba5a31c753cc67534bb](https://github.com/Thanhnt-64/SocketDesignService/tree/085a1526794403d66db5eba5a31c753cc67534bb).
- Pin cũ ff7498a → 21d1bdf → 6810e87 → **085a152**. Trong lúc review 6810e87, upstream có thêm 085a152; assistant đã pull tiếp và cập nhật nhận xét theo bản mới.
- Dependency là Git submodule tại sourceCode/binderSocket. Source upstream giữ nguyên; review notes nằm trong repo TCU.

## 1. Đánh giá tổng thể

**Có thể dùng làm mẫu ban đầu cho service TCU đầu tiên.** Hướng chia trách nhiệm phù hợp: Process quản lý IPC session, I/O và RPC executor; Binder cung cấp typed API; service tự sở hữu các component nghiệp vụ, Looper và listener.

Bản 085a152 gần với design ConfigMgr đã thảo luận hơn bản trước: hai Handler của Service A dùng chung một Looper do service sở hữu; Service B dùng RPC executor mà không cần Looper riêng. Callback sau publish nhận Implementation&, nên service có thể quản lý initialization sau khi kết nối Driver.

Chưa chốt đây là template cuối cùng. ConfigMgr vẫn là declaration skeleton; durable storage, owner confirmation, admission và stop contract cần được ánh xạ khi triển khai. Demo pass chưa chứng minh các nghiệp vụ đó.

## 2. Những điểm nên giữ

| Điểm | Source và ý nghĩa |
|---|---|
| Proxy và implementation dùng cùng business interface | [IServiceB.h](https://github.com/Thanhnt-64/SocketDesignService/blob/085a1526794403d66db5eba5a31c753cc67534bb/services/service_b/api/IServiceB.h), [ServiceBApi.h](https://github.com/Thanhnt-64/SocketDesignService/blob/085a1526794403d66db5eba5a31c753cc67534bb/services/service_b/api/ServiceBApi.h). Compiler bắt được method signature không khớp qua override |
| Api trait gom identity và adapters | [Binder.getService](https://github.com/Thanhnt-64/SocketDesignService/blob/085a1526794403d66db5eba5a31c753cc67534bb/framework/application/include/Binder.h#L106) kiểm tra API ID; Remote giữ address của provider đã resolve, không âm thầm chuyển tới instance khác chỉ vì trùng tên |
| Bootstrap gọn, giữ implementation handle | [runService](https://github.com/Thanhnt-64/SocketDesignService/blob/085a1526794403d66db5eba5a31c753cc67534bb/framework/application/include/Application.h#L20) tạo Process/Binder/service, publish rồi mới gọi callback với Implementation& |
| Service quyết định các Handler dùng chung luồng nào | [ServiceA.h](https://github.com/Thanhnt-64/SocketDesignService/blob/085a1526794403d66db5eba5a31c753cc67534bb/services/service_a/include/ServiceA.h), [lifecycle guide](https://github.com/Thanhnt-64/SocketDesignService/blob/085a1526794403d66db5eba5a31c753cc67534bb/docs/architecture/service-lifecycle.md). Không bắt mỗi manager có một thread; framework không giữ hộ mọi Handler |
| Listener rõ ownership và xử lý event đến sớm | [registerListener](https://github.com/Thanhnt-64/SocketDesignService/blob/085a1526794403d66db5eba5a31c753cc67534bb/services/service_b/api/ServiceBApi.cpp#L35) cài route trước subscribe, giữ weak listener; ServiceBListener buffer event trước khi biết token, deactivate dưới mutex trước khi hủy Handler |
| Callback ngoài framework mutex | [Process.dispatch](https://github.com/Thanhnt-64/SocketDesignService/blob/085a1526794403d66db5eba5a31c753cc67534bb/framework/application/src/Process.cpp#L103) snapshot callback rồi unlock; giảm rủi ro lock khi callback gọi API khác |

## 3. Những điểm cần làm rõ trước khi dùng chung cho TCU

Đây là đề xuất mở rộng/adaptation theo yêu cầu TCU, không phải danh sách lỗi runtime đã tái hiện trong demo. Không thay requirement đã thống nhất bằng framework defaults.

### BTR-01 — Tách publish, ready và stop

**Ưu tiên:** service TCU đầu tiên.

Bản mới đã giữ implementation handle và truyền Implementation& vào callback sau publish. Đây là cải thiện cần giữ; nhận xét cũ “callback chỉ nhận Binder” không còn áp dụng. Tuy vậy, create() vẫn chạy trước khi Process kết nối Driver, nên chỉ nên dựng local objects ở bước này; resolve/call dependency thực hiện sau kết nối.

Đề xuất ghi rõ các bước construct-local → initialize sau connect → mở các API được phép → nhận business work → drain/stop. Đây là ý nghĩa lifecycle, chưa ép mọi service phải kế thừa một base class mới. Với ConfigMgr, đọc R0 có thể cần hoạt động trước khi toàn hệ thống RUNNING; không buộc mọi API đợi chung một cờ READY.

[ServiceA destructor](https://github.com/Thanhnt-64/SocketDesignService/blob/085a1526794403d66db5eba5a31c753cc67534bb/services/service_a/src/ServiceA.cpp#L16) đã deactivate listener, quit Looper rồi join trước khi hủy Handler. [Process.stop](https://github.com/Thanhnt-64/SocketDesignService/blob/085a1526794403d66db5eba5a31c753cc67534bb/framework/application/src/Process.cpp#L154) đợi business callbacks trước khi dừng I/O. Giữ thứ tự này, nhưng cần thêm policy cho service có job chặn lâu và stop deadline. join() không tự có time limit; cần cooperative cancellation/drain và supervisor enforcement theo contract TCU.

Upstream đã ghi HandlerThread là **đề xuất chờ review**. Có thể đóng gói thread + Looper để tránh lặp bootstrap, service vẫn sở hữu từng instance. Trước khi thêm, làm rõ start failure, readiness, quitSafely/drain, post sau stop và stop từ chính Looper thread; không tự coi helper này đã được implement.

### BTR-02 — Giữ caller context khi chuyển thread; cho phép chọn timeout

**Ưu tiên:** trước async/persistent ConfigMgr requests.

[callingPeer](https://github.com/Thanhnt-64/SocketDesignService/blob/085a1526794403d66db5eba5a31c753cc67534bb/framework/application/include/Binder.h#L54) dùng scoped thread_local trong Stub invocation. Cách này hợp lý cho call đồng bộ. Khi post một mutation sang StorageLooper, phải lấy và copy context trước khi rời Stub; worker không thể gọi lại callingPeer() để tìm caller cũ.

Đề xuất accessor trả context theo value, có thể chứa metadata framework hiện có như caller/request/callee/service. Binding bổ sung authenticated principal/session và deadline theo contract TCU. Endpoint ID do Driver đóng dấu chưa tự là quyền truy cập của service/user. Business unit tests nên nhận request/context rõ ràng, không bắt buộc giả một Binder transaction.

Remote.call/ServiceProxy.transact hiện chưa expose timeout, dù [core Proxy.call](https://github.com/Thanhnt-64/SocketDesignService/blob/085a1526794403d66db5eba5a31c753cc67534bb/framework/rpc/include/Proxy.h#L13) có tham số timeout, mặc định 5s. Nên có CallOptions hoặc per-operation policy. Thời gian caller chờ khác hạn admission của mutation; RPC timeout không chứng minh server chưa thay đổi cấu hình. Binder.notify cũng đợi future, cần ghi rõ được gọi ở executor nào và completion xác nhận điều gì.

Giữ hướng shared interface. Cách bridge sang IConfigProvider/trusted context của skeleton cần được chốt khi làm binding, chưa rewrite các declarations trong task review.

### BTR-03 — Cho service chọn dispatch policy và thread budget

**Ưu tiên:** trước parallel API/workload của ConfigMgr.

[Process.h](https://github.com/Thanhnt-64/SocketDesignService/blob/085a1526794403d66db5eba5a31c753cc67534bb/framework/application/include/Process.h#L52) cố định 2 business workers và 2 I/O workers. [bind](https://github.com/Thanhnt-64/SocketDesignService/blob/085a1526794403d66db5eba5a31c753cc67534bb/framework/application/src/Process.cpp#L17) vẫn dùng core Stub có strand mỗi Stub. Vì vậy, hai workers chưa cho hai lời gọi trên cùng Stub chạy đồng thời; callbacks hoặc API khác vẫn có thể chạy song song và cần đồng bộ shared state.

Đề xuất runtime options cho worker count và policy serial/concurrent theo API khi cần. Không bỏ strand toàn framework: ConfigMgr vẫn cần tuần tự hóa CAS + durable commit. Handler nghiệp vụ có thể dùng chung MainLooper; storage chặn lâu dùng StorageLooper riêng như thiết kế đã bàn. Không tạo thread riêng cho từng manager.

Cần kiểm chứng trường hợp API chờ storage nhưng read/timer vẫn phải tiến được, reverse-call cycles và worker starvation. Thread/RSS/CPU budget trên BBB phải đo khi có workload thật.

### BTR-04 — Nhiều listener, unregister và reconnect

**Ưu tiên:** khi nhiều component trong một process dùng cùng remote event.

Bản mới đã có IServiceBListener, weak ownership và deactivate barrier để callback đang giữ strong reference cũng không chạm Handler sau stop. Đây là điểm tốt, không còn tình huống Process giữ vector Handler của bản 6810e87.

[Process.listen](https://github.com/Thanhnt-64/SocketDesignService/blob/085a1526794403d66db5eba5a31c753cc67534bb/framework/application/src/Process.cpp#L80) vẫn chỉ giữ một callback cho mỗi (peer, service, operation); đăng ký lần sau thay lần trước. onDisconnect cũng là một slot cho cả Process. Hai Proxy objects tới cùng peer/API không tạo hai tuyến event độc lập.

Cách đơn giản là một InputMgr/listener làm owner rồi fan-out nội bộ, đúng như upstream guide. Nếu cần nhiều registrations độc lập, mới thêm token/RAII connection ở runtime. Không hứa unregister có nghĩa callback đã snapshot chắc chắn chưa chạy; service phải giữ deactivate/drain contract.

Khi có reconnect, cần định nghĩa lại resolve/subscription/token và lấy snapshot current state; listener đã deactivate trong demo là một lifecycle dùng một lần, chưa là recovery/resubscribe workflow của ConfigMgr. Có thể cân nhắc subscription guard để cleanup ở cả normal và exception paths, nhưng destructor không nên âm thầm thực hiện RPC chặn vô hạn.

### BTR-05 — Thống nhất business errors và giới hạn tài nguyên

**Ưu tiên:** khi đưa business API thật vào adapter.

Demo scalar codecs phù hợp ví dụ. Với ConfigMgr, cần ánh xạ rõ domain Result/Error, transport failure và unexpected exception. Queue-full hoặc validation reject khác RPC timeout; không tự retry mutation chỉ vì client không nhận reply.

Api trait có thể bổ sung version/schema khi thực sự có compatibility contract. Queue/event/pending storage cần count/byte limits theo profile TCU; framework không chứa business rules của từng service. Giới hạn 64 events của demo chưa tự trở thành quota cho mọi service.

### BTR-06 — Export reusable build target cho service ngoài submodule

**Ưu tiên:** khi compile service TCU đầu tiên.

Makefile upstream link trực tiếp object files và service rules trỏ vào services/<name> của chính upstream. Target libs compile objects, chưa export một BinderSocket library target để service ngoài repository sử dụng thuận tiện.

Đề xuất reusable target và include/link contract rõ ràng, qua Make include hoặc CMake target tùy toolchain được chốt. TCU services không cần copy core hoặc sửa submodule mỗi lần thêm service. Chỉ link các API dependencies cần thiết. Chưa đổi build system trong task này.

## 4. Ánh xạ vào layout TCU

| Vai trò trong upstream | Vị trí TCU đã chọn |
|---|---|
| api/: interface, types, Proxy/Stub/codec | sourceCode/services/<name>/interface/; exact split theo service design |
| include/ và src/: implementation, managers, handlers, bootstrap | sourceCode/services/<name>/service/include/ và service/src/ |
| Process, Binder, RPC/runtime libraries | sourceCode/binderSocket dependency |

Giữ header tree phẳng theo screenshot user. Namespace C++ không quyết định folder tree. API source .cpp nếu cần sẽ bố trí theo template build khi chốt; không tự coi module interface chỉ có headers.

ConfigMgr có thể làm pilot cho format chung sau khi làm rõ BTR-01/02/03. Mỗi service vẫn có business/detail design riêng; không bắt mọi service copy toàn bộ cấu trúc managers của ConfigMgr.

## 5. Evidence và giới hạn

- Suite tại 6810e87 đã PASS trước khi upstream có commit tiếp theo.
- Suite tại 085a152: **PASS, exit0**; build mới ở thư mục /tmp riêng, không dùng kết quả cũ của 6810e87 làm evidence cho pin mới.
- Môi trường: Linux x86_64, GCC14.2.0; standalone Asio1.30.2 trong /tmp, tag asio-1-30-2, commit12e0ce9e0500bf0f247dbd1ae894272656456079. Không cài system packages hoặc đưa dependency này vào parent repo.
- Lệnh latest: `make -j2 test ASIO_INCLUDE=<asio-1-30-2>/asio/include BUILD_DIR=/tmp/tcu-binder-review-085a152` từ binderSocket root. Scratch log: /tmp/tcu-binder-review-085a152.log.

Suite gồm runtime/Looper, transport, protocol, RPC, Driver, three-process integration, logging/rotation/clear và 14 Python tool tests. Các checks mới SIGTERM unsubscribe/Looper shutdown và hai Handler chạy trên cùng Service A Looper, Service B không tạo Looper đều PASS. Build log không có compiler warnings/errors.

Đây là regular upstream suite, chưa ASan/TSan rerun, TCU ConfigMgr integration/SQLite, BBB resource evidence hoặc chứng minh stop deadline5s. Source findings và template suggestions không đồng nghĩa lỗi demo đã tái hiện; compile declarations của ConfigMgr cũng chưa chứng minh native API compatibility.

## 6. Đề xuất bước tiếp theo

Giữ shared interface + Api trait + Process/Binder và quyền service sở hữu Looper/listeners. Bắt đầu bằng lifecycle/readiness/stop và context/timeout; sau đó chốt dispatch/callback ownership cho ConfigMgr pilot. HandlerThread và reusable build target có thể refine trong pilot. Các đề xuất còn chờ thảo luận, chưa tự thành final platform standard.
