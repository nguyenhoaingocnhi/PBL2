# PBL2 · Quản lý gia sư và học sinh

TutorFlow là ứng dụng máy tính dành cho **quản trị viên** trung tâm gia sư. Quản trị viên quản lý hồ sơ, tìm gia sư, xếp lớp, lập hợp đồng và ghi nhận thanh toán. Ứng dụng dùng C++17, Qt 6 Widgets, CMake và lưu dữ liệu trong thư mục `data`.

## Chạy thử khi trình bày

1. Mở [run_app.bat](run_app.bat) trên Windows và đăng nhập. Gói trình diễn dùng tài khoản riêng `admin` với mật khẩu `PBL2demo`. Bản làm việc trên máy dùng tài khoản quản trị hiện tại.
2. Bấm vào ô hoặc dòng **Ghi nhớ tài khoản** để điền sẵn tên đăng nhập sau khi đăng nhập thành công. Bỏ chọn để xóa tên đã lưu. Mật khẩu luôn phải nhập lại.
3. Từ **Tổng quan**, mở **Tìm gia sư**, chọn học sinh và môn, so sánh giờ trống và điểm. Chọn gia sư rồi tạo lớp từ giờ rảnh chung.
4. Quay lại **Tổng quan** để xem lớp mới, mở hợp đồng và ghi nhận khoản thu. Đối chiếu lại số liệu ở **Thống kê**.

Mỗi thư mục dữ liệu chỉ mở được một phiên TutorFlow. Để đổi mật khẩu, chọn **Đổi mật khẩu** ở thanh bên. Nếu muốn trình bày lại từ đầu, giải nén bản ZIP vào một thư mục mới. Tài khoản của từng bản nằm trong tệp quản trị riêng.

Ứng dụng lưu thay đổi trong thư mục `data` sau khi thao tác thành công. Đăng xuất không đặt lại dữ liệu.

## Từ hồ sơ đến lớp học

1. Trong **Học sinh** hoặc **Gia sư**, nhập họ tên, số điện thoại và địa chỉ. Chọn các thông tin khác bằng danh sách, ô đánh dấu hoặc bộ chọn ngày giờ. Khu vực được chọn riêng với địa chỉ. Nếu hai học sinh dùng cùng số liên hệ của phụ huynh, hãy kiểm tra và xác nhận khi được hỏi. Học sinh cần có khối và môn học. Gia sư cần có môn dạy, khối muốn dạy và học phí theo giờ.
2. Bấm biểu tượng **kính lúp** trên dòng học sinh hoặc mở **Tìm gia sư**. Danh sách chỉ gồm học sinh còn môn chưa ghép. Chọn một hay nhiều môn rồi bấm **Tìm gia sư phù hợp**.
3. Chọn một dòng kết quả để xem điểm và giờ rảnh chung. Bấm **Chọn gia sư và tạo lớp**, chọn ngày bắt đầu và lịch hằng tuần, rồi bấm **Tạo lớp**. Đây là nơi duy nhất tạo lớp mới.
4. Học sinh còn thiếu môn vẫn xuất hiện trong **Tìm gia sư**. Mỗi lần xác nhận ghép tạo một lớp có gia sư và lịch học. Các môn chưa có gia sư tiếp tục được theo dõi trong hồ sơ học sinh.
5. Trong **Lớp học**, quản trị viên có thể chỉnh ngày bắt đầu, trạng thái và lịch của lớp **Đang mở**. Lớp đã có hợp đồng phải giữ nguyên ngày bắt đầu. Khi lớp **Hoàn thành**, quản trị viên vẫn xem được chi tiết. Lịch và chỗ nhận học sinh của gia sư được giải phóng.

Ví dụ, học sinh khối 10 cần Toán và Tiếng Anh có thể ghép từng môn với hai gia sư khác nhau. Nếu cùng một gia sư phụ trách cả hai môn, hãy chọn cả hai khi tạo lớp.

### Lịch dạy và học

- Bấm **Lịch theo ngày** để xem các buổi dự kiến của lớp đang mở, theo giờ bắt đầu. Chọn ngày hoặc dùng **Hôm trước**, **Hôm nay**, **Hôm sau**. Chọn một dòng để xem lớp, số điện thoại hai bên và địa chỉ của học sinh.
- Khi tạo lớp, ứng dụng gợi ý buổi gần nhất trong lịch trống chung, tối đa 90 phút. **Học từ ngày** là ngày sớm nhất có thể học. Dòng **Buổi đầu tiên** cho biết ngày thực tế sẽ lưu sau khi chọn lịch tuần.
- Lịch dự kiến dựa trên lịch tuần hiện tại. Ứng dụng chưa lưu điểm danh hay lịch nghỉ từng buổi. Chỉ xác nhận hoàn thành từ ngày bắt đầu lớp trở đi.

