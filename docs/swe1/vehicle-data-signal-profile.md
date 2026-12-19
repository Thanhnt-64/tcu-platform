# VehicleData signal profile — VD-SIM-1

> **Thay đổi do user chốt — internal IPC:** bỏ authentication/HMAC/credential và role ACL; giữ native caller-session ownership, validation, deadlines, generations và Linux scope. [Profile hiện hành](../architecture/internal-ipc-profile.md) thay các điều khoản Auth nội bộ cũ trong tài liệu này; IDs và lịch sử vẫn giữ để truy vết. TLS/SSH/credential của kết nối external không thuộc thay đổi này.

## Vai trò của tài liệu

Profile này định nghĩa fixture CAN cho speed/fuel: ID, encoding, scale, trạng thái input và cách phân loại frame lỗi. Nó giúp decoder và harness dùng cùng một quy tắc bytes.

VehicleData sở hữu speed/fuel; ignition vẫn thuộc Power và chỉ được projection. Các CAN ID do dự án đề xuất, chưa là DBC của xe thật.

**Thuật ngữ cần biết.**

- **DLC/endian:** độ dài frame / thứ tự byte khi ghép số.
- **Sentinel/padding:** mã raw biểu thị dữ liệu chưa hợp lệ / bytes đệm phải đúng quy tắc.
- **Attributable invalid:** frame đủ nhận diện một known signal nhưng dữ liệu của signal đó không hợp lệ.
- **Two-axis quality:** tách tuổi mẫu tốt FRESH/STALE/UNAVAILABLE khỏi kết quả input NONE/VALID/INVALID.

*Biên tập cách trình bày ngày 2026-12-06. Đọc [quy ước trình bày spec](reading-guide.md); các ID, giới hạn và trạng thái Proposed/deferred vẫn giữ phạm vi đã ghi.*

**Document:** PROF-VD-001. **Version:** 0.1 Proposed. **Ngày:** 2026-12-05, Asia/Saigon.
Owner: VehicleData speed/fuel; PowerMgr ignition. Nguồn: [SYS.2](../sys2/vehicle-data.md), [SRS](vehicle-data-requirements.md).
Đây là original simulated fixture do assistant đề xuất; CAN ID/scale/encoding không lấy từ DBC của xe, không claim OEM/DBC/ISO compliance.
User đã xác nhận ba signal/domain/cadence/threshold và split-quality; chưa acceptance từng CAN mapping hoặc default mới trong profile này.
Current increment đã có decoder và authenticated IPC frame fixture; original22vectors được thực thi trong unit tests. Xem [source guide](../../sourceCode/core-services.md) và [verification/trace](../verification/core-services-verification.md) cho exact scope/evidence. Các planned cases dưới đây và expected arithmetic vẫn là đầu vào, không tự đổi thành product/SocketCAN/UbuntuBBB PASS.

## 1. Catalog và source metadata

| Signal ID | Type / domain / unit | Owner / source | Expected input | Stale boundary |
|---|---|---|---|---|
| `vehicle_speed` | Numeric finite,0..250 inclusive / km/h | VehicleData / classic CAN0x321 |100ms | age>=500ms |
| `fuel_level` | Numeric finite,0..100 inclusive / % | VehicleData / classic CAN0x322 |1000ms | age>=3000ms |
| `ignition_state` | Enum OFF/ACC/ON/START / unit=null | PowerMgr / canonical Power context only | On change +1000ms | Canonical Power age>=3000ms |

API numeric comparison tolerance1e-6 đơn vị; encoder grid0.01 không cho phép decoder bỏ qua raw validation.
Không thêm physical cross-signal rule: speed>0 khi ignition OFF không tự invalid; fixture không đại diện vehicle plausibility validation.
Expected cadence là input model, không là lossless-delivery guarantee hoặc event frequency. Missing sample dùng age; không tự tạo invalid input.

