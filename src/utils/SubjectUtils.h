#pragma once

#include "TextUtils.h"
#include "Vector.h"

#include <regex>
#include <string>

using namespace std;

namespace SubjectUtils {

// Dùng tên chuẩn để so sánh môn, giữ nguyên tên gốc trong hồ sơ.
inline string canonical(string value) {
    value = TextUtils::normalize(TextUtils::trim(value));
    if (value == "toan hoc") return "toan";
    if (value == "vat ly" || value == "vat li" || value == "li") return "ly";
    if (value == "hoa hoc") return "hoa";
    if (value == "ngu van") return "van";
    if (value == "tieng anh" || value == "anh van") return "anh";
    if (value == "sinh hoc") return "sinh";
    if (value == "lich su") return "su";
    if (value == "dia ly" || value == "dia li") return "dia";
    return value;
}

inline bool fitsGrade(string subject, int grade) {
    if (grade < 1 || grade > 12) return false;
    string key = canonical(subject);
    if (key.empty()) return false;
    if (key == "tieng viet") return grade <= 5;
    if (key == "van" || key == "ly" || key == "hoa" || key == "sinh" ||
        key == "khoa hoc tu nhien" || key == "giao duc cong dan") return grade >= 6;
    if (key == "tin hoc" || key == "cong nghe") return grade >= 3;
    if (key == "su" || key == "dia") return grade >= 4;
    return true;
}

inline bool allFitGrade(const Vector<string>& subjects, const string& grade) {
    const int level = TextUtils::toInt(grade);
    for (const auto& subject : subjects) {
        if (!fitsGrade(subject, level)) return false;
    }
    return true;
}

inline bool equals(string a, string b) {
    string key = canonical(a);
    return !key.empty() && key == canonical(b);
}

inline bool contains(const Vector<string>& subjects, string requested) {
    string key = canonical(requested);
    if (key.empty()) {
        return false;
    }
    for (auto& subject : subjects) {
        if (canonical(subject) == key) {
            return true;
        }
    }
    return false;
}

inline bool containsAll(const Vector<string>& subjects, const Vector<string>& required) {
    for (auto& subject : required) {
        if (!contains(subjects, subject)) {
            return false;
        }
    }
    return true;
}

inline size_t minimumAvailabilityWindows(const Vector<string>& subjects) {
    Vector<string> unique;
    for (const auto& subject : subjects) {
        const auto key = canonical(subject);
        if (!key.empty() && !contains(unique, key)) unique.push_back(key);
    }
    return unique.size() * 2;
}

inline Vector<string> parseClassSubjects(string title) {
    string text = TextUtils::normalize(title);
    // Tên lớp cũ có thể ghi "10 - Toán, Lý" hoặc "Toán lớp 10".
    text = regex_replace(text, regex(R"(^[0-9]{1,2}\s*-\s*)"), "");
    text = regex_replace(text, regex(R"(\s+(lop|khoi)\s+[0-9]{1,2}$)"), "");
    Vector<string> subjects;
    for (auto& part : TextUtils::splitTrimmed(text, ',')) {
        string subject = canonical(part);
        if (!subject.empty() && !contains(subjects, subject)) {
            subjects.push_back(subject);
        }
    }
    return subjects;
}

}  // namespace SubjectUtils
