# SLDD và internal IPC — verification và direct review

Main agent là author, người chạy test và direct self-reviewer; không có independent reviewer trong increment này. User yêu cầu một SLDD daemon, module ADA/Power riêng với hai API mỗi module, sau đó yêu cầu bỏ internal authentication. [Architecture](../swe2/sldd-architecture.md), [requirement change](../architecture/internal-ipc-profile.md), [run guide](../../sourceCode/tools/sldd/README.md), [checkpoint](../project/sldd-progress.md). Đây là engineering verification, chưa user acceptance hoặc full SWE/SYS validation.

## Scope và requirement disposition

| Intent / requirement | Current implementation / evidence scope |
|---|---|
| Một debug daemon, module/service riêng, mỗi owner process độc lập | `services/{ada,power}/sldd` link vào `sldd-daemon`; C++ `tcu-cli` gọi native ISlddMgr. Business managers không link vào daemon |
| ADA Execute + GetStats; Power GetPowerContext + ListHolds | Bốn handlers gọi concrete public typed Proxy; cùng daemon/session dùng cả request và stats, không role switch |
| SYS-OPS-006/008 internal authority; SWE-DIAG-001/023, MCU-001/022/026, PWR-012/018, VD-028, NET-021/028 | User loại bỏ credential/HMAC/role clauses. Không count old authentication PASS là evidence hiện hành. Session ownership, validation, deadlines/generations/CAS và Linux scope vẫn active; external TLS requirements không đổi |
| Giữ dữ liệu/timer/error nghiệp vụ | Existing Diagnostic/core units + fresh native local/external regression; NRC/raw/suppression/partial/cleanup giữ tách với platform error |
| Bound/lifetime/concurrency | Frozen registry16, active commands4, bounded args/output, no auto retry, provider resolve per command, stop admission+drain; native queue allocations/resources là gate riêng |

Common plain payload prefix2 và service schema markers có compatibility break: rebuild tất cả clients/services cùng nhau. `CallerContext` chỉ encode/decode bounded payload và native invocation peer; không socket/router/registry/executor/runtime riêng. Không có BinderAuth/HMAC/role/credential registry hoặc startup TCU_ID/TCU_AUTH_CONFIG. Existing SHA256 checksum/fingerprint qua libcrypto giữ nguyên persisted format; không thêm dependency.

## Executed checks

Environment: Cloud Linux x86_64, GCC14.2, C++17, native binderSocket pin085a152 với documented downstream build-copy adaptation; không phải target Ubuntu/BBB. Main chạy các commands dưới đây; sanitized reports và [139source/build/tool hashes](evidence/sldd-internal-ipc/source-hashes.json) xác định đúng snapshot đã test trên nền fa5dec4, trước khi thêm log ADA. Sau đó chỉ ADAMgr.cpp đổi trong danh sách hash. Một lần chạy `python3 tools/run_diagnostic.py --target CURRENT_TCU --uds 22F190` trả VIN đúng và ghi đủ hai dòng INFO theo thứ tự Started, Completed với cùng request_id của CLI.

```sh
make -j2 build-platform build-sldd test-core-units test-diagnostic-units test-sldd-units check-config-declarations
python3 tools/check_diagnostic.py --report build/sldd/noauth-diagnostic-final.json --fail-fast
python3 tools/check_diagnostic.py --external --report build/sldd/noauth-external-final2.json --fail-fast
python3 tools/check_core_services.py --report build/sldd/noauth-core-final.json
python3 tools/check_sldd.py --report build/sldd/noauth-sldd-final.json
make review-check
```

