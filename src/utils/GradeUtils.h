#pragma once
#include "TextUtils.h"
#include "Vector.h"
#include <regex>
#include <string>

namespace GradeUtils {
inline bool valid(const std::string& grade) {
    for (int i = 1; i <= 12; ++i) if (grade == std::to_string(i)) return true;
    return false;
}
inline bool validList(const Vector<std::string>& grades) {
    for (const auto& grade : grades) if (!valid(grade)) return false;
    return true;
}
inline std::string fromTitle(const std::string& title) {
    const auto text = TextUtils::normalize(title);
    std::smatch m;
    if (std::regex_search(text, m, std::regex(R"(^([0-9]{1,2})\s*-\s*)"))) return m[1];
    if (std::regex_search(text, m, std::regex(R"(\s+(?:lop|khoi)\s+([0-9]{1,2})$)"))) return m[1];
    return {};
}
}
