# SLDD — architecture và working command contract

User approved one debug daemon with per-service modules, first ADA+Power. Main author/direct self-reviewer; engineering bounds below are implementation choices for review, not new TCU business requirements. No new dependency/auth mechanism. SLDD is operator test equipment, not another business owner or replacement IPC runtime.

## Ownership và deployment

Per-service source lives in services/{ada,power}/sldd. Shared tools/sldd holds native control interface, registry/dispatcher/context, daemon main and CLI main. Static explicit registration; all modules link into one sldd-daemon. Separate tcu-cli process sends bounded commands through native binderSocket. Business calls still typed ADAApi/PowerMgrApi. Only public interface objects link into daemon, no business manager/main source. Adding another module touches its folder, composition and build source list; existing handlers remain independent.

[Component diagram](diagrams/sldd-components.puml), [class diagram](diagrams/sldd-classes.puml). User subsequently removed the added authentication/roles: [internal IPC profile](../architecture/internal-ipc-profile.md) supersedes the original TESTER/admin proposal. No credentials or role-profile switch is required; both ADA methods are callable in one daemon. Native caller-session ownership and business guards remain; libcrypto checksum/fingerprint stays, no new dependency.

## Commands / public interface

Native tcu.sldd API0x1701, ListCommands and ExecuteCommand, concrete Interface/Proxy/Stub. This dispatcher routes debug commands locally; it is not generic serviceName/operation RPC replacement for business interfaces.

| Command | Syntax / semantics | Downstream |
|---|---|---|
| list/help | List fixed registered names/help, no dependency resolve | local registry |
| power.get-context | power get-context; no arguments | GetPowerContext |
| power.list-holds | power list-holds; no arguments, no mutation tokens printed | ListHolds |
| ada.get-stats | ada get-stats; no args | ADA GetStats |
| ada.request | ada request TARGET UDS_HEX [PHYSICAL or FUNCTIONAL]; default PHYSICAL | ADA Execute with same logical request_id |

No Power mutation/input/gate setters, auto retry, shell eval, dynamic plugins or direct MCU calls. ADA stats is included; its former role restriction is removed by the user change. HEX parsing/arity validation is CLI/module input handling; target/SID/DID/session/PN/response policy remains ADA. ECU NRC/partial/suppression/platform error preserved in service_error/output, no fabricated success/NRC.

CommandRequest: request_id<=64 printable bytes, command<=64, <=8arguments, individual<=8190bytes, aggregate args<=12000bytes, absolute monotonic deadline<=15s. CLI default5s, configurable200..15000ms; daemon reserves50ms before nested work. Power RPC cap1000ms; ADA receives remaining outer budget. No retry after timeout; ECU effects may already exist. Frontdoor wire<=16KiB; output<=32768bytes, separate truncated flag and OUTPUT_LIMIT error, never silent partial success. List<=16entries, help<=256bytes. Unknown/invalid/expired command rejected before service resolution.

Registry frozen after composition; duplicate name/capacity invalid startup. Dispatcher borrows modules owned by root, immutable handlers after startup; <=4active commands, busy rejected at dispatcher (native queue allocations separate). No registry/state lock over remote call. Stop rejects new work and drains active bounded calls before destroying modules; Process.stop after root Stop. No cancellation/rollback promise for already dispatched ADA, no global5s Lifecycle claim. Resolve service anew per command so later commands can recover provider restart without replaying old request.

## Verification and trace

Parent intent STK019/020, SYS-OPS001/006/010/011/013. Existing ADA/Power SRS/ICDs remain business authorities. Planned checks: registry duplicate/bounds/unknown/arity and deadline, real CLI->Driver->SLDD->Power and ADA local chain, service unavailable/recovery, unsupported command/no dispatch, credential-free access, concurrent ADA request and Power read, shutdown and module build isolation. Main self-test is not independent verification; actual kernel/UbuntuBBB/full platform acceptance stays outside this debug increment.