### Thao tác trên lớp học

**Tổng quan → Lớp học gần đây** và **Lớp học** dùng chung các thao tác. **Xem tất cả** đặt lại bộ lọc và mở trang đầu của danh sách lớp.

| Biểu tượng | Chức năng |
|---|---|
| Bút chì hoặc mắt | Sửa lớp đang mở hoặc xem chi tiết lớp hoàn thành |
| Tờ hợp đồng | Mở hợp đồng đã có hoặc lập hợp đồng cho đúng lớp |
| Thùng rác | Xác nhận trước khi xóa. Lớp có hợp đồng, kể cả hợp đồng đã hủy, được giữ lại |

## Trạng thái hồ sơ, lớp học và hợp đồng

**Tất cả** dùng để bỏ lọc. Mỗi dòng có một trong hai trạng thái tương ứng với từng loại dữ liệu.

| Hồ sơ | Trạng thái | Điều kiện |
|---|---|---|
| Học sinh | Đã ghép đủ | Có đăng ký môn và tất cả môn đều đã có gia sư |
| Học sinh | Cần ghép | Vẫn còn môn chưa có gia sư hoặc hồ sơ chưa đăng ký môn |
| Gia sư | Nhận lớp | Cho phép nhận lớp, có môn và khối dạy, học phí dương, dưới 8 học sinh và còn giờ rảnh |
| Gia sư | Không nhận lớp | Tạm dừng hoặc thiếu một trong các điều kiện trên |
| Lớp học | Đang mở | Đã ghép gia sư và chưa kết thúc |
| Lớp học | Hoàn thành | Đã kết thúc, có thể xem lại các thông tin đã chốt |
| Hợp đồng | Có hiệu lực | Còn hiệu lực, được ghi nhận thêm tiền nếu còn phải thu |
| Hợp đồng | Đã hủy | Ngừng thu, giữ nguyên các khoản đã ghi nhận |

Chỉ lớp **Đang mở** tính vào môn đã ghép và số học sinh của gia sư. Chỉ buổi đã xếp mới chiếm thời gian. Khi lớp hoàn thành, nếu môn còn trong hồ sơ mà chưa có lớp khác, học sinh lại cần ghép môn đó. Xóa môn khỏi nhu cầu học khi học sinh không còn cần học tiếp.

Di chuột lên trạng thái để xem môn cần ghép hoặc lý do gia sư không nhận lớp. Nút có hai mũi tên vòng tròn dùng để bật hoặc tắt quyền nhận lớp mới. Sau khi có giờ trống, người đã bật nhận lớp sẽ tự được xét lại. Người đã tắt vẫn giữ nguyên lựa chọn.

## Địa chỉ, khu vực và giờ học

