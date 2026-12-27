# SLDD — ADA và Power debug commands

Một `sldd-daemon` process link hai module trong [ADA/sldd](../../services/ada/sldd/ADASlddModule.cpp) và [Power/sldd](../../services/power/sldd/PowerSlddModule.cpp). Business services chạy riêng. Modules chỉ link public typed Proxy objects, không business managers. [Architecture/contract](../../../docs/swe2/sldd-architecture.md), [current internal IPC profile](../../../docs/architecture/internal-ipc-profile.md), [verification](../../../docs/verification/sldd-verification.md).

```bash
make -j2 build-sldd
make test-sldd-units
make test-sldd
```

`build-sldd` chỉ build Driver/SLDD/CLI và public dependencies; không bắt buộc build business executables. `test-sldd` build thêm business dependencies để chạy native fixture chain. Build từng business service không kéo source `sldd/` vào executable của nó. Binary ở `build/diagnostic/bin` như existing targets.

Chạy trực tiếp, mỗi dòng daemon/service ở terminal riêng, không cần TCU_ID/TCU_AUTH_CONFIG:

```bash
build/diagnostic/bin/driver 9000
build/diagnostic/bin/sldd-daemon 9000
build/diagnostic/bin/power-service 9000
```

Ở terminal khác, từ root repo:

```bash
build/diagnostic/bin/tcu-cli list
build/diagnostic/bin/tcu-cli power get-context
build/diagnostic/bin/tcu-cli power list-holds
build/diagnostic/bin/tcu-cli ada get-stats
build/diagnostic/bin/tcu-cli ada request CURRENT_TCU 22F190
build/diagnostic/bin/tcu-cli --timeout-ms 10000 ada request CURRENT_TCU 1901FF
```

ADA commands cần ADA đang chạy; local request cần thêm RemoteDiag và local Diagnostic. Xem [diagnostic setup](../../diagnostic.md), cần TCU_DIAG_STATE_DIR trỏ vào isolated state directory khi chạy Diagnostic. `GetStats` không đòi admin role nữa theo user internal-profile change. Nếu service chưa chạy, SLDD vẫn list được commands và trả SERVICE_UNAVAILABLE/DEADLINE_EXCEEDED, không fake result.

Có thể dùng port khác bằng `tcu-cli --driver-port PORT ...`. `--request-id ID` pin logical request ID, CLI không auto retry. StatusSLDD, service_error, UDS responses/NRC/suppression/partial/cleanup được hiển thị riêng. Exit0 thành công,2 command/business failure,1 CLI/RPC setup error. Output quá32KiB trả OUTPUT_LIMIT và output_truncated=true; không coi phần bị cắt là complete success. Power list không in token quyền mutation.

Registry immutable sau startup,≤16commands, duplicate name fail startup. Một root sở hữu modules đến khi mọi active command drain;≤4active commands, không giữ registry lock qua RPC. Slow ADA không block Power khi còn slot. Stop đóng admission rồi chờ các calls có deadline hoàn tất; chưa có ADA cancel API hoặc rollback request đã tới ECU, không claim global5s Lifecycle acceptance.

Thêm service: tạo module ở service/sldd, implement RegisterCommands, thêm source vào [mk/tools.mk](../../../mk/tools.mk) và một dòng composition trong SlddDaemon. Handler tự resolve public typed API bằng context Binder; không thêm service-specific getter vào shared context. No dynamic plugin/new library.