| Campaign | Result / exact scope |
|---|---|
| [Build +unit checks](evidence/sldd-internal-ipc/build-units.json) | PASS29named groups: core13, local Diagnostic7, fsync1, kernel-injected3, actual UDP1, ADA validation1, SLDD3. Config declaration compile PASS, no business bodies |
| [Native local diagnostic](evidence/sldd-internal-ipc/diagnostic-local.json) | PASS17groups, LONG NOT_RUN, actual kernel CAN BLOCKED |
| [Native external diagnostic](evidence/sldd-internal-ipc/diagnostic-external.json) | PASS18groups, PARTIAL5, no FAIL. SIMCAN userspace FF/CF/FC, PN/session/NRC/pending/4095PDU/partial/cancel/ownership/deadline/queue/restart/stop. Partial scopes remain as declared, including120/300s retention not elapsed |
| [Core native](evidence/sldd-internal-ipc/core-services.json) | PASS9groups: no-credential startup/input APIs, actual reverse callbacks, holds/replay/expiry, provider loss, simulated failover, Linux scope rejection and stop |
| [SLDD native](evidence/sldd-internal-ipc/sldd.json) | PASS7groups: discovery/pre-dispatch validation/provider recovery/local diagnostic/concurrent progress+stop/internal fourAPI access/build isolation |
| C++diagnostic launcher | Local CURRENT_TCU and external ECU_A22F190 both exit0/expected VIN; no generated credentials |
| Quality | Format116owned C++files, native architecture guards,559requirement IDs,43PlantUML envelopes/local-link check and git diff whitespace PASS. Structural check does not render PlantUML or prove protocol compliance |

No timing thresholds relaxed. Existing authenticated reports remain pinned to their revisions. Source has no HMAC dynamic reference in ADA/MCU/Diagnostic/SLDD; existing SHA256 reference remains for checksum/fingerprint. Config remains declaration-only.

## Test adaptations và observed findings

- Old test clients gave several connections one credential-defined owner. Current test client holds one native session per test actor and multiplexes concurrent calls on it, as production Proxy does. A separate connection cannot query/mutate the first session's transfer/hold/lease. Role/key/replay tests are superseded; IPC-OWNER-DEADLINE and DV2-INTERNAL-WIRE check current functional requirements instead. Old result JSON stays historical.
- Disconnect fixture initially read `active_transfers` as ongoing IO. In code it counts the occupied slot including5s terminal retention. Corrected test observes PN pin through ReleaseNetwork/live_leases: retained through5s grace, released after quiet guard, then slot reclaimed after5s retention. New caller cannot inspect old terminal cause; no assertion claims it observed code31 from a new owner. A separate own250ms lifetime still verifies code30.
- TX/control fixture used separate connections for sender/control; same native owner now multiplexes both. No producer timeout/admission guard was weakened.
- Legacy shutdown fixture expected the old subprocess-error text. Direct native client can observe native Error/Unavailable when provider unregisters before pending reply delivery. Test now allows exactly native type4/status4, explicit cancellation terminal or transport close after stop; unrelated native status still fails. MCU exit0 and actual incomplete RX remain required.
- Initial SLDD test expected unsupported SID99 functional suppression. ADA correctly rejects unsupported operation. Fixture uses selected1981FF for suppression and separately asserts99 rejection. Producer UDS policy unchanged.

## Main direct review

Call paths reviewed: CLI typed SlddProxy → native Driver/Stub → registry/module → public ADAProxy or PowerMgrProxy → business service. ADA local continues RemoteDiag → Diagnostic; external regression continues RemoteDiag → MCU → actual userspace FF/CF/FC simulator. No service-private managers linked into another owner. Binder submodule source/pin unchanged. Source guards cover tools/services/support and reject removed internal Auth implementation.

Root owns immutable modules/registry until active calls drain. Stop sets admission latch before waiting; daemon keeps8native workers with at most4commands so independent Power/status commands can progress while an ADA request is blocked. Registry mutex is not held through nested RPC. Bounded output explicitly reports truncation, downstream errors/NRC/partial/suppression are not converted to success; there is no shell eval or automatic retry. Binary symbol inspection verifies build isolation. Stop/drain is bounded by RPC budgets in this profile, not a hard global Lifecycle5s guarantee or ECU rollback.

Remaining gates: actual kernel CAN/vcan and scoped Linux route acceptance on capable Ubuntu; Driver-restart/resync campaign, deployment CPU/RSS/aggregate native allocation/soak, real Config/Lifecycle/Health integration and target BBB. Debug API scope is intentionally four methods, not every ADA/Power API. Historical security evidence is not evidence for this plain internal profile.
