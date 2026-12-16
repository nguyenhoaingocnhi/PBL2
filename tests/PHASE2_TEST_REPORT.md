# Phiếu kết quả kiểm thử — Phương án 2

Ngày: 17/11/2026. Nền tảng thực thi: Linux / compiler C++17, không có bộ Qt6 development.

| Kiểm tra | Kết quả | Phạm vi |
|---|---|---|
| CMake cấu hình backend `BUILD_QT_APP=OFF` | PASS | Cấu hình core thành công |
| Build backend C++17 | PASS | Toàn bộ nguồn trong `CORE_SOURCES` |
| `ctest --output-on-failure` | PASS 1/1 | Bài `backend_tests` sẵn có của dự án |
| `python tools/check_ui_phase2.py` | PASS | 6 CRUD dialogs, tooltip, guard lưu, input validation, xóa/hủy, 28 tài nguyên icon |
| Qt6 Widgets compile | CHƯA THỰC HIỆN | Thiếu Qt6 headers / development kit |
| Chạy giao diện trực quan trên Windows | CHƯA THỰC HIỆN | Cần máy có Qt6 Kit |

**Lưu ý:** Kiểm thử tĩnh đối chiếu sự hiện diện của cơ chế, không thay thế kiểm thử GUI/interaction. Không có thay đổi đối với core services và dữ liệu; không thể khẳng định giao diện đã chạy ổn định trên Windows trước khi build và kiểm thử thủ công.
