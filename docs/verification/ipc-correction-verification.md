# Native Binder correction — independent verification

Authors: independent test agents `binder_test_cleanup` and resumed
`binder_regression_resume`, distinct from MCU, RemoteDiag/ADA and Diagnostic
implementation authors. Main's required [direct review](ipc-correction-main-review.md)
is recorded separately as direct/self-review. User acceptance remains pending;
these tests do not assert architecture acceptance, whole-SWE verification or ISO
conformance.

## Final executed evidence

All final suites ran sequentially on frozen canonical `build/diagnostic/bin`
executables. No source/test edit, compile or relink occurred during these runs.

| Run | Executed result | Sanitized evidence |
|---|---|---|
| Default fast | **17 PASS**, exit 0; long deliberately excluded | [Fast report](evidence/ipc-correction-fast.json) |
| External ECU regression | **18 PASS groups / 5 PARTIAL / zero FAIL**, exit 0 | [External report](evidence/ipc-correction-external.json) |
| Actual expiry/retention | **1 PASS**, exit 0; 420.7s expiry horizon, 421.2s case duration | [Long report](evidence/ipc-correction-long.json) |
| Source/tool/generated/binary stability | **239/239 hashes unchanged**, no added or missing files | [Frozen hashes](evidence/ipc-correction-source-hashes.json), [comparison](evidence/ipc-correction-stability.json) |
| Real kernel acceptance | **BLOCKED**, RAW and ISO-TP AF_CAN probes both errno 97; dedicated host runner exit 77 | [Kernel host report](evidence/ipc-correction-kernel-host.json) |

The combined DV1-15/16 group covers two stable case IDs, giving 19 passing
external case IDs. `NOT_RUN` entries in filtered reports describe cases executed
in the other final suite; they are not transferred historical PASS results.

Final run originals are `build/diagnostic/tester-fast-final2.json`,
`tester-external-final.json` and `tester-long-final.json`. The before snapshot is
`tester-frozen-manifest-final.json`; the after comparison and report inspection
are in `tester-final-evidence-check.json`. Inspection of all three final reports
found no credential/token/key fields or raw key strings. Raw process logs and
ephemeral credentials are excluded from committed evidence.

## Covered behavior and remaining PARTIAL scope

Fast tests exercise the actual ADA → RemoteDiag → Diagnostic route and typed
local DID/DTC results, suppression, live CAS/quality, durable DTC restart and
corrupt-store recovery. Independent raw native requests verify one authenticated
mutation, signed replay denial and altered-payload denial. Actual CAN fixtures
exercise 32-PDU, 64KiB and descriptor limits, lease/network cache capacity, quiet
guard/quarantine, 5s disconnected-owner grace and shutdown during real RX/TX.

External tests retain FIFO admission, session/network preparation, pending NRC78,
functional source collection, exact 4095-byte reconstruction, verified 512-byte
partial data, record-integrity rejection, once-only main TX, cursor/ACK and
lease/idempotency assertions. DV1-15/16 also reverses an equivalent two-bus plan:
the operation replays the same handle without additional CAN traffic.

The real-time long case verifies 120s lease expiry, 1024 retained Begin entries,
1025th rejection, retained replay without TX, 300s Begin and closed-acquisition
eviction, and 120+300s expired-acquisition eviction. Duplicate Release,
unrelated same-network traffic and the first Release at 140s do not extend the
original retention anchor. Old tokens are denied; fresh unique IDs receive new
tokens/handles. No clock acceleration is used.

The five external historical PARTIAL results remain explicit:

| Case | External scope retained as PARTIAL | Supplement and limit |
|---|---|---|
| DV1-17 | Pending Read does not block control; end-to-end facade timing only | DV2-RETENTION independently measures raw control while Read is pending. No universal 100ms method guarantee is claimed. |
| DV1-19 | Role/key/owner/expired deadline denial; its own case does not replay wire bytes | DV2-REPLAY independently covers signed replay and payload tampering on the native binding. |
| DV1-21 | Acquisition/renewal idempotence; external case does not wait for 120s/300s expiry | DV2-LONG executes real expiry and tombstone horizons, including release-anchor regression. |
| DV1-22 | 64 lease slots/65th denial; external default does not exhaust all caches/data ceilings | DV2-NET-CAPACITY, three DV2-QUOTA groups and DV2-LONG execute network/Begin cache, count/byte/descriptor bounds. |
| DV1-24 | Selected real active-RX shutdown, with a 6s test allowance | Final DV2 RX/TX/ADA shutdown cases require graceful exit 0 and cleanup. Selected host measurements do not establish a universal 5s bound. |

