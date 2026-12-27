# Build và cài TCU Platform bằng GNU Make

Chạy từ thư mục gốc của repo. `BUILD` chứa sản phẩm biên dịch. `DESTDIR` là thư mục tạm để công cụ đóng gói lấy file. `PREFIX` là đường dẫn trên máy đích, mặc định `/usr`.

## Build trên máy phát triển

Cần Git, GNU Make, Python 3, trình biên dịch C++17 cho Linux và các [dependency hiện có](../sourceCode/DEPENDENCIES.md). Make không tải thư viện. Sau khi clone, khởi tạo submodule đúng revision mà repo đang dùng.

```sh
git submodule update --init --recursive
make help
make -j2 ada-service
make -j2 all
```

`make ada-service` biên dịch ADA, các interface mà ADA gọi và phần binderSocket cần để link. Muốn chạy luồng có nhiều process, build cả nhóm tương ứng.

| Lệnh | Kết quả |
|---|---|
| `make` hoặc `make build-diagnostic` | driver, MCU, Diagnostic, RemoteDiag, ADA và diagnostic-cli |
| `make build-core-services` | driver, Power, VehicleData, Connectivity và core-services-cli |
| `make build-platform` | Cả hai nhóm trên |
| `make build-sldd` | driver, sldd-daemon và tcu-cli |
| `make build-runtime` | driver và 7 service đã có executable |
| `make build-tools` | Hai CLI nghiệp vụ, sldd-daemon và tcu-cli |
| `make all` | Runtime và tools |
| `make check-config-declarations` | Kiểm tra khai báo ConfigMgr, chưa có executable |

Mặc định binary nằm ở `build/diagnostic/bin`. Đổi thư mục bằng `BUILD=build/host` và dùng cùng giá trị khi build, test và install. Chọn đường dẫn build không chứa khoảng trắng. Mỗi cấu hình và mỗi tiến trình Make độc lập nên có thư mục riêng. Dùng `-j2` để chạy song song trong một lần gọi Make.

Nếu thiếu `asio.hpp`, truyền `ASIO_INCLUDE` trỏ đến thư mục trực tiếp chứa file này. Khi build native, Make ưu tiên cache `build/deps/asio/include` nếu có, sau đó dùng đường tìm header của compiler. Có thể đặt `ASIO_INCLUDE=` để bỏ qua cache.

## Chuẩn bị file cho image

```sh
make -j2 BUILD=build/host build-runtime
make BUILD=build/host DESTDIR="$PWD/build/rootfs" install
ls -l build/rootfs/usr/bin
```

Ví dụ ADA sẽ nằm ở `build/rootfs/usr/bin/ada-service`. Trong image, đường dẫn tương ứng là `/usr/bin/ada-service`. Driver cũng là executable độc lập. Mọi file cài có quyền `0755`.

- `install` và `install-runtime` cài bộ runtime. `install-tools` cài bộ công cụ. `install-all` cài cả hai. Test và simulator không thuộc các nhóm này.
- `make install-ada-service DESTDIR="$PWD/build/ada" PREFIX=/opt/tcu` chỉ cài `opt/tcu/bin/ada-service` dưới thư mục đã chọn. Có thể dùng `prefix` và `bindir` theo quy ước GNU.
- Khi bỏ qua `DESTDIR`, file được cài vào `$(BUILD)/stage`. Make từ chối `DESTDIR` rỗng hoặc `/`. Dùng thư mục staging mới cho mỗi bộ đóng gói vì install không xóa file từ lần trước.
- `make clean BUILD=build/host` dọn object, bản binderSocket dùng để build, binary và unit test của lần build đó. Thư mục staging và cache Asio được giữ lại.

## Dùng SDK cho BeagleBone Black

Ví dụ dưới đây giả định có sẵn toolchain ARM Linux hard-float và sysroot khớp với Ubuntu trên board. SDK phải cung cấp header Asio và header cùng thư viện libcrypto của target. Có thể chỉ rõ `ASIO_INCLUDE` nếu SDK đặt header ngoài đường tìm mặc định.

```sh
make -j2 BUILD=build/bbb CROSS_COMPILE=arm-linux-gnueabihf- \
    SYSROOT=/path/to/target-sysroot DESTDIR="$PWD/build/bbb-rootfs" install
```

Make truyền `--sysroot` khi compile và link. Nếu SDK đã export `CXX`, Make dùng giá trị đó. Các biến `CPPFLAGS`, `CXXFLAGS`, `LDFLAGS`, `LDLIBS` có thể truyền từ bên ngoài. Khi đổi SDK tại cùng đường dẫn, dùng thư mục build mới hoặc chạy clean trước.

Đây là bước chuẩn bị binary. Công cụ tạo image sau này cần cung cấp thư viện động đúng ABI, cấu hình khởi động và các file hệ thống. Chưa có recipe tạo image hay kết quả chạy trên board.

## Kiểm tra trên host

```sh
make -j2 check-config-declarations test-units check-install
make test-diagnostic
make test-core-services
make test-sldd
make review-check
```

`check-install` so sánh tập tin cài trong hai thư mục tạm với binary gốc, kiểm tra quyền thực thi và phát hiện symlink. Các test chạy executable cần môi trường tương thích với target.

## Khi thêm service

1. Khai báo tên trong `SERVICES` ở [mk/services.mk](../mk/services.mk). Ví dụ `vehicle-data_DEPS := power` cho phép VehicleData link interface của Power. Khai báo thư viện riêng cho từng binary nếu cần.
2. Kiểm tra đường dẫn `interface/*.cpp` và `service/src/*.cpp`. ADA đang dùng `src` và `include` ngay dưới thư mục ADA. Các target build và install riêng sinh từ tên service.
3. Khai báo CLI hoặc module SLDD trong [mk/tools.mk](../mk/tools.mk) và unit test trong [mk/tests.mk](../mk/tests.mk). Chạy lại nhóm test liên quan và `check-install`.

[mk/config.mk](../mk/config.mk) giữ toolchain và thư mục output. [mk/binder.mk](../mk/binder.mk) build bản sao từ submodule đã pin qua [adapter](../tools/prepare_binder.py). [mk/install.mk](../mk/install.mk) quản lý file cài. Khi cập nhật binderSocket, cần review lại pin, adapter và danh sách layer.
