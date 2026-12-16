# TutorFlow — chuẩn hóa icon, không thay đổi bố cục

## Đã sửa
- Thay emoji ở sidebar, nút chức năng, thẻ thống kê, các thao tác Xem/Sửa/Xóa, màn hình ghép gia sư, thông báo/tài khoản và lời chào đăng nhập bằng icon nét mảnh phong cách **Lucide**.
- Các icon có cùng stroke 1.8/24px, hiển thị phổ biến ở **18–20px** (logo và ảnh đại diện lớn hơn), màu theo chức năng sẵn có.
- Các chi tiết khác như nền gradient, card, sidebar, bóng đổ, hiệu ứng ngôi sao, bảng dữ liệu, logic backend và CSDL **giữ nguyên**.

## Thay đổi tệp
- `src/ui/MainWindow.cpp`, `src/ui/LoginWindow.cpp`: chỉ icon và dòng chữ đi kèm emoji.
- `icons.qrc`, `assets/lucide/*.png`, `assets/lucide/*.svg`: đóng gói icon ngay trong executable để không phụ thuộc font emoji hoặc đường dẫn máy.
- `CMakeLists.txt`: thêm `icons.qrc` vào target `PBL2App` (`AUTORCC` đã được bật).

## Cách chạy trên Windows
Ứng dụng cần **CMake + trình biên dịch C++17 + Qt 6 Widgets**. Giải nén ZIP; mở thư mục `TutorFlow_PBL2`, chạy `run_app.bat` để biên dịch lần đầu và mở ứng dụng. Hoặc chạy:

```bat
cmake -S . -B build
cmake --build build --parallel 4
build\PBL2App.exe
```

Nếu đang cập nhật vào bản TutorFlow cũ đã có `build/PBL2App.exe`, **phải build lại** trước khi mở exe; file EXE cũ không tự cập nhật icon. Bạn có thể chạy hai lệnh CMake ở trên để build lại.

Không yêu cầu `QtSvg` hoặc internet ở runtime vì SVG đã được xuất thành PNG và nhúng vào `.qrc`.

## Kiểm tra
Backend được biên dịch và chạy `ctest`, 1/1 bài kiểm thử thành công trong môi trường hiện tại. Chưa xác nhận trực quan được GUI Windows vì môi trường này không có Qt 6 Widgets để biên dịch giao diện.
