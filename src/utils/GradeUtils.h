#pragma once

#include "TextUtils.h"
#include "Vector.h"

#include <regex>
#include <string>

using namespace std;

namespace GradeUtils {

// Năm học được định danh bằng năm bắt đầu, từ ngày 01/09 đến hết ngày 31/08.
inline int schoolYear(int year, int month) {
    return month >= 9 ? year : year - 1;
}

inline bool valid(string grade) {
    for (int i = 1; i <= 12; ++i) {
        if (grade == to_string(i)) {
            return true;
        }
    }
    return false;
}

inline bool validList(const Vector<string>& grades) {
    for (auto& grade : grades) {
        if (!valid(grade)) {
            return false;
        }
    }
    return true;
}

inline string fromTitle(string title) {
    // Khối có thể nằm ở đầu hoặc cuối tên lớp trong các tệp cũ.
    auto text = TextUtils::normalize(title);
    smatch match;
    if (regex_search(text, match, regex(R"(^([0-9]{1,2})\s*-\s*)"))) {
        return match[1];
    }
    if (regex_search(text, match, regex(R"(\s+(?:lop|khoi)\s+([0-9]{1,2})$)"))) {
        return match[1];
    }
    return {};
}

// Giữ nguyên dấu và thứ tự các môn, kể cả tên lớp cũ như "Tiếng Anh lớp 1".
inline string withGrade(string title, const string& grade) {
    title = TextUtils::trim(title);
    const auto old = fromTitle(title);
    if (old.empty()) return grade + " - " + title;
    static const regex prefix(R"(^[0-9]{1,2}\s*-)");
    const auto position = regex_search(title, prefix) ? 0 : title.rfind(old);
    if (position != string::npos) title.replace(position, old.size(), grade);
    return title;
}

} // namespace GradeUtils
