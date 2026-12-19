# Power / VehicleData / Connectivity — units và function contracts

Working design bổ sung [SWE.2 architecture](../swe2/core-services-architecture.md). Stable business requirements vẫn ở từng SWE.1; technical APIs được refine để triển khai và kiểm thử. Không gắn nhãn accepted/baseline cho engineering defaults.

| Unit | Ownership / function contract |
|---|---|
| I...Mgr.h/.cpp +Types.h | Public business/fixture/listener interfaces, typed Proxy/Stub/Api, schema1 explicit codecs/auth, no alternate RPC runtime |
| ...Mgr | Composition root, synchronous API dispatch trên native workers, publication/state lock, bounded observer slots, stop/drain, dependency I/O outside lock |
| ...InputMgr | Native peer-loss callback → bounded/coalesced Handler/MainLooper → owner authority/subscription update; overflow conservatively invalidates, no sync RPC converted to event |
| PowerState | Pure deadline-driven domain state; Snapshot reevaluates quality/expiry, Input/GateInput fenced revisions, Acquire/Renew/Release history-before-admission; no I/O or own thread |
| VehicleDataState | Pure CAN attribution/decoder/last-valid state, ingress bucket/counters, coherent Snapshot, validated Power projection/current confidence; no private Power manager link |
| ConnectivityState | Pure path evidence/stability/policy/gate/override state; NextRoute/DecisionCurrent immutable fence; RouteCompleted records actual effect/timing without clock reset |
| INetworkAdapter / ScopedLinux | Scope/capability/protected-state checks, bounded netlink inspection, source-bound UDP rounds, owned default write, unbound canary, read-only reconciliation |
| PolicyFixture | Explicit simulation result only; never sets verified route/availability or parent timing proof |
| HostIdentity / BinaryCodec additions | Read Linux boot identity, existing monotonic clock ID; finite F64 primitive. No registry/socket/process ownership in support |

## Function invariants

All public calls have bounded request identity/schema/absolute RPC deadline. Mutation not_after is separate and immutable across logical retry. Verified native caller controls owner/fixture rights. Raw API errors are platform enums, not UDS NRC; dependent RPC timeout is not business rejection/no-effect proof.

Power snapshots read source even without gate/input. Source/producer replacement invalidates prior epoch/tokens; same-generation current resync may restore connectivity without changing origin. Cache receipt slot is reserved before mutation, expires120s from original outcome, and exact lookup precedes new eligibility checks. Effective token expiry is evaluated from now on every path. No token appears in aggregate holds/observer snapshots.

Vehicle speed/fuel metadata remains coupled to last-valid adapter generation/origin. Sequence in fixture is local admission ordering, not CAN wire source identity. Snapshot uses one evaluated_at for numeric ages. Power current refresh never holds state lock across dependency calls; a failed or expired assessment preserves historical owner facts and clears current confidence.

Network has one writer. NextRoute captures candidate evidence/override/gate revisions, deadline and expected scoped fingerprint; DecisionCurrent checks the same facts before mutation. Unknown kernel outcome blocks new writes; reconciliation can read/verify after expiry but retains original decision/effect timing. Static preference cannot be changed through test override or direct setter.

## State and execution ownership

Native business workers share one state mutex per owner. MainLooper owns only coalesced external events. Notifier periodically evaluates time transitions and copies at most8latest callbacks under lock, then sends outside lock. Vehicle has one bounded Power-refresh worker; Connectivity has one adapter I/O worker. Stop closes admission, signals workers, cancels bounded I/O and joins before native Process shutdown. No singleton, detached thread, unbounded queue or service-owned arbitrary shell command.

Observer record: caller native endpoint/instance, listener name, subscription ID, initial/delivered revisions, activation/lease timestamps, optional latest snapshot. Initial capture and slot installation are atomic; Activate after initial receipt prevents reverse callback preceding R. CheckObservation/valid_until makes logical closure observable even when a gap callback cannot be delivered.8observer slots,64coalesced peer IDs, payload/enum bounds in codecs; Driver transport allocations remain separate measured gates.

## Verification allocation

Pure state tests use explicit now values for exact500ms/3000ms/15s/60s/120s/30s boundaries. Separate native process tests must exercise actual typed Proxy→Driver→Stub→manager, reverse callbacks/initial race, unauthorized fixture access, owner hold replay, dependency loss and graceful stop. Linux namespace route/packet proof uses a capability-gated host harness; blocked privilege is recorded BLOCKED, not substituted with policy fixture PASS. Memory/CPU and Ubuntu/BBB targets stay open until measured on the stated deployment.
