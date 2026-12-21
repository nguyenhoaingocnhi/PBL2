# PBL2 · Quản lý gia sư và học sinh

TutorFlow là ứng dụng máy tính dành cho **quản trị viên** trung tâm gia sư. Quản trị viên quản lý hồ sơ, tìm gia sư, xếp lớp, theo dõi hợp đồng và ghi nhận thanh toán. Ứng dụng dùng C++17, Qt 6 Widgets, CMake và lưu dữ liệu trong thư mục `data`.

## Chạy thử khi trình bày

1. Mở [run_app.bat](run_app.bat) trên Windows và đăng nhập. Gói trình diễn dùng tài khoản riêng `admin` với mật khẩu `PBL2demo`. Bản làm việc trên máy dùng tài khoản quản trị hiện tại.
2. Bấm vào ô hoặc dòng **Ghi nhớ tài khoản** để điền sẵn tên đăng nhập sau khi đăng nhập thành công. Bỏ chọn để xóa tên đã lưu. Mật khẩu luôn phải nhập lại.
3. Từ **Tổng quan**, mở **Tìm gia sư**, chọn học sinh và môn, so sánh giờ trống và điểm. Chọn gia sư rồi tạo lớp từ giờ rảnh chung.
4. Quay lại **Tổng quan**, mở hợp đồng từ dòng lớp vừa tạo. Đóng cửa sổ chi tiết, đặt phí dịch vụ rồi ghi nhận một khoản thu. Đối chiếu doanh thu ở **Thống kê**.

Mỗi thư mục dữ liệu chỉ mở được một phiên TutorFlow. Để đổi mật khẩu, chọn **Đổi mật khẩu** ở thanh bên. Nếu muốn trình bày lại từ đầu, giải nén bản ZIP vào một thư mục mới. Tài khoản của từng bản nằm trong tệp quản trị riêng.

Ứng dụng lưu thay đổi trong thư mục `data` sau khi thao tác thành công. Đăng xuất không đặt lại dữ liệu.

## Từ hồ sơ đến lớp học

1. Trong **Học sinh** hoặc **Gia sư**, nhập thông tin cá nhân, chọn khu vực và lịch rảnh. Nếu hai học sinh dùng chung số điện thoại của phụ huynh, kiểm tra và xác nhận khi được hỏi.
2. Với học sinh, chọn năm sinh để ứng dụng gợi ý khối theo năm học bắt đầu vào tháng 9. Có thể sửa khối từ 1 đến 12 nếu học sớm hoặc muộn. Đổi ngày, tháng sinh hoặc mở lại hồ sơ vẫn giữ khối đã chọn. Với gia sư, khai báo môn dạy, khối và học phí theo giờ.
3. Bấm **kính lúp** trên dòng học sinh hoặc mở **Tìm gia sư**. Chọn học sinh chưa khóa còn thiếu môn, đánh dấu một hoặc nhiều môn rồi bấm **Tìm gia sư phù hợp**.
4. Xem điểm và giờ rảnh chung, bấm **Chọn gia sư và tạo lớp**. Kiểm tra buổi đầu tiên và lịch hằng tuần rồi bấm **Tạo lớp**. Ứng dụng lưu lớp và hợp đồng cùng lúc. Học sinh còn thiếu môn vẫn xuất hiện trong danh sách cần ghép.

Ví dụ, học sinh khối 10 đang học Toán muốn học thêm Tiếng Anh. Hãy thêm Tiếng Anh vào hồ sơ học sinh. Nếu gia sư hiện tại dạy được cả hai môn, vào **Lớp học**, bấm **bút chì** trên lớp đang mở và chọn **Bổ sung môn**. Nếu cần gia sư khác, ghép riêng môn Tiếng Anh ở **Tìm gia sư**.

### Lên khối theo năm học

Vào ngày **1/9** hằng năm, học sinh lên một khối, tối đa khối 12. Ứng dụng tính cả những năm đã qua khi hồ sơ bị khóa, máy ở chế độ ngủ hoặc ứng dụng đã đóng. Ví dụ, học sinh học khối 3 năm 2026–2027 sẽ lên khối 4 ngày 01/09/2027 và khối 5 ngày 01/09/2028. Thao tác khóa hoặc mở khóa không đổi mốc năm học.

Với hồ sơ cũ chưa có mốc, ứng dụng lấy khối đang lưu làm khối của năm học hiện tại trong lần mở đầu tiên. Khi bạn chỉnh khối thành công, lần lên khối tiếp theo sẽ tính từ khối vừa chọn. Bảng học sinh, phần tìm gia sư và biểu đồ thống kê dùng cùng khối hiện tại.

