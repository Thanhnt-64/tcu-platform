# Configuration reference catalog — CFG-SIM-1

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

## Vai trò của tài liệu

Catalog này khai báo các parameter dùng để học và kiểm chứng ConfigMgr: kiểu, range, default, owner, độ nhạy cảm và cách áp dụng.

ConfigMgr dùng các quy tắc để validate dù owner offline. Fixture owner tạo hiệu ứng áp dụng trong test; tên fixture không đồng nghĩa app/service thật đã adopt catalog.

**Thuật ngữ cần biết.**

- **Schema/catalog:** cấu trúc và quy tắc của các parameter / danh mục các parameter đã triển khai.
- **Cross-field:** điều kiện phải kiểm tra cùng nhiều field trong bản cấu hình sau khi merge patch.
- **Secret reference:** đường tham chiếu tới secret; không phải mật khẩu hoặc token thật.
- **R0:** bản defaults được tạo trong quá trình cấp phát mới được xác thực, không phải fallback cho kho hỏng.

*Biên tập cách trình bày ngày 2026-12-06. Đọc [quy ước trình bày spec](reading-guide.md); các ID, giới hạn và trạng thái Proposed/deferred vẫn giữ phạm vi đã ghi.*

Trạng thái: **Proposed**, catalog fixture v1; Customer/BA mô phỏng đề xuất, chưa có user acceptance.
Tài liệu định nghĩa dữ liệu kiểm chứng cho ConfigMgr, không tuyên bố app/service thật đã nhận contract này.
Mọi endpoint, reference và owner dưới đây là fixture; không điều khiển phần cứng hoặc dịch vụ bên ngoài.

## 1. Phạm vi và nguồn chuẩn

- Profile: `CFG-SIM-1`; trusted static catalog có `catalog_version=1` và `schema_version=1`.
- Catalog được triển khai cùng fixture; không tải schema từ owner đang offline hoặc từ endpoint cấu hình.
- Ba owner logic: `fixture.telemetry`, `fixture.connectivity`, `fixture.mqtt`; đây chưa là process manifest của sản phẩm.
- [ConfigMgr SRS](configuration-manager-requirements.md) quy định quản lý revision, persist, recovery và kết quả change set.
- [Owner contract](configuration-owner-contract.md) quy định báo applied, instance identity, authorization và retry.
- [System addendum](../sys2/configuration-control-addendum.md) giữ system parents; [trao đổi ba vai](../proposals/configuration/design-discussion.md) giữ rationale và trạng thái đề xuất.

## 2. Sáu parameter trong catalog v1

Mỗi hàng có default source `CATALOG_DEFAULT`, version `catalog-v1/schema-v1`; provenance này phải đọc được ở R0.
`ordinary` là dữ liệu không nhạy cảm; `secret-reference` là reference nhạy cảm theo contract, không phải secret value.

| Schema ID / key | Owner | Type / unit | Default | Allowed value | Apply policy | Sensitivity |
|---|---|---|---|---|---|---|
| CFG-SIM-TEL-001 — `fixture.telemetry.active_period_ms` | `fixture.telemetry` | integer / ms | `1000` | `100..60000`, inclusive | HOT | ordinary |
| CFG-SIM-TEL-002 — `fixture.telemetry.parked_period_ms` | `fixture.telemetry` | integer / ms | `10000` | `100..300000`, inclusive | HOT | ordinary |
| CFG-SIM-NET-001 — `fixture.connectivity.preference` | `fixture.connectivity` | enum string / none | `"wifi-first"` | `"wifi-first"` hoặc `"cellular-first"` | HOT | ordinary |
| CFG-SIM-MQT-001 — `fixture.mqtt.endpoint` | `fixture.mqtt` | URI string / none | `"mqtts://broker.example.invalid:8883"` | ASCII, tối đa 256 ký tự; quy tắc §3 | RESTART_REQUIRED | ordinary |
| CFG-SIM-MQT-002 — `fixture.mqtt.credential_ref` | `fixture.mqtt` | nullable opaque string / none | `null` | `null` hoặc reference tối đa 128 ký tự, prefix `secret://cfg-demo/` | RESTART_REQUIRED | secret-reference |
| CFG-SIM-MQT-003 — `fixture.mqtt.publish_interval_ms` | `fixture.mqtt` | integer / ms | `1000` | `100..60000`, inclusive | HOT | ordinary |

