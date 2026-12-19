# Configuration service module

Internal IPC hiện hành không dùng Auth/HMAC/credential/role ACL theo user. [Profile](../../../docs/architecture/internal-ipc-profile.md) giữ native-session ownership và business guards; rebuild clients/services cùng nhau. Các report lịch sử bên dưới chỉ áp dụng revision được ghi.

- [interface](interface/IConfigMgr.hpp): IConfigMgr/IConfigListenMgr, DTOs, Proxy và codec/binding contracts dùng bởi consumer.
- [service](service/README.md): root/sáu component, storage worker, server Stub và runtime adapters.
- [SWE.3 detailed design](../../../docs/swe3/configuration-manager-detailed-design.md) và [function contracts](../../../docs/swe3/configuration-function-contracts.md): ownership, method intent, flows và phần refine khi implement.

Layout được gom vào module này theo user ngày 2026-12-14. ConfigMgr tiếp tục là C++17 declaration skeleton; chưa business function bodies hoặc executable service. Dùng IPC dependency ở `sourceCode/binderSocket` khi bước service integration được triển khai, giữ cùng format đã chuẩn hóa sau đó cho các service tiếp theo.

Từ repo root chạy `make check-config-declarations`. Public headers nằm trực tiếp trong `interface/`; private headers trong `service/include/`; source `.cpp` trong `service/src/`, đúng screenshot user ngày 2026-12-14. Include dùng tên header ngắn qua include directories của target. Namespace/API signatures giữ nguyên; template implementation sẽ được refine khi làm service/app đầu tiên.
