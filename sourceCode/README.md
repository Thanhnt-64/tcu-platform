# Source code layout

[Hướng dẫn GNU Make](../docs/build.md) gồm build từng service, test và cài vào thư mục staging.

Bắt đầu tại [Diagnostic — build/run/source map](diagnostic.md), [thiết kế typed binding](../docs/swe3/diagnostic-design.md) và [verification hiện hành](../docs/verification/ipc-correction-verification.md). Chỉ một implementation cho mỗi service; increment cũ lưu trong Git.

[Power / Connectivity / VehicleData](core-services.md) có build/demo/native API/source map và Linux host runner riêng; [verification/trace](../docs/verification/core-services-verification.md) ghi phạm vi implemented/tested và dependency/target gaps.

```text
sourceCode/
├── binderSocket/                 # SocketDesignService, pinned Git submodule
├── services/
│   ├── *.h                       # shared data fields, deadlines, Linux IDs, hex, fingerprints
│   ├── configuration/            # declaration skeleton
│   ├── ada/
│   │   ├── interface/            # IADAMgr.h, Types.h, ADAApi.h/.cpp
│   │   ├── include/              # private headers
│   │   ├── src/                  # main, manager, handler, listener, business
│   │   ├── sldd/
│   │   └── tests/
│   ├── remotediag/
│   ├── mcu/
│   ├── power/
│   ├── connectivity/
│   ├── vehicle-data/
│   └── diagnostic/
│       ├── interface/            # public Types.h, I...Mgr.h/.cpp, Proxy/Stub
│       └── service/
│           ├── include/          # private headers
│           └── src/              # manager business + main.cpp
├── tools/                        # real C++ CLI + SLDD daemon/command modules
└── simulators/                   # ECU fixtures
```

[ADA](services/ada/README.md) theo mẫu service_a. Các service khác giữ layout `sourceCode/services/<service>/{interface,service}`; public headers đặt trực tiếp trong interface, private headers trong service/include. ConfigMgr giữ `.hpp`, các diagnostic services dùng `.h`. Include ngắn và namespace không bắt buộc lặp trong directory tree. Build cấp include directories riêng từng target; không export private headers giữa services.

Mỗi business service là một process. Public interface là pure virtual contract; Proxy/Stub và payload codecs có implementation `.cpp` thật. Bảy service hiện hành dùng cùng native binderSocket pattern như ADA, cùng một đường build. Mỗi binding ghép field vào `ipc::Bytes` rồi gọi native transact. Manager lấy endpoint trực tiếp từ Binder::callingPeer() khi cần kiểm tra owner.

[SLDD build/run](tools/sldd/README.md): một daemon link service/sldd modules; business executables không link module debug. [IPC profile hiện hành](../docs/architecture/internal-ipc-profile.md) bỏ HMAC/credential/role gates, giữ native owner-session và business guards.

## IPC dependency

User chọn [SocketDesignService/dev](https://github.com/Thanhnt-64/SocketDesignService/tree/dev). Gitlink pin hiện tại là `085a1526794403d66db5eba5a31c753cc67534bb`; `.gitmodules` không tự nâng pin khi build. Source submodule giữ nguyên. [prepare_binder.py](../tools/prepare_binder.py) áp additive native changes lên ignored build copy: explicit deadlines và endpoint accessors, bounded concurrent executor và optional Stop/drain. [Thiết kế](../docs/swe3/diagnostic-design.md) ghi boundary và compatibility; đây chưa là upstream contribution hoặc final template cho mọi service.

```sh
git submodule update --init --recursive
make -j2 build-diagnostic
make -j2 build-core-services
make check-config-declarations
make review-check
```

Standalone Asio do host/cache cung cấp qua ASIO_INCLUDE khi cần. [DEPENDENCIES.md](DEPENDENCIES.md) công bố dependencies; build không tự cài thêm. [SKILL.md](../SKILL.md) và [Hook.md](../Hook.md) quy định source/review/format; root `.clang-format` áp dụng code thuộc repo, không format submodule/vendor.

[ConfigMgr](services/configuration/README.md) vẫn theo SWE.3 declaration-only được user chọn; chưa business bodies/executable. Historical draft review và evidence xem [service template review](../docs/verification/bindersocket-service-template-review.md); các draft executables cũ không được giữ song song với implementation hiện hành.