- Lớp đang mở lên khối cùng học sinh nếu gia sư đăng ký dạy khối mới và các môn vẫn phù hợp. Nếu cần xem lại thỏa thuận, lớp giữ khối đang dạy và hiện chữ **(cũ)**. Khi gia sư đăng ký thêm khối hiện tại của học sinh và các môn vẫn phù hợp, lớp cập nhật khối cùng lúc với hồ sơ gia sư.
- Lớp đã khóa hiển thị khối lúc khóa và khối hiện tại của học sinh, ví dụ **3 → 5**. Khối của lớp chỉ thay đổi khi mở khóa thành công. Việc lên khối không tự mở khóa hồ sơ, hủy hợp đồng hay thay đổi khoản thu.

### Xem chi tiết hồ sơ

Trong **Học sinh** hoặc **Gia sư**, tìm theo mã hoặc tên rồi bấm biểu tượng **mắt** trên dòng cần xem. Cửa sổ chi tiết hiển thị thông tin liên hệ, trạng thái hồ sơ và lịch rảnh.

- Với học sinh, kiểm tra khối, môn đã đăng ký, môn còn thiếu và ngân sách theo giờ.
- Với gia sư, xem khối và môn dạy, khu vực nhận lớp, học phí và số học sinh đang dạy.

Cuộn xuống **Lớp đang học** hoặc **Lớp đang dạy** để xem mã lớp, môn, tên người học hoặc gia sư và lịch từng lớp. Có thể chọn và sao chép nội dung. Nếu cần sửa hồ sơ, bấm **Đóng** rồi chọn **bút chì** trên cùng dòng.

### Lịch dạy và học

- Trong hồ sơ học sinh, bấm **Chọn giờ** để thêm nhiều khung rảnh, kể cả nhiều khung trong cùng một ngày. Khi tạo học sinh cần ít nhất **2 khung cho mỗi môn** (ví dụ: 2 môn cần 4 khung). Có thể dùng chung giờ cho nhiều ngày. Bỏ chọn **Cả ngày** nếu rảnh cả ngày.
- Gia sư vẫn chọn tối đa một khung cho mỗi ngày. Nếu lịch lớp chỉ ghi thứ mà thiếu giờ, ứng dụng dành cả ngày đó cho lớp.
- Khi ghép, ứng dụng trừ lịch bận của cả hai bên và liệt kê các khoảng trống chung từ **60 phút liên tục**. Ví dụ, hai bên rảnh thứ Hai từ 14:00 đến 21:00, gia sư bận từ 16:00 đến 18:00. Có thể chọn khung 14:00–16:00 hoặc 18:00–21:00. Mỗi lớp vẫn chỉ xếp một buổi mỗi ngày.
- Nếu một bên đã đặt giờ, buổi học phải ghi giờ cụ thể. Hai buổi có thể nối tiếp nhau. Mỗi buổi mới hoặc đổi giờ phải dài ít nhất 60 phút. Buổi ngắn đã lưu được giữ lại nếu không đổi thứ và giờ.
- **Học từ ngày** là ngày sớm nhất có thể học. Ứng dụng gợi ý một buổi tối đa 90 phút. Dòng **Buổi đầu tiên** cho biết ngày bắt đầu thực tế theo lịch tuần.
- Trong **Lớp học**, tìm theo thứ hoặc giờ, chẳng hạn `T2`, `18:00` hay `T2, T4` nếu hai ngày được gộp trên bảng. Ô **Lịch học** tìm theo cả chuỗi đã lưu và cách hiển thị. Bấm **Xóa bộ lọc** để xem lại toàn bộ danh sách.

### Thao tác trên lớp học

**Tổng quan → Lớp học gần đây** hiển thị 5 lớp có mã lớn nhất, kể cả lớp đã khóa. Trang **Lớp học** cũng sắp xếp theo phần số của mã lớp từ lớn đến nhỏ. **Xem tất cả** đặt lại bộ lọc và mở trang đầu của danh sách.

Trang **Lớp học** có ba thẻ **Tất cả**, **Đang mở** và **Đã khóa**. Đổi thẻ vẫn giữ các điều kiện tìm kiếm. **Tổng lớp** bằng số lớp đang mở cộng số lớp đã khóa. Cửa sổ chi tiết chỉ hiển thị trạng thái. Dùng biểu tượng **ổ khóa** trên bảng để thay đổi trạng thái lớp.

Các bảng lớp học, học sinh và gia sư hiển thị **Khối** và **Môn học** ở hai cột riêng. Hai bảng lớp học dùng chung các thao tác dưới đây.

