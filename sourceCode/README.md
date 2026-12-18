# Source code layout

Current work: [Diagnostic V2](diagnostic-v2.md); [checkpoint](../docs/project/diagnostic-v2-progress.md) và [verification](../docs/verification/diagnostic-v2-verification.md) là current scope/evidence.

Hiện tại: [Diagnostic V1 — build/run/source map](diagnostic-v1.md), [thiết kế](../docs/swe3/diagnostic-v1-design.md), [verification](../docs/verification/diagnostic-v1-verification.md). ADA/RemoteDiag/MCU là process riêng; các draft typed cũ vẫn giữ để regression.

User chọn cấu trúc này ngày 2026-12-14:

```text
sourceCode/
├── binderSocket/                  # SocketDesignService, Git submodule
└── services/
    └── configuration/
        ├── interface/             # public *.hpp đặt trực tiếp ở đây
        └── service/
            ├── include/           # private *.hpp đặt trực tiếp ở đây
            └── src/               # *.cpp
```

## Quy ước cho các service tiếp theo

Mỗi business service có một module `services/<service-name>/`, chia `interface/` và `service/`. Public API/contracts đặt trực tiếp trong `interface/`; header nội bộ trong `service/include/`; implementation/source trong `service/src/`. Không có tầng folder `tcu/config` hoặc `tcu/config/service` trong include tree.

Theo screenshot user làm rõ ngày 2026-12-14, ConfigMgr dùng include ngắn như `#include "IConfigMgr.hpp"` hoặc `#include "Contracts.hpp"`, và build cấp đúng include directories cho target. Namespace C++ `tcu::config`/`tcu::config::service` và API signatures giữ nguyên; cấu trúc thư mục không bắt buộc lặp namespace. Private include directories không được export chung cho mọi service.

Template build/bootstrap/IPC/lifecycle chuẩn sẽ được thống nhất khi triển khai service/app cụ thể đầu tiên, rồi tái sử dụng cho các service sau. Thiết kế business, managers và units chi tiết vẫn theo từng service; đây là repository/header layout, chưa tự chốt business implementation template.

Đọc [ConfigMgr module](services/configuration/README.md) và [SWE.3](../docs/swe3/README.md). Spec vẫn ở `docs/`; không đặt một bản spec trùng trong source tree.

User tạm chuyển sang [RemoteDiag](services/remotediag/README.md) ngày2026-12-15, sau đó yêu cầu implement draft binderSocket: module `services/remotediag/` có đúng ba cặp `.h/.cpp` cho IRemoteDiagMgr, RemoteDiagMgr và RemoteDiagInputMgr. Theo tên file user chọn, public `.h` và `.cpp` ở `interface/`, private `.h` trực tiếp `service/include/`, implementation `.cpp` ở `service/src/`. Giữ header tree phẳng và include ngắn; quy ước `.hpp` trong tree ConfigMgr không buộc RemoteDiag đổi tên `.h`. Bản draft đã có shared interface/Proxy/Stub/Api, codec, runService bootstrap và MainLooper/InputMgr. Ba API trả NotImplemented khi chưa có Diagnostic/MCU backend. Service main dưới macro ở file root .cpp; client fixture sinh trong ignored build directory, không thêm production C++ files.

User tiếp tục [ADA draft](services/ada/README.md) ngày2026-12-16: module services/ada có ba cặp .h/.cpp IADAMgr, ADAMgr, ADAInputMgr cùng layout phẳng. Một tester API Execute nhận logical request, validate physical CURRENT_TCU22F190 rồi gọi RemoteDiag typed Proxy. Main dưới macro trong root .cpp, fixture client sinh ở build/; chưa thêm backend nghiệp vụ. Bảng trace Markdown trong module phân biệt phần code/test đã có với requirement chưa hoàn tất.

## binderSocket dependency

- Upstream: [Thanhnt-64/SocketDesignService, branch dev](https://github.com/Thanhnt-64/SocketDesignService/tree/dev).
- Checkout đầu tiên: `ff7498ae8e0a16435867829db87bae4a4802264d` ngày 2026-12-14. Gitlink của parent repo là source version authority; branch `dev` trong `.gitmodules` chỉ ra nhánh upstream để cập nhật có chủ đích.
- Pin hiện tại: `085a1526794403d66db5eba5a31c753cc67534bb`, cập nhật từ `dev` theo yêu cầu user cùng ngày. Commit mới thêm Process/Binder, bootstrap runService và shared typed interfaces; [review service template v0](../docs/verification/bindersocket-service-template-review.md) ghi đánh giá và các điểm cần thảo luận trước khi chuẩn hóa cho TCU.
- User báo đã test tương đối ổn định; đây là user-reported evidence, chưa là ConfigMgr/TCU integration evidence. Code upstream được giữ nguyên, gồm cả demo/tests/tools của chính repo đó; không coi các demo A/B là service TCU đã implement.
- Các required adapters trong ConfigMgr vẫn declaration-only; clone dependency không tự link hoặc sửa core dispatch. Source `Stub` ở commit này vẫn serialize invocation bằng strand; concurrency requirements được đánh giá khi chuẩn hóa binding cho service cần dùng.

Lấy đầy đủ checkout đã pin:

```sh
git submodule update --init --recursive
git -C sourceCode/binderSocket rev-parse HEAD
```

Khi clone từ đầu có thể dùng `git clone --recurse-submodules --branch project-setup <tcu-platform-url>`. Không tự chạy update-remote trong build/check: một lần cập nhật IPC cần pin commit mới và giữ evidence tương ứng. Source dependency có Git history riêng; khi sửa IPC sau này, parent repo cần trỏ tới commit upstream có thể lấy lại được.

## Kiểm tra hiện tại

Chạy `make check-config-declarations`, `make check-remotediag-declarations`, `make check-ada-declarations` và `python3 tools/check_specs.py` ở repo root. Các lệnh kiểm tra skeleton C++/tài liệu, không thay suite upstream hoặc functional tests. Hướng dẫn build/test IPC ở [binderSocket README tại pin hiện tại](https://github.com/Thanhnt-64/SocketDesignService/blob/085a1526794403d66db5eba5a31c753cc67534bb/README.md). Suite upstream đã chạy PASS trên Linux x86_64 khi review pin mới; phạm vi, môi trường và giới hạn ở review record. RemoteDiag đã có host IPC integration smoke qua Driver thật bằng `make test-remotediag`; chưa backend diagnostic/BBB tests. Source upstream không sửa; V1 dùng downstream build adaptation riêng đã ghi ở hướng dẫn trên. `make build-remotediag` build review service/client, ASIO_INCLUDE chọn đường dẫn standalone Asio nếu không nằm ở /usr/include; chi tiết ở module README. ADA dùng `make build-ada`/`make test-ada` cho chuỗi tester/ADA/RemoteDiag qua Driver; các service là process riêng.
