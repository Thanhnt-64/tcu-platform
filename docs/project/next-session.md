# Handoff — GNU Make trên feature/build-system

TASK-048 tách từ `feature/ada-service` tại `c5ab7bc`. Đọc [build guide](../build.md) và [kết quả kiểm tra](activity-log.md). Dùng `make help` để xem target. Khi có SDK, kiểm tra lại stage trên ARM. User đang phát triển binderSocket riêng, hoãn chuẩn hóa template service tới khi middleware hoàn thiện.

TASK-047 đã refactor ADA theo [service_a](../../sourceCode/binderSocket/services/service_a). Đọc [ADA](../../sourceCode/services/ada/README.md), [sơ đồ](../swe3/diagrams/ada-components.puml) và [kết quả](activity-log.md) trước khi review. Chỉ áp dụng cho ADA. Các service khác giữ nguyên layout hiện tại.

Đọc [SKILL](../../SKILL.md), [status](status.md), [checkpoint](sldd-progress.md), [run guide](../../sourceCode/tools/sldd/README.md), [current IPC profile](../architecture/internal-ipc-profile.md) và [evidence/main review](../verification/sldd-verification.md).

TASK-046 thay đổi wire sau TASK-045. Đã build sạch tất cả service và CLI, kiểm tra RPC, ownership và SLDD. Xem [kết quả và giới hạn](activity-log.md) của lần chạy mới. Khi triển khai, cập nhật client và service cùng nhau.

TASK-045 có code/spec/test evidence để user review. Một sldd-daemon link static modules ở services/{ada,power}/sldd; tcu-cli là process riêng. Bốn commands: power get-context, power list-holds, ada request TARGET HEX [PHYSICAL|FUNCTIONAL], ada get-stats. Chỉ public typed Proxies được link, không private managers/RPC runtime mới.

User quyết định bỏ internal xác thực: không BinderAuth/HMAC/credential/role gates hoặc TCU_ID/TCU_AUTH_CONFIG startup. Dùng Binder::callingPeer() và payload trực tiếp của service. Đã bỏ prefix chung, cần rebuild clients/services đồng bộ. Session ownership và business guards giữ nguyên; session mới không claim resource cũ. Existing libcrypto SHA256 chỉ checksums/fingerprints, không dependency mới. Không reintroduce auth từ historical specs/evidence. External TLS requirements là scope app riêng.

```sh
make -j2 build-platform build-sldd
make review-check
# terminal riêng, chọn port nhất quán:
build/diagnostic/bin/driver 9000
build/diagnostic/bin/sldd-daemon 9000
build/diagnostic/bin/power-service 9000
# terminal CLI:
build/diagnostic/bin/tcu-cli list
build/diagnostic/bin/tcu-cli power get-context
```

ADA request cần ADA/Remote/local Diagnostic services; guide giữ diagnostic launcher và isolated state setup. Missing provider trả unavailable/deadline, không fake result. Source hashes/reports chỉ đúng snapshot đã ghi; source đổi cần kiểm tra theo impact, không copy old PASS.

Evidence trước khi bỏ prefix chung: units29groups/local17/core9/SLDD7PASS, external18PASS+5PARTIAL; kernel CAN/Linux actual namespace/UbuntuBBB/aggregate resources/Driver restart và real Config/Lifecycle/Health integration chưa accepted. Config giữ skeleton. App MQTT/NTRIP/SOME-IP và multi-independent-caller/Ethernet business deferred.

Main tự author/test/direct self-review; chưa user acceptance hoặc independent review. Không subagents task này. User yêu cầu push SLDD cùng hai log mẫu ADA trên project-setup sau commit fa5dec4. [Hướng dẫn ADA](../../sourceCode/services/ada/README.md) chỉ cách xem hai dòng INFO theo request_id. Checkpoint và Git giữ progress nếu credit reset.