| Biểu tượng | Chức năng |
|---|---|
| Bút chì hoặc mắt | Đổi lịch, bổ sung môn cho lớp đang mở hoặc xem chi tiết lớp đã khóa |
| Tờ hợp đồng | Xem hợp đồng của đúng lớp trên dòng đã chọn |
| Ổ khóa | Khóa lớp và hủy hợp đồng, hoặc mở lại lớp và khôi phục hợp đồng |

**Bổ sung môn** chỉ hiện khi cả hai hồ sơ đều mở khóa và gia sư dạy được môn còn thiếu ở đúng khối. Lớp giữ các môn cũ, học phí theo giờ và hợp đồng. Khi ghép mới, ứng dụng kiểm tra xem học sinh và gia sư đã có lớp đang mở với nhau hay chưa.

**Đổi ngày bắt đầu** chỉ áp dụng khi lớp đang mở, ngày bắt đầu cũ còn ở tương lai và hợp đồng chưa từng có phiếu thu. Phiếu đã hủy vẫn thuộc lịch sử thu tiền. Ngày mới phải từ hôm nay trở đi. Kiểm tra lại **Buổi đầu tiên** khi đổi ngày hoặc lịch tuần.

### Khóa và mở khóa lớp

Bấm **ổ khóa** một lần trong **Tổng quan**, **Lớp học** hoặc **Hợp đồng** để đổi trạng thái. Bấm lại để đảo ngược thao tác.

- **Khóa lớp** chuyển hợp đồng sang **Đã hủy**. Lịch của lớp được giải phóng.
- **Mở khóa lớp** chuyển hợp đồng cũ sang **Có hiệu lực** ngay. Lớp giữ môn và lịch cũ, cập nhật khối theo học sinh. Trạng thái khóa của hồ sơ học sinh và gia sư được giữ nguyên.

Khi mở lại lớp, ứng dụng không yêu cầu ghép lại. Nếu lịch cũ trùng với lớp khác, bạn có thể bấm **bút chì** trong **Lớp học** để đổi lịch sau.

Khóa và mở khóa lớp giữ nguyên mã lớp, mã hợp đồng, học phí, phí dịch vụ và lịch sử phiếu thu. Các phiếu thu hợp lệ vẫn tính vào doanh thu.

| Trạng thái lớp | Trạng thái hợp đồng | Số tiền còn phải thu |
|---|---|---|
| Đang mở | **Có hiệu lực** | Phí dịch vụ trừ tổng tiền trên các phiếu thu chưa hủy |
| Đã khóa | **Đã hủy** | 0 đồng |

Khi mở khóa lớp thành công, hợp đồng cũ tự có hiệu lực trở lại. Ví dụ, với phí dịch vụ 400.000 đồng và số đã thu 150.000 đồng, sau khi mở khóa cần thu thêm 250.000 đồng. Nếu đã thu đủ, số còn phải thu vẫn là 0 đồng.

Ứng dụng kiểm tra lại các tệp hồ sơ và lớp trước khi ghi. Nếu tệp đã thay đổi bên ngoài ứng dụng, hãy kiểm tra bản vừa sửa rồi đăng nhập lại để nạp dữ liệu mới.

## Trạng thái hồ sơ, lớp học và hợp đồng

- Trong **Học sinh**, bấm biểu tượng **ổ khóa** trên dòng học sinh để khóa hoặc mở khóa. Đây là nơi duy nhất thay đổi trạng thái khóa. Sửa và lưu hồ sơ vẫn giữ trạng thái hiện tại.
- Khi **Thêm gia sư**, nhập học phí theo giờ lớn hơn 0 và chọn lịch rảnh. Hồ sơ mới mặc định chưa khóa. Sau khi lưu, có thể dùng biểu tượng **ổ khóa** trên danh sách hoặc chọn **Khóa nhận lớp mới** khi chỉnh sửa hồ sơ.

Khóa hồ sơ tạm dừng ghép mới và bổ sung môn. Các lớp hiện có vẫn giữ lịch, sĩ số và hợp đồng. Cả hai bảng hồ sơ đều không có nút xóa.

