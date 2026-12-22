#include "ScheduleUtils.h"

#include "Algorithms.h"
#include "TextUtils.h"
#include "Validator.h"
#include <algorithm>
#include <cctype>

using namespace std;

namespace ScheduleUtils {
namespace {
int parseClock(string clock) {
    if (clock.size() != 5 || clock[2] != ':') {
        return -1;
    }
    for (int i : {0, 1, 3, 4}) {
        if (clock[i] < '0' || clock[i] > '9') {
            return -1;
        }
    }
    int hour = (clock[0] - '0') * 10 + (clock[1] - '0');
    int minute = (clock[3] - '0') * 10 + (clock[4] - '0');
    return hour < 24 && minute < 60 ? hour * 60 + minute : -1;
}

string formatClock(int minutes) {
    auto twoDigits = [](int value) { return (value < 10 ? "0" : "") + to_string(value); };
    return twoDigits(minutes / 60) + ":" + twoDigits(minutes % 60);
}

const Slot* findDay(const Vector<Slot>& entries, string day) {
    for (auto& entry : entries) {
        if (entry.day == day) {
            return &entry;
        }
    }
    return nullptr;
}
} // namespace

string canonical(string day) {
    string s = TextUtils::normalize(day);
    return s == "chu nhat" || s == "t8" ? "cn" : s;
}

bool validDay(string day) {
    string s = canonical(day);
    return s == "cn" || (s.size() == 2 && s[0] == 't' && s[1] >= '2' && s[1] <= '7');
}

bool contains(const Vector<string>& days, string day) {
    string key = canonical(day);
    for (auto& entry : days) {
        if (entry == key) {
            return true;
        }
    }
    return false;
}

static Vector<Slot> parseEntries(string text, bool onePerDay) {
    Vector<Slot> result;
    auto parts = TextUtils::splitTrimmed(text, ',');
    // Đếm dấu phẩy để phát hiện cả mục rỗng bị bỏ qua khi tách lịch.
    if (parts.size() != 1 + static_cast<size_t>(count(text.begin(), text.end(), ','))) {
        return {};
    }
    for (auto& part : parts) {
        Slot entry;
        if (part.find(':') == string::npos) {
            entry.day = canonical(part);
        } else {
            size_t sep = part.find_last_of(" \t");
            if (sep == string::npos) {
                return {};
            }
            entry.day = canonical(part.substr(0, sep));
            string range = part.substr(sep + 1);
            if (range.size() != 11 || range[5] != '-') {
                return {};
            }
            entry.start = parseClock(range.substr(0, 5));
            entry.end = parseClock(range.substr(6));
            if (entry.start < 0 || entry.start >= entry.end) {
                return {};
            }
            entry.hasTime = true;
        }
        if (!validDay(entry.day) || (onePerDay && findDay(result, entry.day))) {
            return {};
        }
        result.push_back(entry);
    }
    return result;
}

Vector<Slot> parseSlots(string text) {
    return parseEntries(text, true);
}

Vector<Slot> parseWindows(string text) {
    return parseEntries(text, false);
}

string formatSlot(Slot slot) {
    for (char& ch : slot.day) {
        ch = static_cast<char>(toupper(static_cast<unsigned char>(ch)));
    }
    if (!slot.hasTime) {
        return slot.day;
    }
    return slot.day + " " + formatClock(slot.start) + "-" + formatClock(slot.end);
}

Vector<string> parse(string text) {
    Vector<string> days;
    for (auto& entry : parseSlots(text)) {
        days.push_back(entry.day);
    }
    return days;
}

bool valid(string value, bool mayBeEmpty) {
    return TextUtils::trim(value).empty() ? mayBeEmpty : !parseSlots(value).empty();
}

bool includesDate(string schedule, const string& date) {
    if (!Validator::isValidDate(date)) return false;
    const int year = stoi(date.substr(6, 4));
    const int month = stoi(date.substr(3, 2));
    const int day = stoi(date.substr(0, 2));
    // 01/01/0001 là thứ Hai. Đếm ngày lịch, không phụ thuộc múi giờ hay giới hạn time_t.
    constexpr int daysBeforeMonth[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
    const int years = year - 1;
    const int days = 365 * years + years / 4 - years / 100 + years / 400 +
                     daysBeforeMonth[month - 1] + (month > 2 && Validator::isLeapYear(year)) + day - 1;
    const int weekday = days % 7;
    return contains(parse(schedule), weekday == 6 ? "cn" : "t" + to_string(weekday + 2));
}

bool validAvailability(string value, bool mayBeEmpty) {
    if (TextUtils::trim(value).empty()) return mayBeEmpty;
    auto windows = parseWindows(value);
    if (windows.empty()) return false;
    for (size_t i = 0; i < windows.size(); ++i) {
        for (size_t j = i + 1; j < windows.size(); ++j) {
            if (windows[i].day == windows[j].day &&
                windows[i].start < windows[j].end && windows[j].start < windows[i].end) {
                return false;
            }
        }
    }
    return true;
}

bool validLessonDurations(string schedule, string previous) {
    auto lessons = parseSlots(schedule);
    if (lessons.empty()) return TextUtils::trim(schedule).empty();
    auto saved = parseSlots(previous);
    for (const auto& lesson : lessons) {
        if (!lesson.hasTime || lesson.end - lesson.start >= kMinLessonMinutes) continue;
        // Chỉ giữ buổi ngắn đã lưu nếu cả thứ và hai mốc giờ đều không đổi.
        auto* original = findDay(saved, lesson.day);
        if (!original || !original->hasTime || original->start != lesson.start ||
            original->end != lesson.end) return false;
    }
    return true;
}

Vector<Slot> commonSlots(string left, string right) {
    Vector<Slot> result;
    auto rightSlots = parseWindows(right);
    for (auto& first : parseWindows(left)) {
        for (auto& second : rightSlots) {
            if (first.day != second.day) continue;
            int start = max(first.start, second.start);
            int end = min(first.end, second.end);
            if (start < end) {
                result.push_back({first.day, start, end, first.hasTime || second.hasTime});
            }
        }
    }
    return result;
}

int overlapCount(string left, string right) {
    return static_cast<int>(commonSlots(left, right).size());
}

bool intersects(string left, string right) {
    return overlapCount(left, right) > 0;
}

bool isSubset(string requested, string availability) {
    return isSubset(requested, parseWindows(availability));
}

bool isSubset(string requested, const Vector<Slot>& availability, bool allowLegacyDayOnly) {
    auto required = parseSlots(requested);
    if (required.empty()) {
        return false;
    }
    for (auto& entry : required) {
        // Có thể có nhiều khoảng rảnh cùng ngày. Cả buổi phải nằm trong một khoảng.
        bool fits = false;
        for (const auto& window : availability) {
            if (entry.day != window.day) continue;
            if (entry.hasTime ? (entry.start >= window.start && entry.end <= window.end)
                              : (!window.hasTime || allowLegacyDayOnly)) {
                fits = true;
                break;
            }
        }
        if (!fits) return false;
    }
    return true;
}

Vector<string> freeSlots(const Vector<Slot>& requested, Vector<Slot> busy) {
    mergeSort(busy, [](Slot& a, Slot& b) { return a.start < b.start; });
    Vector<string> result;
    for (auto& window : requested) {
        // Xét lần lượt các khoảng trống trước, giữa và sau các buổi đã xếp.
        int cursor = window.start;
        auto addGap = [&](int end) {
            if (end - cursor < kMinLessonMinutes) return;
            bool timed = window.hasTime || cursor != window.start || end != window.end;
            result.push_back(formatSlot({window.day, cursor, end, timed}));
        };
        for (auto& booking : busy) {
            if (booking.start >= window.end || cursor >= window.end) {
                break;
            }
            if (booking.day != window.day || booking.end <= cursor) {
                continue;
            }
            addGap(booking.start);
            cursor = booking.end;
        }
        addGap(window.end);
    }
    return result;
}
} // namespace ScheduleUtils
