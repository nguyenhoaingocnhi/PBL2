#pragma once

#include "Vector.h"
#include <string>

using namespace std;

namespace ScheduleUtils {

inline constexpr int kMinLessonMinutes = 60;

// Giờ tính bằng phút từ đầu ngày. Hai buổi liền nhau được phép chung mốc kết thúc và bắt đầu.
// Ngày không có giờ cụ thể nghĩa là rảnh cả ngày trong hồ sơ, bận cả ngày trong lịch lớp.
struct Slot {
    string day;  // t2..t7, cn
    int start = 0;
    int end = 23 * 60 + 59;
    bool hasTime = false;
};

string canonical(string day);
bool validDay(string day);
bool contains(const Vector<string>& days, string day);

// Mỗi ngày có tối đa một buổi, ví dụ "T2 18:00-20:00,T4,CN 08:30-10:00".
// Trả về danh sách rỗng nếu lịch trống hoặc sai định dạng.
Vector<Slot> parseSlots(string text);
// Kết quả tìm kiếm có thể chứa nhiều khoảng trống trong cùng một ngày.
// Khi lưu lịch của một lớp vẫn phải dùng parseSlots.
Vector<Slot> parseWindows(string text);
string formatSlot(Slot slot);
Vector<string> parse(string text);
bool valid(string value, bool mayBeEmpty = true);
bool validLessonDurations(string schedule, string previous = {});

Vector<Slot> commonSlots(string left, string right);
int overlapCount(string left, string right);
bool intersects(string left, string right);
bool isSubset(string requested, string availability);
// Chỉ giữ lịch cũ ghi mỗi thứ nếu cả buổi và giờ rảnh của hai bên đều chưa đổi.
bool isSubset(string requested, const Vector<Slot>& availability, bool allowLegacyDayOnly = false);

// Trả về từng khoảng đủ một buổi, theo thứ tự giờ trong ngày.
Vector<string> freeSlots(const Vector<Slot>& requested, Vector<Slot> busy);

}  // namespace ScheduleUtils
