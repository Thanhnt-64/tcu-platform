# ConfigMgr — C++17 declaration skeleton

Khung SWE.3 theo yêu cầu user ngày 2026-12-07. Có class, interface, data types và method declarations; chưa có function bodies nghiệp vụ hoặc executable service.

Đọc [SWE.3 detailed design](../../../../docs/swe3/configuration-manager-detailed-design.md) để xem ownership, luồng gọi và thứ tự triển khai. Public API ở [sourceCode/services/configuration/interface](../interface/include/tcu/config/IConfigMgr.hpp); các manager ở [service headers](include/tcu/config/service/ConfigMgr.hpp).

[Function contracts](../../../../docs/swe3/configuration-function-contracts.md) bổ sung điều kiện gọi/output/effects/errors cho các method. [Review record](../../../../docs/verification/configuration-swe3-review.md) giữ 36-ID unit trace và phân biệt compilation/syntax checks với runtime tests.

Từ repo root, chạy `make check-config-declarations` với GCC/Clang hỗ trợ C++17. Target kiểm tra từng header độc lập và các declarations khi include cùng nhau; không link, không khởi động process, không kiểm chứng behavior hoặc kết nối IPC/SQLite.

SocketBindings chỉ khai báo adapter cho SocketDesignService đã chọn. Source upstream đã checkout ở `sourceCode/binderSocket`, nhánh dev; [README upstream](https://github.com/Thanhnt-64/SocketDesignService/blob/ff7498ae8e0a16435867829db87bae4a4802264d/README.md) mô tả build/test riêng. ConfigMgr chưa include/link native framework, sửa Stub dispatch hoặc thêm SQLite dependency. Các method chưa được định nghĩa nên gọi/instantiate chúng sẽ cần implementation trước khi link được chương trình. Không có method trả success giả hoặc tự báo READY/APPLIED.
