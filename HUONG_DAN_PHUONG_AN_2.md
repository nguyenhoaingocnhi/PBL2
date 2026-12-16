# TutorFlow — Phương án 2: UI và trải nghiệm người dùng

**Phiên bản:** 17/11/2026  
**Nền tảng:** Qt 6 Widgets / C++17 / CMake  
**Cơ sở:** TutorFlow đã chuẩn hóa Lucide Icons (bản `TutorFlow_Lucide_Icons_Updated.zip`).

## Phạm vi thực hiện

Giữ nguyên sidebar, bố cục dashboard, màu gradient xanh–tím, bộ icon Lucide đi kèm dự án, công thức thống kê, mô hình lớp, luồng ghép gia sư, dịch vụ lưu trữ và dữ liệu TXT.

1. **Bảng dữ liệu:** Bật điều hướng bằng bàn phím, thống nhất chế độ rút gọn nội dung dài, giới hạn độ rộng cột tự động và gắn tooltip hiển thị nội dung đầy đủ. Áp dụng cho bảng học sinh, gia sư, lớp và hợp đồng.
2. **Nút chức năng:** Icon xem/sửa/xóa có tooltip và accessible name; nhóm nút chung có trạng thái disabled, giữ nguyên màu và hiệu ứng hover ban đầu. Nút hợp đồng giải thích trường hợp chưa chọn hợp đồng, hợp đồng đã hủy hoặc đã thu đủ.
3. **Thông báo:** Thành công của các thao tác thường dùng hiển thị bằng thông báo nhỏ không chặn thao tác (tự ẩn sau 3,5 giây). Cảnh báo mất dữ liệu, lỗi lưu trữ và hộp thoại xác nhận vẫn dùng QMessageBox. Hành động thêm liên tiếp vẫn giữ câu hỏi "có muốn nhập tiếp" để không thay đổi quy trình.
4. **Biểu mẫu học sinh/gia sư/lớp:** Thông báo lỗi hiển thị dưới từng trường khi nhập/sửa. Kiểm tra danh sách môn có dấu phẩy thừa và lịch `T2,...,CN` ngay lúc nhập; kiểm tra lại tất cả trường bắt buộc khi bấm Lưu. Chặn nút Lưu sau khi biểu mẫu hợp lệ đang được xử lý; mở lại nếu lưu thất bại.
5. **Hợp đồng/thanh toán:** Kiểm tra ngày `dd/MM/yyyy`, phí dịch vụ và số tiền thanh toán ngay dưới ô nhập; chặn gửi trùng; hiển thị lỗi nghiệp vụ nếu dịch vụ từ chối.
6. **An toàn xóa/hủy:** Mặc định lựa chọn **No** trong các hộp thoại xác nhận có tác động dữ liệu.

### Các file mã nguồn thay đổi

- `src/ui/MainWindow.cpp`
- `src/ui/ContractPage.cpp`
- `src/ui/UiFeedback.h` *(file mới — toast và tooltip dùng chung)*
- `tools/check_ui_phase2.py` *(file mới — kiểm tra tĩnh)*

Các file trong `src/entities`, `src/services`, `src/repositories`, `src/structures`, `data`, `assets` và resource icon không sửa.

## Cách áp dụng

**Gói đầy đủ:** Giải nén và mở thư mục `TutorFlow_PBL2`. Nếu chép đè lên bản đang dùng, **sao lưu toàn bộ thư mục `data/` trước**, tránh ghi đè dữ liệu phát sinh trên máy của bạn.

**Bản vá:** Giải nén tại thư mục gốc `TutorFlow_PBL2` của bản đã chuẩn hóa icon. Chỉ thay file theo đường dẫn trong bản vá, không thay thư mục `data/`.

### Build trên Windows

Yêu cầu **Qt 6 Widgets + CMake + compiler tương thích Qt Kit** (MSVC hoặc MinGW). Ví dụ với CMake và bộ compiler đã được cấu hình:

```powershell
cmake -S . -B build -DBUILD_QT_APP=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Dùng `run_app.bat` theo hướng dẫn dự án hoặc chạy `PBL2App.exe` trong thư mục build tương ứng. Nếu CMake báo `Qt6 not found`, hãy chọn đúng Qt Kit/cấu hình `CMAKE_PREFIX_PATH` trỏ tới bản Qt6 trên máy.

### Kiểm thử có thể lặp lại

- Kiểm thử dịch vụ/core (không cần Qt): `cmake -S . -B build_test -DBUILD_QT_APP=OFF`, `cmake --build build_test`, `ctest --test-dir build_test --output-on-failure`.
- Kiểm thử tĩnh mã UI và tài nguyên icon (cần Python 3): `python tools/check_ui_phase2.py`.

**Kết quả môi trường tạo bản vá (17/11/2026):** `backend_tests` **1/1 PASS**; kiểm thử tĩnh UI + resource **PASS**; **chưa biên dịch/chạy ứng dụng giao diện Qt6** vì môi trường không có Qt6 development kit. Đây không phải xác nhận đã kiểm thử trực quan trên Windows.

## Checklist kiểm thử thủ công sau khi build Qt6

- [ ] Mở 7 trang, sidebar và dashboard không lệch bố cục, Lucide Icons vẫn hiển thị đầy đủ.
- [ ] Di chuột trên icon xem/sửa/xóa và ô bảng dài: tooltip xuất hiện.
- [ ] Dùng bàn phím Tab và phím mũi tên điều hướng bảng, không bị kẹt focus.
- [ ] Thử thêm/sửa học sinh với tên rỗng, SĐT sai, ngày sinh sai, môn `Toán,,Lý`, lịch `T2,,T3`: hiển thị lỗi đúng ô, không lưu.
- [ ] Thử thêm/sửa gia sư với môn `Toán,` hoặc lịch không hợp lệ: hiển thị lỗi tương ứng.
- [ ] Thử thêm/sửa lớp với ngày hoặc lịch sai; khi dịch vụ báo trùng/không phù hợp, nút Lưu có thể bấm lại sau khi sửa.
- [ ] Tạo/sửa hợp đồng với ngày sai, tiền âm/rỗng; thử ghi nhận thanh toán `0` và ngày sai.
- [ ] Thử các trường hợp xóa/hủy: nút mặc định không xác nhận, hành động No không làm thay đổi dữ liệu.
- [ ] Thử ghép học sinh–gia sư thành công và không đủ điều kiện: nghiệp vụ giống bản gốc.
- [ ] Thử tạo và cập nhật dữ liệu sau khi khởi động lại: dữ liệu TXT không bị mất.
