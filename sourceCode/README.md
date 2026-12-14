# Source code layout

User chọn cấu trúc này ngày 2026-12-14:

```text
sourceCode/
├── binderSocket/                  # SocketDesignService, Git submodule
└── services/
    └── configuration/
        ├── interface/             # API, DTOs, listener, Proxy contracts
        └── service/               # managers, worker, server/runtime adapters
```

## Quy ước cho các service tiếp theo

Mỗi business service có một module `services/<service-name>/`, chia `interface/` và `service/`. Public API/contracts ở interface; implementation/business ở service. Include namespace của ConfigMgr vẫn là `tcu/config/...`; chuyển vị trí source không đổi API hoặc gộp các business process.

ConfigMgr hiện giữ các folder `include/` và `src/` đã có bên trong hai phần trên. Template build/bootstrap/IPC/lifecycle chuẩn sẽ được thống nhất khi triển khai service/app cụ thể đầu tiên, rồi tái sử dụng cho các service sau. Thiết kế business, managers và units chi tiết vẫn theo từng service; đây mới là quy ước repository layout, chưa tự chốt một implementation template.

Đọc [ConfigMgr module](services/configuration/README.md) và [SWE.3](../docs/swe3/README.md). Spec vẫn ở `docs/`; không đặt một bản spec trùng trong source tree.

## binderSocket dependency

- Upstream: [Thanhnt-64/SocketDesignService, branch dev](https://github.com/Thanhnt-64/SocketDesignService/tree/dev).
- Checkout đầu tiên: `ff7498ae8e0a16435867829db87bae4a4802264d` ngày 2026-12-14. Gitlink của parent repo là source version authority; branch `dev` trong `.gitmodules` chỉ ra nhánh upstream để cập nhật có chủ đích.
- User báo đã test tương đối ổn định; đây là user-reported evidence, chưa là ConfigMgr/TCU integration evidence. Code upstream được giữ nguyên, gồm cả demo/tests/tools của chính repo đó; không coi các demo A/B là service TCU đã implement.
- Các required adapters trong ConfigMgr vẫn declaration-only; clone dependency không tự link hoặc sửa core dispatch. Source `Stub` ở commit này vẫn serialize invocation bằng strand; concurrency requirements được đánh giá khi chuẩn hóa binding cho service cần dùng.

Lấy đầy đủ checkout đã pin:

```sh
git submodule update --init --recursive
git -C sourceCode/binderSocket rev-parse HEAD
```

Khi clone từ đầu có thể dùng `git clone --recurse-submodules --branch project-setup <tcu-platform-url>`. Không tự chạy update-remote trong build/check: một lần cập nhật IPC cần pin commit mới và giữ evidence tương ứng. Source dependency có Git history riêng; khi sửa IPC sau này, parent repo cần trỏ tới commit upstream có thể lấy lại được.

## Kiểm tra hiện tại

Chạy `make check-config-declarations` và `python3 tools/check_specs.py` ở repo root. Hai lệnh kiểm tra ConfigMgr declarations và tài liệu của dự án, không thay suite upstream hoặc functional tests. Hướng dẫn build/test IPC ở [binderSocket README tại commit đã clone](https://github.com/Thanhnt-64/SocketDesignService/blob/ff7498ae8e0a16435867829db87bae4a4802264d/README.md); task đổi layout không sửa source upstream hoặc khởi động demo/process/hardware.