Default hoàn chỉnh thỏa mọi type/range và cross-field validator của catalog v1.
Các số period chỉ là giá trị fixture, chưa phải sampling/publish target của Telemetry hoặc Cloud MQTT thật.
`broker.example.invalid` thuộc miền `.invalid` dành cho tên không hợp lệ; không dùng nó làm network probe.

## 3. Static validation và ví dụ từng key

Validation chỉ kiểm tra dữ liệu; không mở socket, DNS lookup, TLS handshake hoặc kết nối MQTT.
Endpoint phải là URI scheme `mqtts`, có host không rỗng; port nếu khai báo phải là integer `1..65535`.
Endpoint chỉ chứa ASCII hợp lệ cho URI, không whitespace/control character; chỉ scheme/host/optional port và optional trailing `/`. Userinfo, query, fragment và path khác `/` bị từ chối, tránh nhúng credential vào ordinary endpoint field. Độ dài tính toàn URI.
Catalog không kiểm tra host reachable, certificate, broker account hoặc khả năng resolve của tên host.
Credential reference chỉ được kiểm tra type/length/prefix; không dereference và không đòi secret phải tồn tại lúc persist.
Giới hạn reference tính theo Unicode scalar values; không tự trim, normalize hoặc sửa nội dung opaque reference.
Owner chịu trách nhiệm resolve reference qua quyền runtime của mình và báo apply failure khi không resolve được.
Không đưa password, token, certificate private key hoặc secret thật vào fixture, config tracked hay log.

| Key suffix trong owner tương ứng | Ví dụ hợp lệ | Ví dụ không hợp lệ / lý do |
|---|---|---|
| telemetry `active_period_ms` | `100`, `1000`, `60000` | `99`, `60001` ngoài range; `true` sai type |
| telemetry `parked_period_ms` | `10000` khi active=`1000` | `1000` khi active=`2000`: cross-field; `null` sai type |
| connectivity `preference` | `"cellular-first"` | `"Cellular-first"`, `"ethernet-first"` ngoài enum |
| mqtt `endpoint` | `"mqtts://broker.example.invalid:8883"` | `"mqtt://broker.example.invalid:1883"`, `"mqtts://:8883"`, port `70000`, ký tự `é`, URI có userinfo/query/fragment hoặc path khác `/` |
| mqtt `credential_ref` | `null`, `"secret://cfg-demo/missing"` | `"file:///tmp/cfg-demo-ref"` sai prefix; string dài 129 ký tự |
| mqtt `publish_interval_ms` | `100`, `60000` | `0`, `60001` ngoài range; `"1000"` sai type |

Fixture-only cross-field rule: `fixture.telemetry.parked_period_ms >= fixture.telemetry.active_period_ms`.
Quy tắc này dùng để kiểm chứng validator; không áp đặt business rule lên actual Telemetry SRS.
Unknown key, key sai chữ hoa/thường, duplicate key trong cùng object/change set phải bị từ chối.
Không coercion bool/string/float thành integer; `1000.0` hoặc `1e3` không phải integer input của profile này.
`null` chỉ hợp lệ cho `credential_ref`; mọi key khác không nullable. Missing field của patch khác với explicit `null`.
Validation dùng snapshot sau merge để kiểm tra cross-field, không chỉ từng field trong patch.
Một lỗi ở bất kỳ owner nào phải reject toàn change set trước commit; desired hiện hành không đổi.

## 4. Snapshot, defaults và apply