| Hồ sơ | Trạng thái | Điều kiện |
|---|---|---|
| Học sinh | Đã ghép đủ | Hồ sơ chưa khóa và tất cả môn đã đăng ký đều có gia sư |
| Học sinh | Cần ghép | Học sinh chưa khóa còn thiếu gia sư cho ít nhất một môn hoặc chưa đăng ký môn |
| Học sinh | Hết lịch rảnh | Còn môn chưa ghép nhưng các khung rảnh đều đã được dùng |
| Học sinh | Đã khóa | Tạm dừng tìm gia sư cho học sinh này |
| Gia sư | Sẵn sàng | Đã mở khóa, có môn và khối dạy, học phí dương, dưới 8 học sinh và còn ít nhất một khoảng rảnh đủ 60 phút |
| Gia sư | Đã khóa | Tạm dừng nhận lớp mới |
| Gia sư | Chưa sẵn sàng | Thiếu điều kiện hồ sơ, đã đủ 8 học sinh hoặc các lớp đang mở đã dùng hết lịch rảnh; cột **Lý do** nêu nguyên nhân |
| Lớp học | Đang mở | Đã ghép gia sư và chưa kết thúc |
| Lớp học | Đã khóa | Chỉ xem thông tin lớp, không giữ giờ học hoặc chỗ của gia sư |
| Hợp đồng | Có hiệu lực | Còn hiệu lực, được ghi nhận thêm tiền nếu còn phải thu |
| Hợp đồng | Đã hủy | Ngừng thu, giữ lịch sử thanh toán |

Trong danh sách **Gia sư**, thẻ **Tất cả** hiển thị cả gia sư **Chưa sẵn sàng**. Cột **Lý do** cho biết vì sao gia sư chưa thể nhận lớp, bao gồm cả trường hợp đã hết lịch rảnh. Trang **Tổng quan**, **Gia sư** và **Thống kê** gộp các lý do này vào **Chưa sẵn sàng** và cập nhật số liệu khi lớp được tạo, chỉnh sửa, khóa hoặc mở khóa.

## Địa chỉ và khu vực

