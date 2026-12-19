# Working agreement

- Latest user direction: implement SLDD for ADA/Power (two APIs each), and remove added internal BinderAuth/HMAC/credential role gates. Follow [current IPC profile](docs/architecture/internal-ipc-profile.md); preserve native-session ownership and business guards, do not reintroduce authentication assumptions from historical specs.

- Trước mọi task code/review, đọc [project SKILL.md](SKILL.md). User review mới nhất yêu cầu native binderSocket typed interfaces/Proxy/Stub, một implementation hiện hành, không nlohmann/generic JSON RPC, format theo root .clang-format. Main agent trực tiếp review compliance trước publish; các draft/version-specific instructions phía dưới là lịch sử và không cho phép giữ duplicate implementation.

- Đọc README, docs/project/status.md, workflow.md, backlog.md và câu hỏi mở đầu phiên.
- Trao đổi bằng tiếng Việt; giữ thuật ngữ kỹ thuật khi hữu ích.
- User và assistant cộng tác ở nhiều vai trò. Ghi đúng ai đề xuất, ai review; self-review không phải independent review.
- Không coi phương án assistant từng đề xuất là quyết định user đã chấp thuận.
- Hỏi khi thiếu thông tin làm thay đổi scope, phần cứng, chi phí hoặc quyết định khó đảo ngược. Tiếp tục công việc độc lập không bị chặn.
- User chốt automotive business platform: mỗi business service độc lập một process; application tách trên platform, adaptation/simulation tách dưới. Không tự gộp business services thành monolith để giảm process count. Libraries/utilities không mặc định thành service. Danh sách process cụ thể còn được refine qua SWE.1/2.
- Không tạo sub-agent trừ khi user yêu cầu rõ.
- Không ghi credential, SIM secret, certificate private key hoặc Wi-Fi password vào Git/log.
- Không tự thay driver, pinmux, nguồn điện hay firmware thiết bị thật khi chưa rõ setup và tác động.
- Cập nhật tài liệu cùng thay đổi implementation. Dùng ID ổn định và relative Markdown links.
- Task Done cần evidence và review status; không tự ghi user đã review.
- Ghi docs/project/activity-log.md theo phiên/milestone, mục mới ở đầu; không tạo journal/mục cho từng push. Cập nhật mục đang làm nếu cùng phiên. Khi dài, archive theo quý và giữ link. ADR cũ giữ lại, đánh dấu superseded khi thay thế.
- Git commit cục bộ theo thay đổi có ý nghĩa; không tự push/publish. Không đặt Git identity giả cho user.
- Tham chiếu tinh thần ASPICE, không tuyên bố compliance hay capability level.
- Mọi diagram dùng PlantUML source .puml; không dùng Mermaid. Link source từ spec, tránh code trùng.
- Service specs theo [quy ước đọc](docs/swe1/reading-guide.md) user chọn2026-12-06: mục đích nghiệp vụ → yêu cầu chính xác → giới hạn/xử lý lỗi; không thêm ví dụ hoặc procedures trong từng requirement. Giữ ID và bảng truy vết/case/vector ở phần riêng; giải thích vai trò và thuật ngữ trước các field kỹ thuật.
- User cho phép tạo/sửa commit chưa push trong lúc thảo luận; chỉ push khi chốt nội dung và user xác nhận. Không rewrite commit đã chia sẻ.
- Mỗi đợt push chỉ một commit mới: amend/squash các commit chưa push trước bàn giao. Không amend hoặc force-push lịch sử đã chia sẻ nếu chưa được yêu cầu.
- ConfigMgr SWE.3: user ngày 2026-12-07 chọn define đầy đủ khung class/function/data types và luồng trước; C++ hiện chỉ declaration skeleton. Business bodies làm sau theo increment, không tự fill toàn bộ logic trong vòng dựng khung.
- RemoteDiag ngày 2026-12-15: user chọn đúng ba cặp RemoteDiagMgr.h/.cpp, RemoteDiagInputMgr.h/.cpp, IRemoteDiagMgr.h/.cpp và 2–3 API; sau đó yêu cầu implement draft để review binderSocket. Hiện cho phép typed Proxy/Stub/Api, review codec/types, runService bootstrap, MainLooper/InputMgr và ba API Execute/ContinueReceive/Cancel trả lỗi draft rõ ràng khi chưa có backend. Giữ sáu production C++ files; fixture client generate trong ignored build directory, entry point service tạm nằm dưới macro trong RemoteDiagMgr.cpp. InputMgr nhận external events, không đổi sync RPC/MCU responses thành event queue. Backend business/timer/UDS policies theo DP vẫn để sau; không tự mở rộng thành full SWE.2/3 hoặc thêm managers.
- ADA ngày2026-12-16: user yêu cầu tiếp draft sau RemoteDiag. Working increment dùng sáu C++files IADAMgr/ADAMgr/ADAInputMgr, một tester API Execute và typed binderSocket Proxy/Stub; physical CURRENT_TCU22F190 validate rồi gọi RemoteDiag thật. Profile giới hạn là engineering draft, chưa thay SWE.1. External/PN/session/functional/TesterPresent/queue/UDS response policy giữ DP gates; không tự thêm public lifecycle/progress API hoặc fake success.
- Source layout user chọn ngày 2026-12-14: sourceCode/services/<service-name>/{service,interface}; IPC dependency ở sourceCode/binderSocket (SocketDesignService, branch dev, Git submodule pinned theo parent commit). Template triển khai chuẩn sẽ được refine khi làm service/app cụ thể đầu tiên; business/detail design theo từng service, không tự dựng framework/template mới trong task đổi layout.
- User làm rõ bằng screenshot: public headers trực tiếp trong interface/*.hpp; private headers trong service/include/*.hpp và .cpp trong service/src/. Không tạo tầng thư mục include/tcu/config hoặc tcu/config/service; #include dùng tên header phù hợp include directories của target, namespace C++ giữ riêng theo service.
- Trước diagnostic design/code đọc docs/proposals/diagnostic/open-points.md; giải quyết hoặc scope-out rõ các DP liên quan, không dùng unaccepted default làm requirement.

- Diagnostic V1 user authorization tiếp sau ADA draft: implement MCU/RemoteDiag/ADA thông luồng, ba coder và một independent tester, root điều phối; user yêu cầu push sau hoàn tất. Giới hạn sáu-file/declaration-only của các increment cũ không áp cho V1 này. Đọc docs/project/diagnostic-v1-progress.md và docs/swe3/diagnostic-v1-design.md trước resume; luôn checkpoint khi có finding/test mới. V1 userspace SIMCAN không thay kernel MCU-SIM-1 baseline, giữ implementation/test gaps rõ. Một commit mới mỗi push; không rewrite history đã publish.

- Diagnostic V2: user yêu cầu hoàn thiện tiếp sau V1f22c1ca; cho implement kernel MCU backend, local Diagnostic service riêng và kiểm chứng phần còn thiếu. Đọc docs/project/diagnostic-v2-progress.md để resume; giữ onebusinessservice/process, V1publishedhistory khôngrewrite. Root điều phối3coder/test roles theo authorizationdiagnostic đã có, state/testevidence persist khi quota ngắt.