Patch hợp lệ được overlay lên **current committed desired**; các field không có trong patch giữ nguyên giá trị.
Kết quả cho mỗi owner là complete owner snapshot, không phải partial replacement do client tự định nghĩa.
Catalog defaults chỉ tạo complete initial R0 khi store thực sự vắng mặt trong clean initialization được SRS cho phép.
Không lấp defaults để che persisted store invalid/corrupt, mất metadata hay recovery chưa xác định.
Candidate chưa commit không phải authoritative desired. Durable commit thành công mới đổi desired/persisted revision.
Storage failure trước commit giữ desired cũ; reply mất hoặc outcome chưa xác định cần query, không giả chắc chắn thất bại.
`PERSISTED` không chứng minh `APPLIED`; owner offline được giữ target pending, owner khác có thể apply độc lập.
Outcome nhiều owner khác nhau phải hiển thị riêng và aggregate `PARTIAL` khi contract định nghĩa điều kiện đó.
V1 áp dụng whole-owner snapshot: so sánh target với actual snapshot mà owner đã xác nhận, không chỉ change set liền trước.
Nếu một field RESTART_REQUIRED còn khác actual, cả snapshot owner chờ restart, kể cả field HOT đi cùng hoặc đổi sau đó.
Nếu actual chưa xác định, không suy ra HOT-safe; cần owner resync theo contract trước kết luận applied/apply path.
HOT chỉ APPLIED sau owner xác nhận actual effect; restart-required chỉ APPLIED sau real owner restart và confirmation phù hợp.
ConfigMgr không tự restart owner hoặc toàn TCU. Rollback là commit mới, không giảm revision hoặc tự bù side effect.
Power epoch/hold budget và Lifecycle stop identity/deadline đang chạy không bị reset bởi thay đổi cấu hình.

## 5. Authorization và thay đổi catalog

Fixture yêu cầu quyền logical `READ(owner)` để đọc và `WRITE(owner)` để thay đổi owner tương ứng; đây là ký hiệu capability.
Cross-owner mutation cần quyền WRITE cho mọi owner bị tác động; thiếu quyền phải reject trước commit, không ghi một phần.
Owner apply report phải đến từ owner identity được xác thực theo contract, không từ operator tự nhận đã applied.
Reference nhạy cảm hiển thị hoặc redact theo read authorization; không in secret value hay nội dung resolve ra log.
Tên role/wire permission, mapping user/group Linux và credential binding cụ thể là gate SWE.2 của owner contract.
Catalog rollout, migration giữa schema versions và factory reset chưa nằm trong profile v1.
Catalog/store version không tương thích phải báo lỗi rõ và chặn mutation bị ảnh hưởng; không tự migrate, reset hoặc đổi endpoint.
Tài liệu này không chọn database, code structure, TLS credential material hoặc cơ chế restart.

## 6. Original vectors — planned, NOT RUN

`R0` là clean initialized defaults; `R1/R2` là revision minh họa trong cùng store, không phải monotonic epoch của Power/Lifecycle.
Các kết quả dưới đây là expected evidence; semantic labels không thay mã wire/status đầy đủ trong SRS và contract.

| Vector | Initial state / patch | Expected observation |
|---|---|---|
| CFGV-01 | R0; đổi telemetry active=`2000`, parked=`20000` | Static validation PASS; complete telemetry snapshot giữ đúng hai giá trị; sau commit PERSISTED, chỉ APPLIED khi fixture owner xác nhận |
| CFGV-02 | R0; đổi telemetry active=`20000`, giữ parked=`10000`; cùng set đổi connectivity=`"cellular-first"` | Cross-field FAIL; atomic rejection cả set, connectivity và desired revision giữ R0 |
| CFGV-03 | R0; connectivity=`"ethernet-first"`; thử riêng unknown key, duplicate key, bool cho integer, null endpoint | Mỗi biến thể FAIL trước commit; không coercion hoặc partial mutation; desired giữ R0 |
| CFGV-04 | R0; mqtt credential_ref=`"secret://cfg-demo/missing"` | Static validation PASS dù reference chưa tồn tại; persist có thể thành công; owner resolve thất bại thì báo apply failure, giữ last-known applied, không lộ secret |
| CFGV-05 | R0 actual mqtt; R1 đổi endpoint=`"mqtts://alternate.example.invalid:8883"`; R2 chỉ đổi publish_interval=`2000` | R1 pending restart; R2 vẫn chờ whole-owner restart vì endpoint khác actual R0; không HOT-apply riêng period hoặc tự restart; confirmation sau restart phải khớp complete target |
| CFGV-06 | R0; mqtt endpoint=`"mqtt://broker.example.invalid:1883"`; cùng set đổi telemetry active=`2000` | Scheme FAIL; reject toàn set, desired R0 không đổi; không DNS/network operation để quyết định validation |

Product tests chưa chạy; vectors chỉ kiểm chứng fixture contract sau khi có implementation và harness phù hợp.
Việc app thật nhận key/policy/cross-field rule cần SRS của owner đó và review riêng; catalog fixture không thay acceptance này.