**Địa chỉ** gồm số nhà, tên đường và phường/xã. Chọn riêng **Khu vực học** của học sinh hoặc một hay nhiều **Khu vực dạy** của gia sư theo [danh sách quận, huyện Đà Nẵng](https://hoacuong.danang.gov.vn/web/dng-old/gioi-thieu). Hai trường có bộ lọc riêng.

## Điều kiện và điểm ghép gia sư

Ứng dụng chỉ chấm điểm gia sư sẵn sàng, dạy đúng khối và đủ các môn đã chọn, có giờ trống chung từ 60 phút và đáp ứng ngân sách nếu học sinh đã khai báo. Ứng dụng kiểm tra lại các điều kiện trước khi lưu.

| Thành phần | Điểm tối đa | Cách tính |
|---|---|---|
| Học phí | 45 | 45 điểm khi học phí bằng hoặc dưới 80% ngân sách, 40 điểm khi cao hơn nhưng vẫn trong ngân sách. Ngân sách bằng 0 được xem là chưa khai báo và tính 22 điểm |
| Kinh nghiệm | 25 | Dưới 1 năm được 5 điểm. Từ 1, 3, 5 và 10 năm lần lượt được 10, 15, 20 và 25 điểm |
| Lịch dạy | 20 | Lấy khoảng trống chung dài nhất đủ 60 phút của từng ngày, chia cho thời gian học sinh đăng ký rồi tính trung bình các ngày và nhân 20. Ngày linh hoạt tính đủ khi có một khoảng phù hợp |
| Khu vực | 10 | `10 / (1 + d / 10)` với `d` là số km đến khu vực dạy gần nhất, làm tròn 1 chữ số thập phân. Thiếu khu vực được 5 điểm |

Học sinh rảnh thứ Hai 18:00–20:00 và gia sư rảnh 19:00–21:00 cùng ngày thì giờ chung là 19:00–20:00. Nếu đây là buổi duy nhất, điểm lịch là 10/20.

Khoảng cách đường chim bay được ước tính bằng công thức Haversine từ các điểm đại diện trong [AreaUtils.h](src/utils/AreaUtils.h). Địa chỉ chi tiết không dùng để chấm điểm. Học sinh ở Liên Chiểu được 10/10 khi ghép cùng khu vực, 6,5/10 với Thanh Khê (khoảng 5,5 km) và 4,5/10 với Ngũ Hành Sơn (khoảng 12,3 km).

Tổng điểm trừ 1 điểm cho mỗi học sinh gia sư đang dạy. Hồ sơ cũ có yêu cầu giới tính được cộng 3 điểm khi khớp hoặc trừ 8 điểm khi khác. Kết quả giới hạn trong khoảng 0–100, xếp theo điểm giảm dần. Nếu bằng điểm, ưu tiên học phí thấp hơn, sau đó đến mã gia sư.

## Hợp đồng và thanh toán

Mỗi lớp có một hợp đồng. Số hợp đồng trùng với phần số của mã lớp, chẳng hạn **LH001** đi với **CTC1** và **LH094** đi với **CTC94**. Hợp đồng lấy ngày tạo lớp và học phí theo giờ lúc ghép. **Phí dịch vụ** là khoản trung tâm thu riêng.

Trong **Hợp đồng**, bấm biểu tượng **mắt** hoặc nhấp đúp vào dòng hợp đồng để xem chi tiết và lịch sử thu tiền. Dùng **ổ khóa** để [khóa hoặc mở khóa lớp](#khóa-và-mở-khóa-lớp) gắn với hợp đồng. Nếu đang lọc **Có hiệu lực**, hãy chuyển sang **Đã hủy** hoặc **Tất cả** để tìm lại hợp đồng sau khi khóa lớp.

1. Hợp đồng mới có phí 0 đồng, thuộc nhóm **Chưa đặt phí**. Bấm **bút chì** để đặt phí hoặc sửa ghi chú khi hợp đồng còn hiệu lực. Phí mới phải ít nhất bằng số tiền đã thu hợp lệ. Ngày lập phải từ ngày tạo lớp đến hôm nay và không được sau ngày thu trên phiếu hợp lệ đầu tiên.
2. Bấm **ví** để thu một phần hoặc thu đủ phần còn lại. Chọn ngày thu từ ngày lập hợp đồng đến hôm nay. Có thể chọn phương thức và nhập ghi chú.
3. Tìm theo mã hợp đồng, mã lớp, mã hoặc tên học sinh và gia sư. Lọc theo hiệu lực hoặc tình trạng thanh toán. Với phí dương, ba mức là **Chưa thu**, **Thu một phần** và **Đã thu đủ**. Phí 0 đồng được lọc riêng.
4. Nếu ghi nhầm, mở **Chi tiết hợp đồng**, bấm **Hủy phiếu thu**, chọn phiếu, nhập lý do và xác nhận. Phiếu vẫn giữ mã, ngày, số tiền và ghi chú gốc. Chi tiết hợp đồng và bản PDF hiển thị thêm ngày và lý do hủy. Mỗi phiếu chỉ hủy được một lần.

Hủy phiếu làm giảm doanh thu của **tháng thu ban đầu**. Nếu hợp đồng còn hiệu lực, số tiền tương ứng trở lại phần còn phải thu. Nếu hợp đồng đã hủy, vẫn có thể hủy phiếu ghi nhầm và công nợ vẫn bằng 0. Bảng hợp đồng, cửa sổ chi tiết và bản PDF đều cho biết lớp đã khóa.

## Thống kê và dữ liệu mẫu

**Thống kê** tự cập nhật sau mỗi thay đổi đã lưu trong TutorFlow và khi sang ngày mới. Ứng dụng kiểm tra lại ngày khi bạn quay lại cửa sổ. Bạn có thể nhấn **Làm mới** để cập nhật số liệu ngay. TutorFlow không tự dò các thay đổi bên ngoài trong tệp TXT.

Trong **Thống kê**, mỗi biểu đồ tròn tính tỷ lệ trên tổng số của nhóm, kể cả hồ sơ và lớp đã khóa. Mỗi bản ghi thuộc đúng một trạng thái.

| Biểu đồ | Trạng thái | Tổng trong bộ mẫu |
|---|---|---:|
| Học sinh | Đã ghép đủ (48), Cần ghép (48), Hết lịch rảnh (0), Đã khóa (0) | 96 |
| Gia sư | Sẵn sàng (12), Đã khóa (12), Chưa sẵn sàng (0) | 24 |
| Lớp học | Đang mở (48), Đã khóa (48) | 96 |
| Hợp đồng | Có hiệu lực (48), Đã hủy (48) | 96 |

Biểu đồ **Gia sư** gộp các trường hợp chưa đủ điều kiện nhận lớp vào **Chưa sẵn sàng**; lý do chi tiết được hiển thị trong danh sách gia sư.

Chỉ số **Tỷ lệ ghép đủ môn** tính trên số học sinh chưa khóa. Ví dụ, trong 10 học sinh có 2 em đã khóa và 4 em đã ghép đủ. Phần **Đã ghép đủ** trên biểu đồ tròn chiếm 4/10 = 40%. Chỉ số ghép đủ môn là 4/8 = 50%.

- **Học sinh theo môn** chỉ tính học sinh chưa khóa, mỗi em một lần cho mỗi môn đã đăng ký. **Học sinh theo khối** tính cả học sinh đã khóa. Hai biểu đồ môn học dùng cùng thứ tự và thang đo.
- Hai biểu đồ tháng hiển thị 12 tháng gần nhất. Số lớp chỉ tính các lớp chưa khóa có ngày bắt đầu đã đến. Doanh thu tính theo ngày ghi trên các phiếu thu còn hiệu lực, kể cả khi lớp đã khóa.

Bộ mẫu mô phỏng năm 2026, tính đến 17/12. Mỗi khối từ 1 đến 12 có 8 học sinh. Mỗi môn trong 6 môn có 18 học sinh đăng ký và 6 gia sư. 48 lớp đang mở bắt đầu từ tháng 6 đến tháng 12.

Mỗi lớp trong bộ mẫu có một hợp đồng. Có 24 hợp đồng với phí dịch vụ 0 đồng. Bộ dữ liệu có **24 khoản thu**. Tổng phí dịch vụ đã thu là **7.750.000 đồng**, còn phải thu **6.150.000 đồng** từ các hợp đồng có hiệu lực. Tháng 12/2026 có hai khoản thu tổng cộng **600.000 đồng**. Phí dịch vụ của trung tâm được theo dõi riêng với học phí mỗi giờ của gia sư. Các biểu đồ 12 tháng thay đổi theo ngày trên máy.

Hồ sơ và thông tin liên hệ được mô phỏng để trình diễn. Lớp đã khóa giữ khối cũ cho đến khi mở khóa thành công. Ví dụ, `SV001` từng học Tiếng Anh khối 11 ở lớp `LH003`, hiện học khối 12 và cần ghép Ngữ văn.

Chạy `python -X utf8 tools/generate_demo.py` để tạo lại bốn tệp mẫu. Tập lệnh chỉ ghi vào `data/demo` để kiểm thử, không thay dữ liệu đang dùng.

## Đọc mã từ một ví dụ ghép lớp

Với bộ dữ liệu ban đầu, chọn học sinh `SV001` Đặng Hoàng Phúc và môn Ngữ văn. Gia sư `GS010` Đỗ Thanh Vy dạy khối 12 với mức 170.000 đồng/giờ, trong ngân sách 200.000 đồng/giờ của học sinh.

1. [FileManager::loadStudents](src/repositories/FileManager.cpp) đọc sáu cột đầu vào `PersonInfo`, rồi đọc khối, môn và lịch vào `StudentProfile`. [Student](src/entities/Student.h) kế thừa [Person](src/entities/Person.h). Gọi `toString()` qua tham chiếu `Person&` sẽ dùng cách ghi của học sinh hoặc gia sư tùy đối tượng thực tế. Có thể chạy ví dụ này trong `testEntityRows` ở [bộ kiểm thử](tests/backend_test.cpp).
2. Khi quản trị viên chọn Ngữ văn, [MatchingService](src/services/MatchingService.cpp) kiểm tra gia sư có dạy môn và khối đó, có lịch phù hợp và đáp ứng ngân sách hay không. Chỉ gia sư đủ điều kiện mới được chấm điểm.
3. Khi tạo lớp, [ClassService::create](src/services/ClassService.cpp) kiểm tra lại lịch trước khi lưu. Nếu đây là lớp mới đầu tiên thì `LH097` lưu mã `SV001` và `GS010`. Hàm `synchronize()` tính lại các môn còn thiếu từ những lớp đang mở. Học sinh chuyển sang **Đã ghép đủ**. Số học sinh đã ghép đủ tăng từ 48 lên 49.
4. [ContractService](src/services/ContractService.cpp) lập hợp đồng `CTC97` cho lớp `LH097`. Thử đặt phí dịch vụ 300.000 đồng rồi ghi nhận 100.000 đồng. Phần còn phải thu là 200.000 đồng. Bấm **ổ khóa** trên dòng `CTC97` để khóa `LH097`. Trung tâm dừng thu và giữ 100.000 đồng trong doanh thu. Khi mở khóa thành công, công nợ trở lại 200.000 đồng.

**Liên hệ với cơ sở dữ liệu.** Một học sinh hoặc gia sư có thể tham gia nhiều lớp. Mỗi lớp lưu mã học sinh và mã gia sư. Hợp đồng lưu mã lớp, từng phiếu thu lưu mã hợp đồng. Các mã này giúp tra cứu đúng lịch sử ngay cả khi tên người trùng nhau. Vì dữ liệu nằm trong tệp TXT, chương trình tự kiểm tra mã trùng và các liên kết trước khi lưu.

## Biên dịch và chạy

Cần CMake 3.16 trở lên, trình biên dịch C++17 và Qt 6 Widgets cho bản giao diện. Chạy trong thư mục `PBL2 - Gia sư và học sinh`.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Trên Windows, chạy `run_app.bat` để biên dịch cập nhật rồi mở ứng dụng. Nếu mở trực tiếp `build/PBL2App.exe`, hãy biên dịch lại sau khi sửa mã nguồn. Nếu CMake chưa tìm được Qt, thêm `-DCMAKE_PREFIX_PATH=<đường dẫn Qt6>` vào lệnh cấu hình. Để chỉ kiểm thử backend, cấu hình với `-DBUILD_QT_APP=OFF`.

Biểu tượng trong thanh điều hướng, tiêu đề và nút thao tác dùng chung bộ [Lucide](https://lucide.dev/). Các tệp được đóng gói trong tài nguyên Qt kèm [giấy phép](assets/lucide/LICENSE) và dùng được khi ngoại tuyến.

## Kiểm tra tính nhất quán của dữ liệu

Hai lệnh đầu chỉ đọc các tệp TXT để đối chiếu học sinh, gia sư, lớp, hợp đồng và khoản thu. Lệnh cuối kiểm tra mã giao diện và các biểu tượng.

    python -X utf8 tools/check_data.py
    python -X utf8 tools/check_data.py --demo data/demo
    python -X utf8 tools/check_ui_phase2.py

Công cụ đối chiếu số môn đã ghép, số học sinh của từng gia sư, khối dạy, ngân sách, giờ học, môn ghép trùng và liên kết hợp đồng. Thông tin cá nhân trong hồ sơ vẫn cần đối chiếu với người cung cấp khi có nghi vấn.

Công cụ kiểm tra mã trùng trên toàn tệp và tính cả lớp đã khóa trong **Tổng lớp**. Lớp đã khóa được kiểm tra liên kết với hồ sơ và hợp đồng, nhưng không tính vào lịch bận, số môn đã ghép hoặc số học sinh của gia sư. Với dữ liệu cũ, công cụ cho biết số hợp đồng cần hủy hoặc khôi phục khi mở ứng dụng và tính số còn phải thu sau khi đồng bộ. Với lớp mở lại, chênh lệch giữa thỏa thuận cũ và điều kiện ghép mới được liệt kê trong phần cảnh báo khi chạy công cụ. Các tệp dữ liệu gốc được giữ nguyên khi chạy công cụ này.

## Lưu dữ liệu và khôi phục khi gặp lỗi

- Mỗi thư mục `data` chỉ mở một phiên TutorFlow. Khi tạo, khóa hoặc mở khóa lớp, ứng dụng chuẩn bị tệp tạm và bản sao của các tệp liên quan trước khi thay dữ liệu gốc. Nếu việc ghi bị ngắt, lần mở sau ứng dụng kiểm tra nhật ký để hoàn tác lần ghi dở hoặc giữ kết quả đã lưu xong.
- Nếu thấy cảnh báo khóa lưu, hãy sao lưu toàn bộ thư mục `data`, kể cả các tệp `.tutorflow_*`, `.stage` và `.backup`. Kiểm tra lỗi được báo rồi mở lại ứng dụng. Khi dữ liệu hợp đồng đã thay đổi kể từ lần đọc gần nhất, hãy tải lại danh sách trước khi ghi tiếp.
- Sao lưu trước khi nâng cấp hoặc thay dữ liệu. Dùng bản sao riêng khi chạy phiên bản cũ để tránh mất thông tin khóa hồ sơ, khóa lớp hoặc phiếu đã hủy.

### Dữ liệu từ phiên bản cũ

Ứng dụng xếp lớp có trạng thái cũ **Hoàn thành** hoặc **Đã khóa** vào nhóm **Đã khóa**, kể cả khi dòng dữ liệu chưa có tiền tố. Hợp đồng còn hiệu lực của các lớp này tự chuyển sang **Đã hủy**. Mã hợp đồng, phí và phiếu thu được giữ nguyên. Với lớp đang mở, ứng dụng tự khôi phục cả hợp đồng từng bị hủy riêng (`MANUAL`). Ứng dụng đối chiếu khi đọc và lưu kết quả sau khi kiểm tra thành công toàn bộ dữ liệu hợp đồng.

Nút **Dữ liệu cũ** chỉ hiện trên thanh bên khi còn hồ sơ học sinh, gia sư hoặc hợp đồng riêng đã xóa ở phiên bản trước. Tìm theo mã, tên hoặc số điện thoại, chọn dòng rồi bấm **Khôi phục**. Nếu một lớp thiếu hồ sơ đã xóa, hãy khôi phục hồ sơ trước khi mở khóa lớp. Các lớp đã xóa trước đây hiện ngay trong **Lớp học** với trạng thái **Đã khóa**.

### Định dạng TXT

Mỗi dòng là một bản ghi. Các cột cách nhau bằng `|`, ngày theo dạng `dd/MM/yyyy`. Học phí và ngân sách tính bằng đồng/giờ, phí dịch vụ và số tiền trên phiếu tính bằng đồng.

- `student.txt` có 15 cột cơ bản gồm mã, họ tên, số điện thoại, địa chỉ, giới tính, ngày sinh, khối, môn cần học, lịch rảnh, học lực, giới tính gia sư mong muốn, ngân sách, ghi chú, đã ghép đủ môn và khu vực như `area=Liên Chiểu`. Lịch học sinh có thể ghi nhiều khung cùng thứ. Hồ sơ khóa có thêm `locked=true` sau khu vực. Trường cuối `gradeYear=2026` ghi năm bắt đầu của năm học ứng với khối đang lưu. Dòng cũ thiếu cột khóa được hiểu là chưa khóa. Nếu dòng cũ thiếu khu vực và địa chỉ chỉ ghi tên quận, huyện, ứng dụng dùng tên đó làm khu vực.
- `tutor.txt` có 16 cột gồm mã, họ tên, số điện thoại, địa chỉ, giới tính, ngày sinh, môn dạy, trình độ, số năm kinh nghiệm, mô tả kinh nghiệm, học phí, lịch rảnh, khu vực dạy, quyền nhận lớp (`false` khi đã khóa), số học sinh hiện có và các khối như `grades=6,7,8`.
- `class.txt` có 13 cột cơ bản gồm mã lớp, mã học sinh, mã gia sư, môn, lịch, ngày bắt đầu, trạng thái, học phí, ngày tạo, ngày cập nhật, khối và hai cột lịch sử. Lớp mới để trống hai cột lịch sử. Lớp giữ khối đã thỏa thuận sau khi học sinh lên khối có thêm cột 14 `previousGrade=true`. Ứng dụng vẫn đọc dòng cũ 10–12 cột. Khi chuyển đổi yêu cầu cũ chưa có gia sư, chương trình đối chiếu liên kết và lưu bản gốc vào `data/archive/class_before_two_states*.txt`.
- Ba tệp trên ghi lịch theo các khung ngày-giờ, ví dụ `T2 18:00-20:00,T2 20:30-22:00,T4 17:30-19:00,CN`. Lịch lớp và lịch gia sư vẫn tối đa một khung mỗi thứ; lịch rảnh học sinh có thể có nhiều khung. Lịch cũ chỉ ghi thứ như `T2,T4,T6` vẫn đọc được.
- `contracts.txt` lưu hợp đồng ở dòng `C` và phiếu thu ở dòng `P`. `admin.txt` lưu tên tài khoản, muối và mật khẩu đã băm.
- Khi lưu `class.txt`, cột trạng thái ghi `Đang mở`. Lớp đã khóa có thêm tiền tố `LOCKED|` trước mã lớp, ví dụ `LOCKED|LH097|…`. Ứng dụng vẫn đọc tiền tố cũ `DELETED|` của lớp và đổi sang `LOCKED|` ở lần lưu lớp kế tiếp. Trong tệp hồ sơ và hợp đồng, `DELETED|` vẫn chỉ bản ghi đã xóa ở phiên bản cũ.

**Các cột của hợp đồng và phiếu thu** theo thứ tự sau.

```text
C|mã hợp đồng|loại|mã liên kết|ngày lập|học phí|phí dịch vụ|hiệu lực|ghi chú
P|mã phiếu|mã hợp đồng|ngày thu|số tiền|ghi chú
```

Hợp đồng của lớp đã khóa có hiệu lực bằng `0` và cột thứ 10 là `CLASS`. Hợp đồng của lớp đang mở có hiệu lực bằng `1` và chỉ có 9 cột. Ứng dụng vẫn đọc hợp đồng cũ đã hủy chỉ có 9 cột hoặc có cờ `MANUAL` rồi đồng bộ theo trạng thái của lớp.

Phiếu đã hủy có thêm ba cột `VOID|ngày hủy|lý do` sau ghi chú. Phiếu cũ có 6 cột vẫn được tính vào số đã thu.

Khi mở dữ liệu cũ hợp lệ, ứng dụng đồng bộ mã hợp đồng lớp và cập nhật mã liên kết của từng phiếu thu. Nếu lớp thiếu hợp đồng, ứng dụng lấy lại hợp đồng đã xóa trước đây hoặc tạo hợp đồng mới với phí dịch vụ 0 đồng. Hợp đồng của lớp đang khóa được ghi ở trạng thái **Đã hủy**. Nếu nhiều hợp đồng cùng cần một mã, ứng dụng dừng đồng bộ để kiểm tra.

Mã nguồn được chia thành [thực thể](src/entities), [cấu trúc dữ liệu](src/structures), [dịch vụ nghiệp vụ](src/services), [đọc và ghi dữ liệu](src/repositories), [tiện ích](src/utils) và [giao diện](src/ui). [Bộ kiểm thử backend](tests/backend_test.cpp) kiểm tra ghép lớp, trùng lịch, hợp đồng và khả năng khôi phục khi lưu lỗi.