| Metadata | Speed/fuel | Ignition projection |
|---|---|---|
| `signal_id`, `unit` | Như catalog; case-sensitive | `ignition_state`, unit null |
| Value/status | Last-valid numeric/null và hai quality axes do VehicleData sở hữu | Exact last observed Power enum/null/status; canonical writer duy nhất là Power |
| Valid receive context | Host boot/monotonic ingress time của fully received valid frame | Power origin boot/clock/last-valid time; không dùng VehicleData IPC receipt |
| Source identity | Adapter endpoint/binding generation trong VD generation; wire không có ECU identity | Power generation, input generation, Power revision và input revision |
| Evaluation context | VD snapshot generation/revision/evaluated_at | Power source evaluation + VD observation/evaluation riêng |
| Availability | Endpoint observed state CONNECTED/DISCONNECTED/UNKNOWN; silence không là ECU disconnect | Current projection authority/reason và source_observation_age độc lập canonical quality |

## 2. CAN envelope và attribution

VD-SIM-1 nhận **Classical CAN standard11-bit data frames**; DLC chính xác8 và actual payload length8.
Endpoint là simulator/vcan cô lập do integrator chọn; interface name không hardcode thành hardware requirement. Không mở diagnostic ISO-TP socket thay adapter này.
CAN FD, extended/EFF, RTR và ERR không thuộc fixture; các flag này không được bỏ qua để alias thành standard ID.
Frame0x321 gán riêng speed;0x322 gán riêng fuel. Không có raw ignition CAN ID trong decoder.
Wire không có source revision/checksum/measurement timestamp; adapter không thể authenticate ECU hoặc phát hiện stale replay chỉ từ payload.
Endpoint/binding generation là adapter session identity, không giả thành real ECU producer generation. Harness/session authentication/selection thuộc VD-DP-002/004.

| Trường hợp | Attribution / hành vi |
|---|---|
| Parse được supported standard data envelope và ID0x321/0x322, nhưng DLC/actual length sai | Attributable known signal: last-input INVALID, reason MALFORMED_LENGTH; giữ last-valid value/time |
| Supported known frame, byte status/raw/padding không hợp lệ | Attributable known signal INVALID theo mục3; không mutate signal khác |
| Supported standard data ID khác0x321/0x322 | UNKNOWN_ID drop/counter, không ghi status của catalog |
| EFF/RTR/ERR/FD hoặc không có reliable standard data ID | UNSUPPORTED_ENVELOPE/UNATTRIBUTABLE_MALFORMED drop/counter; không dùng low11bits để invalidate signal |
| Known valid frame bị drop do rate/queue/kernel | Không giả đã validate; không đổi last-input; counter/drop confidence riêng, age tăng tự nhiên |
| Adapter disconnect/reconnect không có sample | Chỉ availability đổi; không fabricate invalid/valid input hoặc reset receive time |

Validation order: envelope attribution → exact length → zero padding → status → sentinel → raw domain → physical conversion.
Một rejected frame tăng aggregate rejected counter và đúng một primary reason theo thứ tự trên; counters có thể saturate với explicit flag, không lưu dictionary mỗi unknown ID.
Không đăng ký signal mới từ arbitrary CAN ID; không raw-payload dump mỗi frame khi flood.

## 3. Original mapping/encoding

Byte indexes0..7 theo thứ tự payload truyền trên CAN; endianness chỉ áp dụng raw bytes0..1, không đảo cả frame.

| Signal / CAN ID | Raw field | Conversion / allowed raw | Byte2 status | Bytes3..7 |
|---|---|---|---|---|
| Speed /0x321 | Unsigned16 little-endian: raw=b0+256*b1 | km/h=raw/100; valid0..25000 (`0x0000..0x61A8`) | `00`=sample candidate VALID | All `00` mandatory |
| Fuel /0x322 | Unsigned16 big-endian: raw=256*b0+b1 | %=raw/100; valid0..10000 (`0x0000..0x2710`) | `00`=sample candidate VALID | All `00` mandatory |

