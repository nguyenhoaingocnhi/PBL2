# TutorFlow PBL2 — Matching theo môn (15/11/2026)

## Cập nhật giao diện mới nhất

Mục tìm gia sư hiện cho phép tích chọn **một hoặc nhiều môn chưa có lớp hiệu lực**.
Gia sư đủ điều kiện phải dạy tất cả môn đã chọn; khi xác nhận, các môn được lưu
chung trong một lớp để tuân thủ quy tắc một cặp học sinh–gia sư chỉ có một lớp hiệu lực.
Gia sư chỉ thiếu một môn có thể xuất hiện dưới dạng **gần phù hợp**, nhưng không thể ghép.

Trang Tổng quan đã bỏ banner “Chương trình đào tạo mới”; trang Học sinh và Gia sư
đã bỏ thanh chào mừng trùng số liệu; thẻ trạng thái trong chi tiết ứng viên được căn giữa.

## Vấn đề được sửa

Trước đây, màn hình **Tìm Gia Sư Thông Minh** mặc định chọn **Tất cả môn đã đăng ký**. Khi đó, bộ lọc `meetsMandatoryRequirements()` yêu cầu **một gia sư dạy đủ mọi môn**, làm mất các ứng viên phù hợp với từng môn.

## Luồng hoạt động mới

1. Học sinh đăng ký một hay nhiều môn (ví dụ Toán, Anh, Lý) như trước.
2. Chọn học sinh, sau đó tích chọn **một hoặc nhiều môn** cần tìm gia sư.
3. Hệ thống chỉ hiển thị các môn **chưa có lớp hiệu lực**. Môn chưa đăng ký không thể được tìm.
4. Backend dùng `MatchingService::analyzeForSubjects(student, tutors, selectedSubjects)` để kiểm tra các môn đã đăng ký và tạo bản sao yêu cầu. Không sửa danh sách môn của hồ sơ học sinh.
5. Hệ thống vẫn áp dụng điều kiện nhận lớp, sức chứa, lịch trùng và ngân sách; tính điểm theo kinh nghiệm, khu vực, học phí, lịch và xếp hạng Merge Sort như trước.
6. Chọn gia sư trong danh sách, xác nhận tạo một lớp chứa **tất cả môn đã chọn**. Hệ thống kiểm tra lại điều kiện và trạng thái môn trước khi tạo.

**Ví dụ:** Học sinh đăng ký Toán và Anh. Chọn riêng Toán sẽ xét gia sư dạy Toán. Chọn cả Toán và Anh sẽ chỉ ghép gia sư dạy được cả hai; gia sư chỉ dạy một trong hai có thể hiện là gần phù hợp.

## Những tệp đã sửa

- `src/services/MatchingService.h`: API ghép và xác thực theo một hoặc nhiều môn.
- `src/services/MatchingService.cpp`: kiểm tra tập môn đã đăng ký, chuẩn hóa tên môn; giữ thuật toán chấm điểm/xếp hạng.
- `src/ui/MainWindow.cpp`: chọn môn bằng checkbox, chỉ hiển thị môn chưa ghép, kiểm tra lại khi tạo lớp và lưu các môn đã chọn chung trong lớp.
- `tests/backend_test.cpp`: bổ sung kiểm thử cho học sinh nhiều môn, gia sư đơn môn, tên môn tương đương, môn chưa đăng ký, kiểm tra không làm thay đổi dữ liệu học sinh.

API `matchForSubject()` vẫn được giữ cho caller cũ cần tìm theo một môn; màn hình hiện dùng API theo tập môn.

## Kiểm thử

Đã build thành công phần C++ backend bằng g++/CMake và chạy **394/394 kiểm tra đạt** (`ctest`: 1/1 suite thành công).

```bash
cmake -S . -B build -DBUILD_QT_APP=OFF
cmake --build build
ctest --test-dir build --output-on-failure
```

Giao diện desktop được build bằng Qt 6 Widgets và CMake trên Windows.

## Lưu ý về nghiệp vụ hiện có (không thay đổi)

- Phân lịch hiện chỉ quản lý ngày trong tuần, chưa phân biệt giờ. Các lớp cùng ngày của cùng học sinh/gia sư vẫn bị xem là trùng lịch.
- Một cặp học sinh–gia sư không thể có hai lớp hiệu lực riêng; nhiều môn được gộp trong cùng lớp.
- Dữ liệu mẫu trong `data/` được sao chép nguyên trạng; hãy sao lưu dữ liệu tự nhập trước khi thay dự án.