Real SocketCAN wire acceptance, target Ubuntu/BeagleBone Black validation,
hardware timing, broad soak and whole-SWE/ISO conformance remain outside these
PASS claims. Native C++ CLI and upstream middleware/unit evidence are main's
executed checks, documented in its direct-review report, not independent tester
claims.

## Findings and preserved exploratory evidence

1. External attempt1 had **17 PASS / 5 PARTIAL / 1 FAIL**, exit 1. DV1-10
   reconstructed the exact 4095-byte PDU with one main request but observed no
   functional TesterPresent during the 3655ms request. ADA supplied about
   120ms to an MCU maintenance contract capped at 100ms. Main fixed the
   producer budget; targeted DV1-10/23, full external attempt2 and final
   external all pass with actual 3E80. The original failure remains in the
   [exploratory external report](evidence/ipc-correction-exploratory-external.json).
2. First frozen fast attempt had **16 PASS / 1 harness FAIL**, exit 1. Actual
   active-TX shutdown returned native Error/Unavailable, but the migrated
   harness expected its former exception type/message. `NativeStatusError`
   now distinguishes native errors from DTO/proof assertions; this shutdown
   branch accepts only Error kind 4 / Unavailable status 4, per native
   `ProtocolMessage.h` and Driver provider-disconnect handling. Targeted and
   final fast both exercise this exact outcome with MCU exit 0. The original
   [exploratory fast report](evidence/ipc-correction-exploratory-fast.json) is retained.
3. Main's branch-order fingerprint concern was disproved by inspecting the
   alias of its normalized typed request; no producer bug or retained business
   patch is claimed. The added reversed-two-bus assertion passes in focused
   and final external runs.

Earlier fast attempt1 was deliberately interrupted for a rebuild. An initial
direct Remote smoke used an incorrect fixture API ID; after correction to public
`RemoteDiagApi::id = 0x1001`, external Execute/Close and local Execute → Diagnostic
both passed with exact VIN/source data and complete dispatch fields. These
exploratory fixture issues are not counted as producer failures or final PASS
runs. Their originals remain under ignored `build/diagnostic/tester-*` artifacts.

## Harness contract and execution

There is one [canonical runner](../../tools/check_diagnostic.py), shared
[fixtures](../../tools/diagnostic_fixtures.py), an independent bounded
[payload codec](../../tools/diagnostic_payload.py), and a native
[test client](../../tools/diagnostic_test_client.py). Python standard-library
JSON is fixture input/output only. The wire uses native 44-byte Binder frames,
per-method IDs, bounded binary DTOs and authenticated request/reply envelopes.
Credentials use ephemeral text environment records and are never reported.

Wire-contract migration fixes select named `"boot"` record corruption rather
than a boolean, decode Remote `DispatchOutcome.error/detail/status` and
`DIAGNOSTIC_ERROR`, and classify the exact native shutdown status described
above. Integrity, timing, ownership, response-byte and resource assertions were
preserved. The corrupt-store fixture checks exact existing `diagnostic.bin`
bytes survive restart, typed unavailability, confirmed recovery and a forensic
backup. No SQLite fixture remains.

Python syntax checks and independent record vectors pass: VIN20/pattern4095
assembly and malformed major/type/flags/code/truncation. Vector checks validate
the independent oracle; they do not substitute for service integration.

```sh
python3 tools/check_diagnostic.py --build-dir build/diagnostic/bin --report build/diagnostic/tester-fast-final2.json
python3 tools/check_diagnostic.py --build-dir build/diagnostic/bin --external --report build/diagnostic/tester-external-final.json
python3 tools/check_diagnostic.py --build-dir build/diagnostic/bin --only DV2-LONG --long --report build/diagnostic/tester-long-final.json
python3 tools/check_mcu_kernel.py --build-dir build/diagnostic/bin --report build/diagnostic/kernel-host-report.json
```

Test PASS does not replace main's direct contract, native call-path, lifecycle
and resource-bound review required by [SKILL.md](../../SKILL.md).
