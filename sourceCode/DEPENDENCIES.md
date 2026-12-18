# Dependencies of the current implementation

| Dependency | Reason / handling |
|---|---|
| binderSocket / SocketDesignService | User-selected IPC core, pinned Git submodule. Native Process, Binder, ServiceProxy, ServiceStub, Driver, framing, routing and correlation are reused. tools/prepare_binder.py applies the documented additive deadline/context/dispatch/lifecycle changes to an ignored build copy; no second RPC core is created. |
| Standalone Asio | Existing dependency of binderSocket. Supplied by host or existing build cache; not a new application transport. |
| OpenSSL/libcrypto | Existing host dependency for HMAC caller/reply verification and fixed-size fingerprints. Kept to preserve the authenticated-channel requirement; no custom cryptographic implementation or package install is introduced by this correction. |
| C++17/POSIX/Linux headers | DTOs, bounded binary persistence, timers, sockets and kernel CAN APIs. |
| clang-format18.1.8 | Development formatting tool requested by user, not linked into applications. |
| Python3 standard library | Test/launcher tooling. JSON input/output exists only in test tools, not in the C++ service protocol. |

nlohmann has been removed, including its vendored header/license and build references. SQLite and its automatic header downloader have also been removed. Diagnostic now persists a bounded, checksummed binary snapshot using fsync and atomic rename; outcome-uncertain handling is explicit. No replacement JSON library/DOM or generic RPC runtime is used.

The OpenSSL requirement is listed explicitly rather than hidden behind a runtime wrapper. Changing or removing authentication needs a separate requirement decision; removing a dependency must not silently remove the caller/role checks.

The new snapshot does not auto-convert historical SQLite fixture directories. Existing nonempty/corrupt state is preserved and fails closed; use a fresh isolated demo directory or explicit controlled recovery. Historical evidence stays pinned to its original Git revision.
