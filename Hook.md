# Project quality hooks

File này mô tả các checks của repo; bản thân Markdown không tự chạy.

Wiring đã có trong tools/quality.mk và .githooks/pre-commit. Hook Git được kích hoạt riêng bằng make install-hooks sau khi vòng correction đạt checks:

- make format / format-check: dùng root .clang-format, chỉ code do repo này sở hữu.
- make architecture-check: chặn nlohmann, generic RPC runtime, production filenames/namespace mang increment version và thiếu native Proxy/Stub bindings.
- make review-check: format +architecture +spec structural checks; compile/runtime tests chạy theo impact trước publication.
- .githooks/pre-commit: gọi review-check khi được cài bằng make install-hooks. Không chạy long integration test trong mỗi commit.

Setup formatter development tool (không link vào application):

```sh
python3 -m pip install --target build/tools/clang-format --no-deps clang-format==18.1.8
make format
make review-check
make install-hooks
```

CLANG_FORMAT có thể trỏ tới binary18.1.8 có sẵn. Script không format sourceCode/binderSocket hoặc vendor dependencies. Review-check kiểm các điều kiện cơ học, không chạy native IPC integration. Compile/runtime evidence được ghi riêng trong current verification; không đánh complete chỉ dựa trên việc đã tạo hook. Main agent vẫn phải review business/architecture trực tiếp; hook chỉ chặn một số lỗi cơ học.
