# Diagnostic V2 — allocation và evidence map

> Historical evidence của checkout trước user review. Kết quả này không verify corrected source; xem [verification hiện hành](ipc-correction-verification.md). Các commands cũ chỉ áp dụng mốc Git tương ứng.

Mục đích: từ business requirement tìm đúng implementation và case, không gán Verified hàng loạt chỉ vì một suite pass. [Kết quả độc lập](diagnostic-v2-verification.md), [thiết kế](../swe3/diagnostic-v2-design.md), [source hashes](evidence/diagnostic-v2-source-hashes.json). V1 giữ nguyên lịch sử; V2 là evidence bổ sung.

| Requirement family / concern | Implementation | V2 evidence / giới hạn |
|---|---|---|
| [SWE-DIAG-001..007](../swe1/diagnostic-requirements.md): local target, identity, parser, suppression |DiagnosticState Handle/Execute/Wire; Remote ExecuteLocal; ADA Collect |LOCAL-22/SUPPRESS/REPLAY, physical/functional/raw negative/no false positive |
| [SWE-DIAG-008..016](../swe1/diagnostic-requirements.md), [SWE-DATA-001..007](../swe1/diagnostic-data-catalog.md): DID/dynamic limits/coherent snapshot |DiagnosticState ReadDid/Define/Source/Lengths; ADA LocalDidLengths |LOCAL-22/DYNAMIC/QUALITY, exact bytes, append/rollback/clear/RAM restart; unit vectors bổ sung |
| [SWE-DIAG-017..025](../swe1/diagnostic-requirements.md), [SWE-DATA-008..020](../swe1/diagnostic-data-catalog.md): DTC/captures/durable fixture |DiagnosticState Reload/ValidateDataset/Commit/Admin + SQLite |DTC/CORRUPT/QUALITY, CAS/immutable capture/commit failure/restart/corrupt no reseed; unit writer-reader/range/size/recovery tests. Không thay full power-loss assessment |
| SWE-DIAG-026: local không tác động CAN/nguồn |ADA local path không gọi Acquire; Remote chỉ Diagnostic RPC |LOCAL-22 counter check và unsupported SID tests, source CURRENT_TCU |
| [SWE-MCU-003/004/018..020](../swe1/mcu-requirements.md): call bounds/identity/retention/guard |MCUMgr Invoke/Find/Tick/Terminal/Close |RETENTION/GUARD/REPLAY/DISCONNECT; healthy measured call/retention/quiet/quarantine, không universal real-time proof |
| SWE-MCU-009/010/017, [PN profile](../swe1/mcu-network-profile.md): lifetime/idempotence/quotas |MCUMgr leases/acquisitions/transfers/records/credits |NET-CAPACITY/QUOTA-COUNT/BYTES/DESCRIPTORS và LONG; actual retained 64KiB/32PDUs/287reachable descriptors, terminal reserved |
| [SWE-MTR-005/009/019](../swe1/mcu-transport-profile.md): actual kernel transport |KernelCanTransport + injectable KernelSocketIo; host simulator/test |Focused normal/ASAN unit PASS; real kernel host entrypoint có nhưng Cloud BLOCKED. Không claim unit fakes là kernel wire evidence |
| [RemoteDiag SRS](../swe1/remote-diagnostic-requirements.md): opaque routing/chunk integrity/cancel |RemoteDiagV1 local/external paths, AcceptRecord, Cleanup/Find |V1 external regression +V2 local/source/cancel/shutdown tests; arbitrary late wire ambiguity vẫn theo controlled guard assumption |
| [ADA SRS](../swe1/ada-requirements.md): validation/orchestration/queue/final result |ADAV1Mgr Resolve/Collect/Work/Stop |V1 regression queue/session/functional, V2 local/dynamic/suppression +ADA-SHUTDOWN; không thêm public progress model |
| Callback/resource lifetime và active shutdown |MCU transport join; ADA request-ID cancel; Remote late Begin reconciliation; SQLite progress guard |SHUTDOWN/TX-SHUTDOWN/ADA-SHUTDOWN +focused sanitizer tests; selected interleavings, không chứng minh mọi kernel scheduling/fault |

Các ID liên kết là allocation từ requirement tới phần thực thi và scenario. Status/timing/command cụ thể lấy từ verification; row có nhiều IDs không tự là coverage proof cho mọi clause. Kernel host acceptance là task riêng còn BLOCKED trong Cloud. Trace SYS.2/3 toàn hệ thống/ASPICE formal acceptance không được suy ra từ diagnostic increment này.
