#pragma once

#include "TextUtils.h"
#include "Vector.h"

#include <regex>
#include <string>

using namespace std;

namespace GradeUtils {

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

} // namespace GradeUtils
