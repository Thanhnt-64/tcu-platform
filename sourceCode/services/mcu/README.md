# MCU service — Diagnostic V1

MCU cung cấp partial-network leases và diagnostic transport cho ADA/RemoteDiag. Mỗi MCU service là một process. [Hướng dẫn build/chạy V1](../../diagnostic-v1.md), [SWE.1/ICD](../../../docs/swe1/mcu-interface-contract.md), [thiết kế increment](../../../docs/swe3/diagnostic-v1-design.md), [evidence](../../../docs/verification/diagnostic-v1-verification.md).

`interface/IMCUMgr.h` công bố native binder API trait; `service/include` giữ MCUMgr/CanTransport; `service/src` chứa implementation. MCUMgr không validate UDS SID/DID: nó kiểm route/profile/lease/transport bounds, trả complete ISO-TP PDU qua API records có source/cursor/ACK. RemoteDiag mới ghép các API chunks, ADA mới quyết định positive/negative/validation result.

Profile chạy hiện tại **SIMCAN-USERSPACE-V1**. Kernel SocketCAN/CAN_ISOTP chưa implement; default backend báo NOT_READY. Các API test admin chỉ dành fixture có authenticated TEST_ADMIN, không phải API của tester tool.
