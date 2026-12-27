# Project status

Cập nhật ngày 2026-12-27, Asia/Saigon. Repo Thanhnt-64/tcu-platform đang ở branch `feature/build-system`, chưa merge master hoặc tạo baseline release.

## Current working state

- **TASK-048 — [GNU Make và staging](../build.md)**. Build riêng từng executable, cài runtime và tools độc lập qua `DESTDIR`. Xem [kết quả trên host](activity-log.md). Phần build image, xác minh với SDK ARM và chuẩn hóa template service sau khi cập nhật binderSocket vẫn để sau.

- **TASK-047 — ADA theo service_a**. [ADA](../../sourceCode/services/ada/README.md) tách contract, binding, callback, Handler và nghiệp vụ từng request. Client dùng `ADAApi.h` để lấy Proxy. [Kết quả](activity-log.md) gồm 80 PASS, 5 PARTIAL và không có FAIL. Chưa chạy DV2-LONG hoặc kiểm chứng kernel CAN. Đang chờ user review.

- **TASK-046 — Tích hợp binderSocket trực tiếp**. Đã bỏ thư viện support, prefix chung và context bổ sung theo [IPC profile](../architecture/internal-ipc-profile.md). Các service, CLI và SLDD cần rebuild đồng bộ. Kết quả test ở TASK-045 thuộc bản trước thay đổi. Build sạch đạt. [Hồi quy](activity-log.md) có 80 nhóm PASS, 5 PARTIAL và không có FAIL. DV2-LONG chưa chạy, KERNEL-CAN bị chặn.

- **TASK-045 — SLDD +user change bỏ internal Auth:** implementation/review evidence hoàn tất để user review. Một daemon link ADA/Power modules, hai API/module; [guide](../../sourceCode/tools/sldd/README.md), [design](../swe2/sldd-architecture.md), [current IPC profile](../architecture/internal-ipc-profile.md), [fresh evidence](../verification/sldd-verification.md), [checkpoint](sldd-progress.md). Bỏ BinderAuth/HMAC/key registry/role gates/credential startup; native-session ownership và business validation/deadline/generation/CAS/Linux scope giữ nguyên. Existing libcrypto chỉ checksum/fingerprint. Unit29groups, local17/native core9/SLDD7 PASS; external18PASS+5PARTIAL, actual kernel/Linux/UbuntuBBB acceptance vẫn mở. Main author/direct self-review, chưa user/independent acceptance. User yêu cầu push cùng hai log mẫu trong ADA. Case ReadVIN đã xác nhận cả hai dòng INFO.

- **TASK-044 — SYS/SWE documentation sync:** user yêu cầu cập nhật spec sau publication core. [SYS→SWE allocation](../sys3/implementation-allocation.md), [current SYS.3](../sys3/system-architecture.md), [core ICD](../swe3/core-services-interface-contract.md), [verification strategy](../verification/strategy.md) và [review](../verification/spec-sync-review.md) nối requirements/design/code/evidence. Documentation-only; chưa user baseline, không đổi code hoặc acceptance targets.

- **TASK-041 — Power, Connectivity và VehicleData implementation increment:** ba business service/process riêng, native typed binderSocket Interface/Proxy/Stub thật, business state, simulation fixture và reverse callbacks. [Build/demo/source guide](../../sourceCode/core-services.md), [SWE.2](../swe2/core-services-architecture.md), [SWE.3](../swe3/core-services-detailed-design.md), [verification/trace](../verification/core-services-verification.md), [checkpoint](core-services-progress.md). Main là author/tester/direct self-reviewer; user chưa review, không independent review.
- Power quản lý canonical ignition/source, split quality, finite parking epoch/hold/outcome history và advisory idle eligibility. Vehicle decode simulated CAN speed/fuel và giữ projection Power có original clock/generation/cache confidence. Connectivity có layered readiness/probes/Wi-Fi-first policy/override và scoped Linux route adapter; fixture mode không giả Linux effect.
- Controlled unit tests13groups, focused ASAN/UBSAN13groups và native integration9groups PASS. Existing diagnostic fast regression17groups PASS sau shared helper additions. Actual Linux namespace/packet acceptance **BLOCKED** do Cloud thiếu capability; runner có để chạy trên Ubuntu phù hợp. Evidence và giới hạn cụ thể ở verification, không tự đổi tất cả SWE.1 clauses thành Verified.
- ConfigMgr vẫn declaration skeleton theo phạm vi user chọn; LifecycleMgr/HealthMgr chưa executable integration. Fixed profiles và native-session gate fixtures được công bố rõ. `SetPreference` chưa có Config provider trả DEPENDENCY_UNAVAILABLE; không tự bypass desired persistence.
- Diagnostic correction **a6c1095 đã push** theo yêu cầu trước. Bốn service diagnostic dùng native typed binding; không common generic RPC, nlohmann, SQLite hoặc duplicate V1/V2 source. [Guide](../../sourceCode/diagnostic.md), [verification](../verification/ipc-correction-verification.md), [main review](../verification/ipc-correction-main-review.md). Historical kernel acceptance vẫn BLOCKED/TASK-039, chưa Ubuntu/BBB/ISO conformance acceptance.
- Root `.clang-format`, [project SKILL](../../SKILL.md), [Hook wiring](../../Hook.md) và [dependency inventory](../../sourceCode/DEPENDENCIES.md) áp dụng cả7service. Không thêm linked runtime library/submodule update trong increment mới. Main phải review kiến trúc/call path/dependency/lifetime trực tiếp trước publication.

## Scope và gates

SYS.1/2/3 và11service SWE.1 drafts có sẵn; user chọn service trước, app MQTT/NTRIP/SOME-IP để sau. Working engineering profiles/implementation/testing không là user baseline hoặc ASPICE assessment.

1. TASK-042: chạy scoped Linux actual path/route/FIB/canary/capture/recovery/fault/restart/timing tests trên Ubuntu có capabilities; không dùng policy fake để đóng NET-SIM-1. TASK-039 giữ kernel MCU actualwire acceptance riêng.
2. TASK-043: Config owner adoption/persistence, Lifecycle participant/supervisor, Health report và measured native Driver/service aggregate bytes/RSS/CPU/log/overload/soak. Các CP/LP/PP/VD/NET gates còn mở theo [core verification](../verification/core-services-verification.md).
3. TASK-028: chỉ triển khai ConfigMgr business khi được giao; [SWE.2](../swe2/configuration-manager-architecture.md), [SWE.3](../swe3/configuration-manager-detailed-design.md) và `make check-config-declarations` vẫn giữ declaration scope.
4. TASK-024: [strategy draft](../verification/strategy.md) đã có; SoftwareItem allocation và SWE.4/5/6, SYS.4/5 classification. Planned cases không là executed evidence; chưa whole-system acceptance.
5. Diagnostic [DP register](../proposals/diagnostic/open-points.md) giữ remaining policies/DP-015 multi-independentcaller/Ethernet deferred theo user. Không tự mở rộng task đó.

## Publication và lịch sử

Core increment **9d6f645 đã push** theo yêu cầu user. Git xác nhận bản đồng bộ tài liệu fa5dec4 đã có trên origin/project-setup trước đợt SLDD. Chỉ một commit mới mỗi lần user yêu cầu publication; không rewrite published history hoặc merge master.

[Activity log](activity-log.md) giữ diễn biến và rationale, [next-session](next-session.md) là handoff. [V1](diagnostic-v1-progress.md)/[V2](diagnostic-v2-progress.md) là checkpoints lịch sử, không verify source hiện tại.
