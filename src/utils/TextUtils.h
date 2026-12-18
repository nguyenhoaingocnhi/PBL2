#pragma once

#include "Vector.h"

#include <string>
#include <string_view>

using namespace std;

// Các hàm xử lý chuỗi dùng chung (không phụ thuộc Qt).
namespace TextUtils {

// Xóa khoảng trắng đầu/cuối.
string trim(string_view s);

// Chuẩn hóa để so sánh: chữ thường, bỏ dấu tiếng Việt, gộp khoảng trắng.
// Ví dụ: "  Hải  Châu " -> "hai chau", "ĐÀ NẴNG" -> "da nang".
string normalize(string_view s);

// Tách chuỗi theo ký tự phân cách; mỗi phần tử được trim, bỏ phần tử rỗng.
Vector<string> splitTrimmed(string_view text, char delimiter);

// Tách rồi normalize từng phần tử (dùng cho môn học, khu vực, lịch).
Vector<string> splitNormalized(string_view text, char delimiter);

// Làm sạch một trường trước khi ghi vào file TXT:
// ký tự '|' và xuống dòng sẽ phá vỡ định dạng nên bị thay thế.
string cleanField(string value);

// Một cột có thể chứa nhiều môn, khối hoặc khu vực, cách nhau bằng dấu phẩy.
string joinList(const Vector<string>& items);

// Chuyển chuỗi sang số, trả về giá trị mặc định nếu lỗi (không ném exception).
long long toLongLong(string s, long long defaultValue = 0);
int toInt(string s, int defaultValue = 0);

}  // namespace TextUtils
