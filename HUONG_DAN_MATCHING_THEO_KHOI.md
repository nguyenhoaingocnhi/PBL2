# TutorFlow – Matching theo môn và khối

Bản cập nhật 19/11/2026. Giữ cấu trúc C++17/Qt6, dữ liệu TXT, giao diện và quy trình quản lý hiện có.

## 1. Sử dụng

- Gia sư → Thêm/Sửa gia sư → Khối muốn dạy: nhập các khối 1–12, cách nhau bằng dấu phẩy, ví dụ `6, 7, 8`. Các giá trị trùng được loại bỏ; dữ liệu sai bị từ chối. Danh sách khối áp dụng cho tất cả môn gia sư khai báo.
- Học sinh → chọn khối và đăng ký các môn. Mỗi môn lấy khối từ hồ sơ học sinh; không cần nhập lại khối vào tên môn. Có thể đăng ký nhiều môn.
- Tìm gia sư → chọn học sinh và môn. Ứng viên phải dạy đủ các môn đã chọn; các điều kiện khối, trạng thái nhận lớp, sức chứa, ngân sách và lịch được xếp hạng để tham khảo. Nếu có điều kiện không khớp, người vận hành phải xác nhận gia sư đồng ý trước khi tạo lớp.
- Lớp học → Tạo/Sửa lớp: chọn học sinh, đánh dấu một hoặc nhiều môn đã đăng ký. Khối tự hiển thị, tên môn tự tạo (ví dụ `11 - Toán, Lý`). Nếu có điều kiện không khớp, hộp thoại yêu cầu xác nhận gia sư đồng ý trước khi lưu. Không tự tạo lớp chỉ vì đăng ký môn.
- Khi ghép/tạo/sửa lớp có điều kiện không khớp, hộp thoại liệt kê ngoại lệ (bao gồm ngày trùng với lớp hiện tại của học sinh hoặc gia sư) và yêu cầu xác nhận. Mặc định Hủy; đóng hộp thoại cũng không lưu lớp. Xác nhận không bỏ qua yêu cầu gia sư dạy đúng môn, dữ liệu hợp lệ hoặc lớp trùng môn/cặp gia sư-học sinh. Lớp có xác nhận được lưu dấu để xem lại.

## 2. Thay đổi mô hình và dữ liệu

| Thành phần | Thay đổi |
|---|---|
| TutorProfile | `Vector<string> teachingGrades` riêng, không dùng `teachingClasses` (ID lớp đang dạy). |
| Tutor | `getTeachingGrades()`, `setTeachingGrades()`, `teachesGrade()`. |
| TutoringClassData | `grade`, `gradeException` (`""`, `confirmed`, `legacy`), `tutorConsent` (`""`, `confirmed`). |
| MatchingService | Xếp hạng ứng viên dạy đủ môn; liệt kê các điều kiện chưa khớp để xác nhận. Điểm xếp hạng cũ không đổi. |
| ClassService | Lấy khối từ Student, xác thực môn/lịch và xung đột; chỉ bỏ qua khối, trạng thái nhận lớp, sức chứa, ngân sách hoặc lịch qua xác nhận tường minh. |
| FileManager | Lưu hồ sơ gia sư thêm cột `grades=6,7,8`; lớp thêm thông tin khối, ngoại lệ và xác nhận gia sư. |

Dữ liệu cũ 15/16 cột gia sư và 10/11/12 cột lớp vẫn đọc được. Khối gia sư chưa từng khai báo được giữ rỗng (không tự đoán). Lớp đã có gia sư trong dữ liệu cũ được đánh dấu `legacy`; khối lớp được lấy từ tên lớp cũ hoặc hồ sơ học sinh nếu tên không chứa khối. Khi lưu, dữ liệu lớp dùng 13 cột, gồm cả dấu xác nhận. Nên giữ bản sao thư mục `data` trước khi dùng bản cập nhật. Không mở dữ liệu đã lưu theo schema mới bằng bản chương trình cũ.

Không cho phép sửa khối học sinh nếu làm lớp chưa hoàn thành không hợp lệ. Lớp đã hoàn thành giữ lịch sử khối. Sửa gia sư không được chuyển xác nhận sang gia sư khác. Xác nhận ngoại lệ gắn với lớp cụ thể; không dùng để bỏ qua môn, dữ liệu không hợp lệ hoặc lớp trùng.

**Giới hạn:** ứng dụng hiện chỉ có đăng nhập quản trị viên. Thông báo xác nhận là hộp thoại tại màn hình quản trị để ghi nhận sự đồng ý, không phải thông báo gửi tới tài khoản/điện thoại riêng của gia sư. Chưa triển khai tài khoản gia sư và luồng đồng ý từ xa.

## 3. Build và kiểm thử

Giải nén vào thư mục mới, mở thư mục `TutorFlow_PBL2`. Trên Windows, cần Qt6 Widgets, CMake và compiler C++17 tương thích. Chạy `run_app.bat` hoặc:

```sh
cmake -S . -B build
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

Nếu chưa tìm thấy Qt, cấu hình `-DCMAKE_PREFIX_PATH=<đường dẫn Qt6>`. Không sao chép build/ cũ vì có thể chạy nhầm executable.

Đã biên dịch backend bằng GCC/C++17 và chạy toàn bộ 442/442 kiểm tra, gồm các ca mới về đúng/sai khối, khối chưa khai báo, nhiều khối, xác nhận ngoài khối, sai môn, quá ngân sách (matching), lưu/đọc lại, đổi gia sư, đổi khối và bảo toàn dữ liệu cũ. Kiểm tra tĩnh UI Phase 2 cũng đạt. Qt6 không có trên môi trường kiểm thử nên chưa build/chạy GUI thực tế.

### Kiểm thử GUI trên Windows

1. Tạo gia sư dạy Toán khối 10, 11; tạo học sinh lớp 11 và 12, cùng đăng ký Toán và có lịch/học phí phù hợp.
2. Tìm gia sư cho từng học sinh: lớp 11 phù hợp; lớp 12 ngoài khối.
3. Chọn lớp 12, Hủy xác nhận: không tạo lớp. Lặp lại, xác nhận đã đồng ý: lớp được tạo với khối 12 và trạng thái ngoại lệ.
4. Tạo hoặc sửa lớp thủ công: danh sách môn lấy đúng từ học sinh; việc đổi học sinh cập nhật khối và danh sách môn.
5. Khởi động lại: kiểm tra khối gia sư và lớp đã xác nhận vẫn còn; đổi sang gia sư khác ngoài khối phải xác nhận lại.
