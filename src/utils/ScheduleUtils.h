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

// Lịch lớp có tối đa một buổi mỗi ngày.
Vector<Slot> parseSlots(string text);
// Lịch rảnh có thể chứa nhiều khung trong cùng một ngày.
Vector<Slot> parseWindows(string text);
string formatSlot(Slot slot);
Vector<string> parse(string text);
bool valid(string value, bool mayBeEmpty = true);
bool validAvailability(string value, bool mayBeEmpty = true);
bool validLessonDurations(string schedule, string previous = {});
bool includesDate(string schedule, const string& date);

Vector<Slot> commonSlots(string left, string right);
int overlapCount(string left, string right);
bool intersects(string left, string right);
bool isSubset(string requested, string availability);
// Chỉ giữ lịch cũ ghi mỗi thứ nếu cả buổi và giờ rảnh của hai bên đều chưa đổi.
bool isSubset(string requested, const Vector<Slot>& availability, bool allowLegacyDayOnly = false);

// Trả về từng khoảng đủ một buổi, theo thứ tự giờ trong ngày.
Vector<string> freeSlots(const Vector<Slot>& requested, Vector<Slot> busy);

}  // namespace ScheduleUtils