- **Địa chỉ** gồm số nhà, tên đường và phường/xã. Chọn riêng **Khu vực học** của học sinh hoặc một hay nhiều **Khu vực dạy** của gia sư theo [danh sách quận, huyện Đà Nẵng](https://hoacuong.danang.gov.vn/web/dng-old/gioi-thieu). Hai trường có bộ lọc riêng.
- Bấm **Chọn giờ**, chọn thứ, đánh dấu **Đặt giờ** và chọn giờ bắt đầu, kết thúc theo đồng hồ 24 giờ. Mỗi ngày có một khung giờ. Có thể dùng chung giờ cho các ngày đã chọn. Bỏ dấu **Đặt giờ** ở hồ sơ khi chỉ biết thứ.
- Hồ sơ chỉ ghi thứ được tính là linh hoạt trong ngày đó. Lớp đã xếp chỉ ghi thứ sẽ giữ cả ngày cho đến khi được cập nhật giờ. Hai buổi liền nhau, chẳng hạn 17:00–18:00 và 18:00–20:00, không trùng giờ.
- Khi ghép, ứng dụng trừ lịch bận của cả hai bên rồi gợi ý khoảng trống dài nhất mỗi ngày. Có thể chọn một hoặc nhiều buổi trong các khoảng trống này. Nếu một trong hai hồ sơ đã đặt giờ cho ngày đó, buổi học phải có giờ cụ thể.

## Điều kiện và điểm ghép gia sư

Kết quả chỉ gồm gia sư dạy đúng khối, dạy đủ môn đã chọn, sẵn sàng nhận lớp, đang dạy dưới 8 học sinh khác nhau và còn giờ rảnh chung. Học phí phải dương và nằm trong ngân sách nếu học sinh đã khai báo. Mỗi cặp học sinh và gia sư chỉ có một lớp đang hiệu lực. Ứng dụng kiểm tra lại các điều kiện trước khi lưu.

| Thành phần | Điểm tối đa | Cách tính |
|---|---|---|
| Học phí | 45 | 45 điểm khi học phí bằng hoặc dưới 80% ngân sách, 40 điểm khi cao hơn nhưng vẫn trong ngân sách. Ngân sách bằng 0 được xem là chưa khai báo và tính 22 điểm |
| Kinh nghiệm | 25 | Dưới 1 năm được 5 điểm. Từ 1, 3, 5 và 10 năm lần lượt được 10, 15, 20 và 25 điểm |
| Lịch dạy | 20 | 20 × trung bình tỷ lệ thời gian đáp ứng từng ngày học sinh chọn. Ngày linh hoạt tính đủ nếu có giờ rảnh chung |
| Khu vực | 10 | `10 / (1 + d / 10)` với `d` là số km đến khu vực dạy gần nhất, làm tròn 1 chữ số thập phân. Thiếu khu vực được 5 điểm |

Học sinh rảnh thứ Hai 18:00–20:00 và gia sư rảnh 19:00–21:00 cùng ngày thì giờ chung là 19:00–20:00. Nếu đây là buổi duy nhất, điểm lịch là 10/20.

Khoảng cách đường chim bay được ước tính bằng công thức Haversine từ các điểm đại diện trong [AreaUtils.h](src/utils/AreaUtils.h). Địa chỉ chi tiết không dùng để chấm điểm. Học sinh ở Liên Chiểu được 10/10 khi ghép cùng khu vực, 6,5/10 với Thanh Khê (khoảng 5,5 km) và 4,5/10 với Ngũ Hành Sơn (khoảng 12,3 km).

Tổng điểm trừ 1 điểm cho mỗi học sinh gia sư đang dạy. Hồ sơ cũ có yêu cầu giới tính được cộng 3 điểm khi khớp hoặc trừ 8 điểm khi khác. Kết quả giới hạn trong khoảng 0–100, xếp theo điểm giảm dần. Nếu bằng điểm, ưu tiên học phí thấp hơn, sau đó đến mã gia sư.

## Hợp đồng và thanh toán

- Bấm biểu tượng **hợp đồng** trên dòng lớp đã ghép để xem hợp đồng hiện có. Nếu chưa có, ứng dụng mở biểu mẫu **Tạo hợp đồng lớp học** và chọn sẵn lớp. Mỗi lớp có tối đa một hợp đồng. Học phí theo giờ lấy từ lớp. Ngày lập từ ngày tạo lớp đến hôm nay và không được sau lần thu đầu tiên.
- Trong **Hợp đồng**, chọn mã hợp đồng hoặc mã lớp, tìm theo mã hay tên học sinh, gia sư. Các thẻ **Có hiệu lực** và **Đã hủy** lọc theo hiệu lực. Bộ lọc **Thanh toán** cho phép chọn **Chưa thu**, **Thu một phần** hoặc **Đã thu đủ** theo số tiền đã ghi nhận. Dùng thanh phân trang dưới bảng để chuyển trang.
- Bấm **bút chì** để sửa hợp đồng còn hiệu lực hoặc **ví** để ghi nhận thanh toán. Chọn thu một phần hay thu đủ phần còn lại. Ngày thu phải từ ngày lập hợp đồng đến hôm nay. Có thể xem chi tiết, xuất PDF và hủy hiệu lực. Hợp đồng đã có thanh toán được giữ lại cùng lịch sử thu tiền.

## Thống kê và dữ liệu mẫu

- Mở **Thống kê** để xem số lượng và tỷ lệ của từng trạng thái. Mỗi học sinh chỉ được tính một lần theo khối và một lần cho mỗi môn đã đăng ký. Biểu đồ môn học dùng chung thứ tự và thang đo để đối chiếu số học sinh với số gia sư.
- Hai biểu đồ tháng dùng 12 tháng gần nhất, kể cả tháng chưa phát sinh dữ liệu. Số lớp tính theo ngày bắt đầu. Doanh thu tính theo ngày thực thu, bao gồm cả khoản đã thu trước khi hợp đồng bị hủy.

Bộ mẫu mô phỏng năm 2026, tính đến 17/12. Mỗi khối từ 1 đến 12 có 8 học sinh. Mỗi môn trong 6 môn có 18 học sinh đăng ký và 6 gia sư. Mỗi tháng có 7–9 lớp bắt đầu. Số lượng từng nhóm phân bổ như sau.

| Nhóm | Trạng thái thứ nhất | Trạng thái thứ hai |
|---|---|---|
| 96 học sinh | 48 đã ghép đủ | 48 cần ghép |
| 24 gia sư | 12 nhận lớp | 12 không nhận lớp |
| 96 lớp | 48 đang mở | 48 hoàn thành |
| 72 hợp đồng | 36 có hiệu lực | 36 đã hủy |

Bộ dữ liệu có **24 khoản thu**. Tổng phí dịch vụ đã thu là **7.750.000 đồng**, còn phải thu **8.600.000 đồng** từ các hợp đồng có hiệu lực. Tháng 12/2026 có hai khoản thu tổng cộng **600.000 đồng**. Phí dịch vụ của trung tâm được theo dõi riêng với học phí mỗi giờ của gia sư. Các biểu đồ 12 tháng thay đổi theo ngày trên máy.

Hồ sơ và thông tin liên hệ được mô phỏng để trình diễn. Khối của lớp đã hoàn thành được lưu theo lúc mở lớp. Ví dụ, `SV001` từng học Tiếng Anh khối 11 ở lớp `LH003`, hiện học khối 12 và cần ghép Ngữ văn.

Chạy `python -X utf8 tools/generate_demo.py` để tạo lại bốn tệp mẫu. Tập lệnh chỉ ghi vào `data/demo` để kiểm thử, không thay dữ liệu đang dùng.

## Đọc mã từ một ví dụ ghép lớp

Với bộ dữ liệu ban đầu, chọn học sinh `SV001` Đặng Hoàng Phúc và môn Ngữ văn. Gia sư `GS010` Đỗ Thanh Vy dạy khối 12 với mức 170.000 đồng/giờ, trong ngân sách 200.000 đồng/giờ của học sinh.

1. [FileManager::loadStudents](src/repositories/FileManager.cpp) đọc sáu cột đầu vào `PersonInfo`, rồi đọc khối, môn và lịch vào `StudentProfile`. [Student](src/entities/Student.h) kế thừa [Person](src/entities/Person.h). Gọi `toString()` qua tham chiếu `Person&` sẽ dùng cách ghi của học sinh hoặc gia sư tùy đối tượng thực tế. Có thể chạy ví dụ này trong `testEntityRows` ở [bộ kiểm thử](tests/backend_test.cpp).
2. Khi quản trị viên chọn Ngữ văn, [MatchingService](src/services/MatchingService.cpp) kiểm tra gia sư có dạy môn và khối đó, có lịch phù hợp và đáp ứng ngân sách hay không. Chỉ gia sư đủ điều kiện mới được chấm điểm.
3. Khi tạo lớp, [ClassService::create](src/services/ClassService.cpp) kiểm tra lại lịch trước khi lưu. Nếu đây là lớp mới đầu tiên thì `LH097` lưu mã `SV001` và `GS010`. Hàm `synchronize()` tính lại các môn còn thiếu từ những lớp đang mở. Học sinh chuyển sang **Đã ghép đủ**. Số học sinh đã ghép đủ tăng từ 48 lên 49.
4. [ContractService](src/services/ContractService.cpp) lưu mã lớp trong hợp đồng loại `CLASS`. Mỗi khoản thu lưu mã hợp đồng. Thử lập hợp đồng phí 300.000 đồng rồi ghi nhận 100.000 đồng. Khoản còn phải thu là 200.000 đồng. Nếu hủy hợp đồng, trung tâm vẫn ghi nhận 100.000 đồng đã thu và dừng thu phần còn lại.

**Liên hệ với cơ sở dữ liệu.** Một học sinh có thể tham gia nhiều lớp, một gia sư có thể dạy nhiều lớp. Mỗi lớp liên kết một học sinh với một gia sư. Một lớp có tối đa một hợp đồng lớp, một hợp đồng có thể có nhiều khoản thu. Dữ liệu nằm trong tệp TXT nên chương trình tự kiểm tra mã trùng, mã tham chiếu và điều kiện xóa. Ví dụ, hợp đồng đã có khoản thu chỉ được hủy để giữ lại lịch sử.

## Biên dịch và chạy

Cần CMake 3.16 trở lên, trình biên dịch C++17 và Qt 6 Widgets cho bản giao diện. Chạy trong thư mục `PBL2 - Gia sư và học sinh`.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Trên Windows, chạy `run_app.bat` hoặc mở `build/PBL2App.exe`. Sau khi sửa mã nguồn, biên dịch lại trước khi chạy. Nếu CMake chưa tìm được Qt, thêm `-DCMAKE_PREFIX_PATH=<đường dẫn Qt6>` vào lệnh cấu hình. Để chỉ kiểm thử backend, cấu hình với `-DBUILD_QT_APP=OFF`.

Biểu tượng trong thanh điều hướng, tiêu đề và nút thao tác dùng chung bộ [Lucide](https://lucide.dev/). Các tệp được đóng gói trong tài nguyên Qt kèm [giấy phép](assets/lucide/LICENSE) và dùng được khi ngoại tuyến.

## Kiểm tra tính nhất quán của dữ liệu

Hai lệnh đầu chỉ đọc các tệp TXT để đối chiếu học sinh, gia sư, lớp, hợp đồng và khoản thu. Lệnh cuối kiểm tra mã giao diện và các biểu tượng.

    python -X utf8 tools/check_data.py
    python -X utf8 tools/check_data.py --demo data/demo
    python -X utf8 tools/check_ui_phase2.py

Công cụ đối chiếu số môn đã ghép, sĩ số từng gia sư, khối dạy, ngân sách, giờ học, môn ghép trùng và liên kết hợp đồng. Thông tin cá nhân trong hồ sơ vẫn cần đối chiếu với người cung cấp khi có nghi vấn.

## Dữ liệu và mã nguồn

Sao lưu thư mục `data` trước khi thay dữ liệu. Các cột được phân cách bằng `|`. Ngày dùng định dạng `dd/MM/yyyy`. Học phí và ngân sách tính bằng đồng/giờ.

- `student.txt` có 15 cột gồm mã, họ tên, SĐT, địa chỉ, giới tính, ngày sinh, khối, môn cần học, lịch rảnh, học lực, giới tính gia sư mong muốn, ngân sách/giờ, ghi chú, đã ghép đủ môn và `area=Liên Chiểu`. Khi đọc hồ sơ cũ chưa có `area=`, nếu ô địa chỉ chỉ chứa tên quận/huyện thì ứng dụng chuyển tên này sang khu vực và để trống địa chỉ. Địa chỉ chi tiết được giữ nguyên.
- `tutor.txt` có 16 cột gồm mã, họ tên, SĐT, địa chỉ, giới tính, ngày sinh, môn dạy, trình độ, số năm kinh nghiệm, mô tả kinh nghiệm, học phí/giờ, lịch rảnh, khu vực dạy, cho phép nhận lớp mới, số học sinh hiện có và `grades=6,7,8`.
- `class.txt` có 13 cột gồm mã lớp, mã học sinh, mã gia sư, môn, lịch, ngày bắt đầu, trạng thái, học phí/giờ, ngày tạo, ngày cập nhật, khối và hai cột lịch sử. Lớp mới để trống hai cột cuối. Ứng dụng vẫn đọc bản ghi cũ 10–12 cột. Các lớp cũ đã ghép và chưa kết thúc được chuyển thành **Đang mở**. Với yêu cầu chưa có gia sư, ứng dụng đối chiếu khối, môn và hợp đồng trước khi lưu bản gốc vào `data/archive/class_before_two_states*.txt`. Trường hợp thiếu liên kết sẽ chặn ghi đè.
- Ba tệp trên dùng cùng định dạng lịch, ví dụ `T2 18:00-20:00,T4 17:30-19:00,CN`. Lịch chỉ ghi ngày như `T2,T4,T6` vẫn dùng được.
- `contracts.txt` lưu hợp đồng và khoản thu. `admin.txt` lưu tên tài khoản, muối và mật khẩu đã băm.

Mã nguồn được chia thành [thực thể](src/entities), [cấu trúc dữ liệu](src/structures), [dịch vụ nghiệp vụ](src/services), [đọc và ghi dữ liệu](src/repositories), [tiện ích](src/utils) và [giao diện](src/ui). [Bộ kiểm thử backend](tests/backend_test.cpp) kiểm tra ghép lớp, trùng lịch, hợp đồng và khả năng khôi phục khi lưu lỗi.