Status byte `01`=SENSOR_INVALID, `02`=SOURCE_NOT_AVAILABLE; `03..FF` reserved/invalid. Mọi nonzero status là attributable invalid input, không canonical UNAVAILABLE mới.
`raw=0xFFFF` là sentinel NO_SAMPLE cho cả hai signal và luôn invalid, kể cả status00; không convert thành655.35 rồi dùng như value.
Speed raw25001..65534 và fuel raw10001..65534 là OUT_OF_RANGE. Không clamp về250/100, không wrap signed, không dùng sentinel làm0.
Padding khác0 là RESERVED_NONZERO, không bỏ qua future field chưa review. Byte status/raw chỉ diễn giải sau khi đủ8 byte.
Fixture encoder cho numeric value phải kiểm tra finite/domain và value*100 là integer trong tolerance1e-6 raw unit; không tự chọn round đối với off-grid value.
Decoder output physical có thể dùng số hữu tỷ raw/100 hoặc numeric tương đương; tolerance chỉ dành floating representation, không mở rộng domain.
CAN raw numeric không biểu diễn string/bool/NaN; attempt injection sai type phải bị harness control reject trước encode, không map thành zero.

## 4. Split-quality và last-valid preservation

| Input / previous state | Value và origin time sau input | value_status / last_input_status |
|---|---|---|
| Startup, chưa frame | null/null | UNAVAILABLE/NONE; age=null |
| Invalid-only startup | null/null | UNAVAILABLE/INVALID; age=null |
| Valid raw0 lúc t0 |0/t0 | FRESH/VALID khi now<t0+threshold |
| Valid same raw tại t1>t0 | Giữ numeric, origin=t1 | FRESH/VALID nếu age<threshold; không buộc event cho same value |
| Invalid known sau valid tại t1 | Giữ last-valid numeric và t1 | Last-input INVALID; FRESH/STALE chỉ theo tuổi từt1 |
| Không thêm valid tới now>=t1+threshold | Giữ numeric và t1 | STALE, last-input giữ VALID hoặc INVALID theo input cuối |
| Unknown/unattributable frame | Không đổi | Không đổi hai status của bất kỳ signal |

Read tính age bằng monotonic snapshot time; floor ms để hiển thị, stale comparison dùng precision clock nội bộ.
Do đó ở499.999 ms speed hiển thị499/FRESH; ở500.000 ms là500/STALE. Invalid at499 ms không kéo dài boundary.
Receive age không là physical measurement age: replay frame hợp lệ hiện tại vẫn là input mới vì wire không có source timestamp.

## 5. Ignition: owner record và projection confidence

