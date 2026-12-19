# Internal IPC profile — user change2026-12-19

User explicitly requested removal of added BinderAuth/HMAC/credential authentication during SLDD work. This supersedes earlier agent-selected internal authenticated-channel/role assumptions. Scope: current simulated/internal services and debug tooling. External MQTT/TLS/SSH requirements are separate deferred integration work; no security/conformance claim is made by this internal profile.

## Current behavior

- Native binderSocket still owns connection/session IDs, framing/routing/correlation and executors. Concrete typed Proxy/Stub remain for every business API. No generic replacement transport/runtime or JSON wire protocol.
- BinderAuth.h/.cpp, HMAC/proofs/nonces, credential registry, role policy and TCU_ID/TCU_AUTH_CONFIG startup requirement are removed. Every internal caller can invoke supported read/mutation/fixture methods, including SLDD ADA Execute and GetStats in the same daemon. Domain/version/deadline/CAS/ownership/isolated Linux scope checks remain.
- CallerContext is only a bounded plain-payload adapter plus thread-local native invocation context. Peer has native endpoint and derived `endpoint-N` instance. The caller cannot choose that session identity through the DTO. No actor role/credential is accepted as authority. This session association is not cryptographic identity or security enforcement.
- Holds, PN leases, transfer contexts and subscriptions remain associated with their owner session. A separate connection has a different owner; reconnect cannot claim the previous connection's token. CLI through SLDD uses the SLDD daemon session as downstream owner; no forged user principal forwarding. Host boot/process/input generations and immutable operation IDs/deadlines remain independent business metadata.
- Driver endpoint IDs are scoped to its runtime. Full Driver-restart/resync remains an integration gate, not a claim globally unique endpoint IDs survive restarts. Provider restart/generation, token expiry/epoch and finite histories retain their contracts.

## Wire and compatibility

Every native request/reply now has common `U16=2` prefix followed directly by bounded service payload. No HMAC envelope, key, nonce or proof. Existing concrete codecs continue enum/count/length/trailing-byte validation. ADA/Remote/core/SLDD service payload schema marker is2; MCU/local Diagnostic typed DTO major/layout remain their own declared version. Domain CallContext.schema remains1 where defined; do not confuse it with outer native payload marker.

Old authenticated binaries/clients are incompatible and must be rebuilt together. Legacy outer prefix1 is rejected. Persisted Diagnostic binary format/checksum is unchanged; this is a wire/authority-profile change, not a data-store migration.

OpenSSL/libcrypto still provides existing SHA256 checksums/fingerprints for stored-data integrity and immutable-content comparison. No HMAC/authentication calls remain. Removing this remaining dependency would require its own compatible checksum/format decision; no replacement library or custom cryptographic implementation is introduced here.

## Requirement and evidence disposition

Current internal auth/role clauses in SYS-OPS-006/008, SWE-DIAG-001/023, SWE-MCU-001/022/026, SWE-PWR-012/018, SWE-VD-028, SWE-NET-021/028, MCU/ADA/Remote/local Diagnostic/Power/Vehicle/Connectivity SRS and earlier bindings were agent proposals and are superseded for this profile by the user change above. Their IDs/history remain traceable; they are not silently counted as implemented security features. Owner-session association, supported schemas, data validation and runtime bounds remain active. A current validation failure is not an invented role denial.

Config remains declaration-only: the unused IAuthorizationPolicy injection port was removed; trusted-call metadata now means native peer_session, not credential principal. Candidate/receipt ownership is owner_session; explicit provisioning source/confirm is domain input, not authentication. No Config business bodies were added.

Historical signed/auth reports stay pinned to their old revisions. New reports must verify credential-free startup/API access, old wire rejection, native owner-session checks and unchanged functional domain behavior. Native test clients retain a connection per owner and multiplex requests on it for concurrent read/control; this replaces the old test assumption that multiple connections share a credential-defined actor instance. No security/authentication PASS is inferred from functional tests.
