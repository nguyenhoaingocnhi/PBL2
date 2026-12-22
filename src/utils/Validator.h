#pragma once

#include <cctype>
#include <ctime>
#include <string>

using namespace std;

// Các hàm kiểm tra dữ liệu nhập (thuần C++, dùng được cả trong test).
namespace Validator {

inline bool isLeapYear(int y) {
    return (y % 400 == 0) || (y % 4 == 0 && y % 100 != 0);
}

// Ngày dạng dd/MM/yyyy có hợp lệ không (kiểm tra cả số ngày trong tháng, năm nhuận).
inline bool isValidDate(string s) {
    if (s.size() != 10 || s[2] != '/' || s[5] != '/') return false;
    for (size_t i = 0; i < s.size(); ++i) {
        if (i == 2 || i == 5) continue;
        if (!isdigit(static_cast<unsigned char>(s[i]))) return false;
    }
    int d = stoi(s.substr(0, 2));
    int m = stoi(s.substr(3, 2));
    int y = stoi(s.substr(6, 4));
    if (y < 1900 || y > 2100 || m < 1 || m > 12 || d < 1) return false;
    static constexpr int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int maxDay = days[m - 1] + ((m == 2 && isLeapYear(y)) ? 1 : 0);
    return d <= maxDay;
}

// Đưa ngày về số yyyyMMdd để so sánh theo năm, tháng rồi ngày.
inline int dateNumber(string s) {
    if (!isValidDate(s)) return -1;
    return stoi(s.substr(6, 4)) * 10000 + stoi(s.substr(3, 2)) * 100 + stoi(s.substr(0, 2));
}

inline bool validClassDates(const string& createdAt, const string& updatedAt) {
    const int created = dateNumber(createdAt);
    return created > 0 && dateNumber(updatedAt) >= created;
}

inline int localToday() {
    auto now = time(nullptr);
    auto* day = localtime(&now);
    if (!day) return -1;
    return (day->tm_year + 1900) * 10000 + (day->tm_mon + 1) * 100 + day->tm_mday;
}

inline int compareDates(string a, string b) {
    return dateNumber(a) - dateNumber(b);
}

// Bỏ các dấu phân cách trước khi so sánh hai số điện thoại.
inline string phoneDigits(string s) {
    string digits;
    for (char c : s) {
        if (isdigit(static_cast<unsigned char>(c))) digits.push_back(c);
        else if (c != ' ' && c != '.' && c != '-') return {};
    }
    return digits;
}

inline bool isMobilePhone(string s) {
    string digits = phoneDigits(s);
    if (digits.size() != 10 || digits[0] != '0') return false;
    return string("35789").find(digits[1]) != string::npos;
}

// Tệp cũ có cả số điện thoại 9 và 11 chữ số.
inline bool isValidPhone(string s) {
    string digits = phoneDigits(s);
    return digits.size() >= 9 && digits.size() <= 11 && digits[0] == '0';
}

// Số nguyên không âm (học phí, ngân sách...). Rỗng không hợp lệ.
inline bool isNonNegativeNumber(string s) {
    if (s.empty() || s.size() > 12) return false;
    for (char c : s) {
        if (!isdigit(static_cast<unsigned char>(c))) return false;
    }
    return true;
}

}  // namespace Validator