Không gán CAN ID/bit layout cho ignition. Power input generation/encoding do [PowerMgr profile](power-manager-requirements.md) và harness của owner xác định.
VehicleData không tạo ignition revision, không đặt raw ignition từ CAN/SOME-IP và không chạy independent canonical freshness timer.
Owner record giữ Power/input generations, revisions, source evaluation/origin receive times và canonical two-axis quality.
View trả `last_known_owner_record` ngay cả khi mất IPC, kèm as_of; `current=null` nếu chưa xác nhận dependency/cache hoặc clock domain.
`current_authority` CONFIRMED/UNCONFIRMED và reason DEPENDENCY_UNAVAILABLE/CACHE_UNCONFIRMED/CLOCK_DOMAIN_MISMATCH là knowledge của projector, không phải Power quality enum mới.
`source_observation_age_ms` là tuổi từ owner snapshot evaluation trong shared clock domain; nó khác `receive_age_ms` từ input last-valid gốc và không reset bởi IPC receipt.
Ceiling/revalidation theo [SRS mục3.1](vehicle-data-requirements.md#31-ignition-projection-và-cache-confidence); duplicate context không gia hạn cache.
Power equal-value input có input revision mới; coalesced events không ngăn current read lấy origin mới. Cache timeout không được tự gán canonical STALE.
Same-generation disconnect giữ last-good historical owner fact. Authenticated producer/Power restart retire current generation; owner current chưa valid là UNAVAILABLE/null như owner báo.

## 6. Original expected CAN vectors — NOT RUN

Notation: ID là hex, payload là8 byte hex; trừ vector riêng DLC, mọi row có DLC8/status00/padding00.
Mỗi independent row bắt đầu từ empty state, trừ row ghi rõ previous; invalid row expected value null/UNAVAILABLE/INVALID nếu chưa có valid.

| Vector | ID / DLC / payload | Arithmetic / expected outcome |
|---|---|---|
| VDV-01 |321/8/`00 00 00 00 00 00 00 00` | Speed raw=0+256*0=0;0/100=0km/h valid, không missing |
| VDV-02 |321/8/`A8 61 00 00 00 00 00 00` | Raw=168+256*97=25000;250km/h valid maximum |
| VDV-03 |321/8/`70 17 00 00 00 00 00 00` | Raw=112+256*23=6000;60km/h valid |
| VDV-04 |321/8/`17 70 00 00 00 00 00 00` | Raw=23+256*112=28695;286.95>250, invalid; endian swap không cho60 |
| VDV-05 |321/8/`A9 61 00 00 00 00 00 00` | Raw=169+256*97=25001;250.01 out-of-range, invalid |
| VDV-06 |321/8/`FF FF 00 00 00 00 00 00` |0xFFFF sentinel invalid; không physical655.35/zero |
| VDV-07 |322/8/`00 00 00 00 00 00 00 00` | Fuel raw=256*0+0=0;0% valid |
| VDV-08 |322/8/`27 10 00 00 00 00 00 00` | Raw=256*39+16=10000;100% valid maximum |
| VDV-09 |322/8/`13 88 00 00 00 00 00 00` | Raw=256*19+136=5000;50% valid |
| VDV-10 |322/8/`88 13 00 00 00 00 00 00` | Raw=256*136+19=34835;348.35>100 invalid; little-endian mistake không được cho50 |
| VDV-11 |322/8/`27 11 00 00 00 00 00 00` | Raw=256*39+17=10001;100.01 out-of-range, invalid |
| VDV-12 |322/8/`FF FF 00 00 00 00 00 00` | Sentinel invalid; không clamp100 |
| VDV-13 |321/8/`00 00 01 00 00 00 00 00` | SENSOR_INVALID dù raw0; UNAVAILABLE/INVALID nếu empty |
| VDV-14 |322/8/`00 00 02 00 00 00 00 00` | SOURCE_NOT_AVAILABLE là invalid input, không erase last-valid hoặc đổi owner availability |
| VDV-15 |321/8/`70 17 03 00 00 00 00 00` | Reserved status invalid; không dùng raw60 |
| VDV-16 |322/8/`13 88 00 01 00 00 00 00` | Nonzero padding invalid trước status/raw conversion |
| VDV-17 |321/7/`70 17 00 00 00 00 00` | Known ID nhưng DLC7; attributable MALFORMED_LENGTH, không đọc missing byte |
| VDV-18 |322/8/`13 88 00 00 00 00 00` actual7byte | DLC/payload mismatch; known INVALID, không zero-pad ngầm |
| VDV-19 |323/8/`FF FF FF FF FF FF FF FF` | Unknown ID drop/counter; speed/fuel/ignition status không đổi |
| VDV-20 | EFF321/8/`70 17 00 00 00 00 00 00` | Unsupported envelope; không alias standard321/speed |
| VDV-21 | VDV-03 at t0; VDV-05 at t0+400ms; read t0+500ms | Value60, origin t0, age500, STALE/INVALID |
| VDV-22 | VDV-03 at t0 và t0+400ms; read t0+500ms | Value60, origin t0+400ms, age100, FRESH/VALID dù không yêu cầu per-sample event |

RTR/ERR/FD variants của VDV-20 có cùng no-attribution outcome; unparseable identifier cũng không được invalidate arbitrary signal.
Raw bit patterns đều unsigned; không có negative raw. Numeric harness inputs -0.01,250.01km/h/100.01%, NaN/Infinity bị reject theo domain/type trước encode.

## 7. Decision gates

VD-DP-001 review original mapping; VD-DP-002/003 source/auth/IPC/Power semantics; VD-DP-004 effective quotas/Ubuntu/BBB evidence.
VD-DP-005/CP-006 phải adopt real VehicleData config keys; profile FIXED-V1 hiện pin thresholds và mapping, không nhận ngầm CFG-SIM-1 fixture keys.
VD-DP-006 chốt stop participant binding. Profile/vectors không chứng minh decoder đã có, tests đã Pass hoặc user đã baseline engineering defaults.
