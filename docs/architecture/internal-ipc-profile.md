# Internal IPC profile

User explicitly requested removal of added BinderAuth/HMAC/credential authentication during SLDD work. This supersedes earlier agent-selected internal authenticated-channel/role assumptions. Scope: current simulated/internal services and debug tooling. External MQTT/TLS/SSH requirements are separate deferred integration work; no security/conformance claim is made by this internal profile.

## Current behavior

- Native binderSocket still owns connection/session IDs, framing/routing/correlation and executors. Concrete typed Proxy/Stub remain for every business API. No generic replacement transport/runtime or JSON wire protocol.
- BinderAuth.h/.cpp, HMAC/proofs/nonces, credential registry, role policy and TCU_ID/TCU_AUTH_CONFIG startup requirement are removed. Every internal caller can invoke supported read/mutation/fixture methods, including SLDD ADA Execute and GetStats in the same daemon. Domain/version/deadline/CAS/ownership/isolated Linux scope checks remain.
- Native ServiceStub scopes the active caller to the invocation. Read ipc::rpc::Binder::callingPeer() on the RPC thread and pass the endpoint value to any deferred owner checks. The endpoint-N label is derived only where required by listener names, the MCU contract or display.
- Holds, PN leases, transfer contexts and subscriptions remain associated with their owner session. A separate connection has a different owner; reconnect cannot claim the previous connection's token. CLI through SLDD uses the SLDD daemon session as downstream owner; no forged user principal forwarding. Host boot/process/input generations and immutable operation IDs/deadlines remain independent business metadata.
- Driver endpoint IDs are scoped to its runtime. Full Driver-restart/resync remains an integration gate, not a claim globally unique endpoint IDs survive restarts. Provider restart/generation, token expiry/epoch and finite histories retain their contracts.

## Wire and compatibility

The [native protocol](../../sourceCode/binderSocket/framework/protocol/src) encodes the frame and Driver operations. IntegerCodec encodes one signed 32-bit value. The [service_b example](../../sourceCode/binderSocket/services/service_b/api/ServiceBApi.cpp) assembles composite fields in its interface. The TCU bindings follow that pattern. [Fields.h](../../sourceCode/services/Fields.h) uses IntegerCodec for 32-bit words and lengths, combines words for wider fields and bounds variable-length data. The interface owns field order, enum checks and trailing-byte rejection. [Native Stub](../../sourceCode/binderSocket/framework/rpc/src/Stub.cpp) maps std::invalid_argument to InvalidRequest. The TCU bindings let that mapping run on every malformed field.

The Proxy passes the service DTO directly to transact as ipc::Bytes. The Stub decodes that payload and returns the response bytes. No common TCU prefix is present. ADA, RemoteDiag, Power, Vehicle Data, Connectivity and SLDD use a single service marker U16=2. MCU and local Diagnostic retain their own schemas. The domain CallContext.schema remains 1 where defined.

Rebuild clients and services together. Older clients that prepend a separate U16=2 are incompatible. The stored Diagnostic snapshot and its checksum are unchanged.

OpenSSL/libcrypto still provides existing SHA256 checksums/fingerprints for stored-data integrity and immutable-content comparison. No HMAC/authentication calls remain. Removing this remaining dependency would require its own compatible checksum/format decision; no replacement library or custom cryptographic implementation is introduced here.

## Requirement and evidence disposition

Current internal auth/role clauses in SYS-OPS-006/008, SWE-DIAG-001/023, SWE-MCU-001/022/026, SWE-PWR-012/018, SWE-VD-028, SWE-NET-021/028, MCU/ADA/Remote/local Diagnostic/Power/Vehicle/Connectivity SRS and earlier bindings were agent proposals and are superseded for this profile by the user change above. Their IDs/history remain traceable; they are not silently counted as implemented security features. Owner-session association, supported schemas, data validation and runtime bounds remain active. A current validation failure is not an invented role denial.

Config remains declaration-only: the unused IAuthorizationPolicy injection port was removed; trusted-call metadata now means native peer_session, not credential principal. Candidate/receipt ownership is owner_session; explicit provisioning source/confirm is domain input, not authentication. No Config business bodies were added.

Historical signed/auth reports stay pinned to their old revisions. New reports must verify credential-free startup/API access, old wire rejection, native owner-session checks and unchanged functional domain behavior. Native test clients retain a connection per owner and multiplex requests on it for concurrent read/control; this replaces the old test assumption that multiple connections share a credential-defined actor instance. No security/authentication PASS is inferred from functional tests.
