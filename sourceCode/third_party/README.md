# Dependency manifest — Diagnostic V1

| Dependency | Version / source | License / handling |
|---|---|---|
| nlohmann/json |3.11.3, official single_include/nlohmann/json.hpp |Vendored [header](nlohmann/include/nlohmann/json.hpp) + [MIT license](nlohmann/LICENSE.MIT); không sửa header |
| standalone Asio |1.30.2, chriskohlhoff/asio tag asio-1-30-2 |Boost Software License1.0 trong upstream distribution; headers do host hoặc ignored build cache cung cấp |
| OpenSSL |Host libcrypto development package |Host dependency; dùng HMAC-SHA256/RAND/constant-time comparison; không vendored |
| SocketDesignService |Git submodule binderSocket@085a1526794403d66db5eba5a31c753cc67534bb |Giữ source/gitlink; downstream adaptation được version trong tools/prepare_v1_binder.py |

Nlohmann header SHA256: `9bea4c8066ef4a1c206b2be5a36302f8926f7fdc6087af5d20b417d0cf103ea6`.
Source: https://github.com/nlohmann/json/releases/tag/v3.11.3 . Pin không tự nâng dependency khi build. Manifest này phục vụ reproducibility, chưa là inventory/security audit cho production.

## V2 SQLite dependency

Local Diagnostic links host libsqlite3 (Cloud3.53.1), not a vendored SQLite runtime. Host development headers/pkg-config are preferred; [prepare_sqlite_headers.py](../../tools/prepare_sqlite_headers.py) provisions official3.53.1 header into ignored build cache only when needed, verifying archive and header SHA256. SQLite upstream is public domain; source URL and pinned hashes are in the helper/cache provenance. System dependency is not installed/replaced by the build. [V2 run guide](../diagnostic-v2.md) describes setup.
