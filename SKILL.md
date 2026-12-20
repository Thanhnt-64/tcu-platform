# TCU project development skill

Áp dụng cho repository này. Đây là project skill, không phải global Codex personalization. Đọc cùng AGENTS.md và spec của subsystem trước khi sửa code.

## Mẫu service do user chọn

- Đọc [service_a](sourceCode/binderSocket/services/service_a) ở pin hiện hành trước khi thiết kế hoặc sửa một service. Đối chiếu cả hai phía của RPC và event trong service_b. Lấy service_a làm mẫu về cấu trúc, cách đặt tên, lifecycle và format. Giữ các lệnh test của demo trong demo.
- ADA áp dụng mẫu trước. Đổi api/ thành interface/, giữ include/ và src/ cùng cấp. IADAMgr.h khai báo contract thuần. ADAApi.h và ADAApi.cpp định nghĩa binding. Manager sở hữu trực tiếp Binder, Looper, Handler, Listener và worker. main.cpp chỉ khởi chạy qua runService.
- Dùng API sẵn có của binderSocket. Xử lý RPC đồng bộ trên Binder worker. Listener chuyển sự kiện sang Handler của Looper khi cần. Dừng callback trước khi đóng queue và join worker trước khi hủy Handler.
- Chỉ tách nghiệp vụ có trách nhiệm cụ thể. Khi thấy cần thêm design pattern, abstraction, thư viện hoặc cơ chế kỹ thuật, giải thích nhu cầu và trao đổi với user trước khi thêm. Không tự dùng PImpl, Singleton hoặc wrapper IPC làm mặc định.
- Đối chiếu layout và component với mẫu khi review. Không tự đổi các service khác theo ADA khi chưa được giao.

## Kiến trúc và IPC

- Một business service là một process. Tái sử dụng sourceCode/binderSocket; không tạo transport, registry, generic RPC runtime hoặc service dispatcher thứ hai.
- Public interface có các business methods cụ thể; Proxy kế thừa native ServiceProxy<Interface>, Stub kế thừa native ServiceStub<Interface>. Api trait khai báo Interface/Proxy/Stub/id/name.
- Khai báo và binding thực sự nằm trong services/<name>/interface. Interface class có thể pure virtual, nhưng Proxy/Stub và payload codecs phải có implementation .cpp. Không dùng alias generic Invoke để giả một business interface.
- Service gọi service qua native Binder::getService<Api>() và method của typed Proxy; không gọi generic Call(serviceName,operationString,Json).
- DTO C++ và bounded binary payload codec thuộc contract của service. Framing, routing, correlation, executor và connection lifecycle thuộc binderSocket.
- Theo mẫu binderSocket services/service_b, Proxy truyền ipc::Bytes trực tiếp cho transact. Dùng IntegerCodec cho field 32 bit, Binder::callingPeer() trên thread của Stub khi cần kiểm tra owner. Không thêm prefix chung, caller context thứ hai hoặc thư viện support quanh Binder. Phân biệt deadline nghiệp vụ với timeout của middleware.
- Tách event callback và sync RPC theo execution model đã chọn; không giữ business mutex qua external blocking call. Giữ absolute deadline, resource ownership và stop/drain invariants.

## Source và version

- ADA và service mới theo mẫu trên. Các service đã có giữ layout hiện tại cho tới khi được giao chuyển đổi. Đặt public headers trực tiếp trong interface/.
- Chỉ một implementation hiện hành. Increment V1/V2 là mốc Git/report, không tạo manager/interface/runtime song song mang suffix V1/V2.
- Nâng cấp implementation hiện có; xóa code superseded thay vì giữ draft executable cạnh bản đang chạy. Lịch sử nằm trong Git và verification artifacts.
- Không commit generated binaries, caches, credentials hoặc raw logs có secret.

## Dependency và format

- Không tự thêm/vendoring thư viện hoặc package runtime vì tiện. Đối chiếu dependency hiện có và yêu cầu thật; thay đổi dependency phải được nêu rõ để user quyết định trước khi đưa vào design.
- User đã yêu cầu gỡ nlohmann và generic JSON RPC. Không thay bằng thư viện JSON khác hoặc tự viết một JSON DOM mới trong production.
- Dùng .clang-format ở root, clang-format18.1.8 cho code của dự án. Không gộp function/if/loop block thành một dòng. Không format vendor/submodule thay mặt upstream.
- Kiểm format qua make format-check; cập nhật qua make format. Interface, tests và implementation cùng một style.

## Review bắt buộc của main agent

Trước khi báo xong hoặc publish, main agent phải trực tiếp kiểm tra:

1. Đối chiếu từng yêu cầu user/spec với diff, kể cả layout, dependency và cách dùng middleware; không chỉ kiểm code có chạy.
2. Lần theo một call thực từ client Proxy qua native binder/Stub đến business method rồi response; kiểm cả local và external route.
3. Kiểm public API có implementation, không dead/stub code, không duplicate version tree và không generic wrapper thay binding đã thống nhất.
4. Kiểm lifecycle, concurrency, timeout/cancel, memory/resource bounds, error semantics và feature capability gates.
5. Chạy format/architecture guards, compile và tests phù hợp với impact. Không sửa assertion chỉ để pass hoặc lấy unit fakes thay kernel evidence.
6. Cập nhật docs, dependency manifest, trace và checkpoint. Ghi rõ author, self-review, independent test/review và phần BLOCKED.

Agent tester không thay main agent làm architecture review. Test PASS không chứng minh design đúng yêu cầu. Main agent chịu trách nhiệm kết luận cuối.

## Persistence và publication

- Cập nhật checkpoint khi có quyết định, source thay đổi, failure hoặc test milestone; ghi command/report/next step để credit reset tiếp tục được.
- Preserve user edits. Không rewrite published history. Mỗi publication một commit mới trên branch đã thống nhất; merge master cần chỉ đạo riêng.
- Hook.md mô tả automation thật; Markdown tự nó không phải executable hook. Không đánh PASS cho check chưa thực thi.

## User change — internal IPC, SLDD

User explicitly removed the added authentication/credential roles. Do not reintroduce HMAC, role gates, TCU_ID/TCU_AUTH_CONFIG or a new security dependency without user direction. [Internal IPC profile](docs/architecture/internal-ipc-profile.md) supersedes old auth assumptions: keep native session ownership, request/operation IDs, deadlines/generations/schema/CAS/Linux scope guards. No authentication/security assurance claim. Existing libcrypto SHA256 remains only for persistent checksums/content fingerprints. SLDD modules are debug tooling, live under each service/sldd and link into one daemon; local command registry does not replace business typed RPC interfaces. First ADA and Power expose only two methods each.
