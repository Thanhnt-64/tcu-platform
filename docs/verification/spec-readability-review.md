# Service specs — đối chiếu sau biên tập cách đọc

Ngày: 2026-12-06, Asia/Saigon. Author/reviewer: root assistant tự biên tập và tự đối chiếu. Chưa có independent peer review mới, user acceptance cho nội dung nghiệp vụ hoặc product verification.

## 1. Yêu cầu của user và phạm vi

User review mẫu SWE-CFG-008 rồi chọn giữ **mục đích nghiệp vụ → yêu cầu chính xác → giới hạn/xử lý lỗi**, bỏ ví dụ và cách kiểm chứng trong từng requirement. Yêu cầu áp dụng cho các service specs khác có cùng vấn đề khó đọc.

Đợt này biên tập 22 file SRS/contract/catalog/profile của 11 service trong [SWE.1 index](../swe1/README.md), thêm [cách đọc/thuật ngữ](../swe1/reading-guide.md). Không soạn app specs đang defer. Các work-in-progress SWE.2/Q&A đã có được giữ, không tự trả lời CFG-AQ-001.

| Service | Requirement definitions được biên tập |
|---|---|
| ADA | 13 SWE-ADA |
| RemoteDiag | 24 SWE-RD |
| Diagnostic local và data catalog | 26 SWE-DIAG +20 SWE-DATA |
| MCU, network/transport profiles | 30 SWE-MCU +24 SWE-MNET +20 SWE-MTR |
| PowerMgr | 32 SWE-PWR |
| LifecycleMgr | 34 SWE-LCM |
| ConfigMgr | 36 SWE-CFG |
| HealthMgr | 32 SWE-HLT |
| Connectivity | 36 SWE-NET |
| VehicleData | 32 SWE-VD |
| Positioning | 36 SWE-POS |

Tổng: 395 SWE definitions trong14 file có requirements; tám companion files còn lại có phần vai trò, trách nhiệm và thuật ngữ trước dữ liệu tra cứu. Các SRS diagnostic và MCU ICD còn được viết lại phần giải thích flow/API/error/recovery. Bảng định dạng fields, encoding và dữ liệu tham chiếu được giữ để tra cứu.

## 2. Cách thay đổi trình bày

- Mỗi ID thành một heading có anchor ổn định, tiêu đề tiếng Việt và mục đích riêng theo nghiệp vụ; phần nghĩa vụ được diễn đạt lại thành các ý ngắn.
- Điều kiện từ chối, giới hạn và thông tin phải giữ khi lỗi được tách khi phù hợp; không tách một điều kiện khỏi phạm vi mà nó chi phối.
- Parent, case và deferred gate của các bảng requirements cũ được giữ trong bảng truy vết thu gọn sau từng nhóm. Không thêm narrative example hoặc testcase procedure vào từng requirement.
- Case/vector sections đã có là tài sản kiểm chứng riêng và được giữ, không bị xóa theo việc rút gọn mẫu yêu cầu. Trạng thái NOT RUN không đổi.
- tools/check_specs.py được cập nhật để nhận cả heading definitions và bảng definitions cũ; ID links trong bảng truy vết là tham chiếu, không đếm như definitions mới.

## 3. Basis và giới hạn của đối chiếu

Published source trước đợt biên tập là project-setup@8cae10bce28969c16d008e09f07af721fa3f26ec. Các service files được chụp trước chỉnh sửa trong workspace tạm; Git giữ source đã publish. Handoff/Q&A khởi tạo trước task này còn local và được bảo toàn.

Đối chiếu bao gồm ID theo từng file, parent/case/gate cells, số và inline code trong từng requirement, API/field/error symbols, reference tables, code-fenced vectors và PlantUML sources. Những kiểm tra này hỗ trợ phát hiện mất dữ liệu, không tự chứng minh tương đương ngữ nghĩa; assistant còn đọc đối chiếu các điều kiện nhạy cảm về retry, admission, expiry, source quality, generation, stop và partial data.

Audit đầu đã bắt được thiếu diễn giải explicit OFF ở SWE-LCM-005 và các chi tiết của hai paragraph MCU ICD về terminal retention5s, overflow khi caller không ACK, bridge disconnect grace5s/underlying30s, profile pinning và UART future scope. Đã bổ sung trước đối chiếu cuối. Chuỗi `03.2C` ở văn bản gốc là hai ký hiệu `03` và `2C` dính vào dấu câu, không phải số thập phân; bản viết lại tách đúng hai subfunctions. Các từ dính như perbranchTX/unACKed/incompleteISOtpPDU được tách thành prose rõ, không đổi wire fields.

MCU ICD vẫn giữ optional reference binding lịch sử, đồng thời chỉ rõ binding platform phải theo ADR-002 đã chọn SocketDesignService. Không chọn transport/schema mới hoặc đóng IPC gates trong task này. Các CP/LP/PP/DP và service-specific gates vẫn giữ authority/phạm vi cũ.

Các peer reviews/hashes cũ thuộc revision đã được review trước đó. Đợt biên tập này không tự cập nhật chúng thành bằng chứng independent review của source hiện tại và không nâng Proposed thành baseline.

## 4. Kết quả kiểm tra cuối

Đối chiếu source sau khi biên tập hoàn tất:

- PASS:395 stable SWE definitions, đúng tập ID theo từng file, mỗi mục có purpose/exact rule và anchor ổn định; bảng truy vết của mỗi ID giữ nguyên parent/case/gate cells gốc.
- PASS: tập giá trị số, inline code và symbolic constants của từng requirement gốc vẫn có trong phần nghĩa vụ tương ứng. Các từ ghép prose được tách rõ được kiểm tra riêng; đây không là chứng minh hình thức về tương đương ngữ nghĩa.
- PASS:1.206 dòng reference-table gốc ngoài bảng requirements và cả4 code-fenced reference blocks được giữ nguyên. Các `.puml`, JSON vectors và product source không bị thay đổi trong diff.
- `python3 tools/check_specs.py`: exit0,618 relative file targets/559 unique SYS+SWE definitions/29 PlantUML envelopes. Checker nhận cả legacy tables lẫn headings; kiểm tra cấu trúc không validate Markdown anchors tổng quát hoặc nghiệp vụ.
- `git diff --check` và `git diff --cached --check`: exit0. Staged scope36files, gồm service specs, quy ước/handoff, các ConfigMgr SWE.2 kickoff notes còn local từ trước và checker; không push trong task này.

Manifest đối chiếu trước biên tập có SHA-256 `eb1db84229a0a8e85c1e44bf6c3056d3bbbfc0c33f427a2165dd5386a20c4798`; source đã publish có thể truy lại từ commit nêu ở §3. Audit script/snapshots là workspace tạm, không được coi product test assets.

Không chạy implementation, protocol, disk-crash, route mutation, fault injection, benchmarks hoặc BBB actions. Không render/kiểm cú pháp PlantUML lại vì sources không đổi; chỉ kiểm envelope bằng tool chung. Product cases vẫn NOT RUN, profile/deferred gates giữ nguyên.
