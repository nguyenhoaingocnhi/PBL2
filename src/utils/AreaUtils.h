#pragma once

#include "TextUtils.h"
#include "Vector.h"
#include <cmath>
#include <string>

using namespace std;

namespace AreaUtils {
namespace detail {
struct District {
    string name;
    double latitude;
    double longitude;
    string key = TextUtils::normalize(name);
};

// Mỗi quận/huyện cũ dùng một điểm đại diện để ước tính khoảng cách.
// Tọa độ đất liền theo Phần II, Thông tư 31/2015/TT-BTNMT
// https://chinhphu.vn/default.aspx?docid=181101&pageid=27160
// Tọa độ đảo Hoàng Sa theo https://danang.gov.vn/vi/web/dng/w/ubnd-huyen-hoang-sa-i
inline const District districts[] = {
    {"Hải Châu",     16.06944, 108.22167}, // Chợ Hàn
    {"Thanh Khê",    16.06472, 108.20333}, // Công viên 29-3
    {"Liên Chiểu",   16.06417, 108.15194}, // Chơn Tâm, Hòa Khánh Nam
    {"Sơn Trà",      16.07222, 108.24222}, // Phước Trường, Phước Mỹ
    {"Ngũ Hành Sơn", 16.01139, 108.25278}, // Sơn Thủy, Hòa Hải
    {"Cẩm Lệ",       16.01361, 108.19833}, // Bình Thái, Hòa Thọ Đông
    {"Hòa Vang",     15.99472, 108.13694}, // Túy Loan Đông 2, Hòa Phong
    {"Hoàng Sa",     16.53333, 111.60194}  // Đảo Hoàng Sa
};

inline const District* lookup(string value) {
    string key = TextUtils::normalize(value);
    if (key.rfind("quan ", 0) == 0) key.erase(0, 5);
    else if (key.rfind("huyen dao ", 0) == 0) key.erase(0, 10);
    else if (key.rfind("huyen ", 0) == 0) key.erase(0, 6);
    for (auto& district : districts)
        if (key == district.key) return &district;
    return nullptr;
}
}  // namespace detail

inline const Vector<string>& names() {
    static const Vector<string> result = [] {
        Vector<string> list;
        for (auto& district : detail::districts) list.push_back(district.name);
        return list;
    }();
    return result;
}

inline string canonical(string value) {
    auto* district = detail::lookup(value);
    return district ? district->name : string{};
}

// Khoảng cách đường chim bay (Haversine), trả về -1 nếu thiếu khu vực.
inline double distanceKm(string from, string to) {
    auto* a = detail::lookup(from);
    auto* b = detail::lookup(to);
    if (!a || !b) return -1.0;
    constexpr double radians = 3.141592653589793 / 180.0;
    constexpr double earthRadiusKm = 6371.0;
    double x = sin((a->latitude - b->latitude) * radians / 2);
    double y = sin((a->longitude - b->longitude) * radians / 2);
    double h = x * x + cos(a->latitude * radians) * cos(b->latitude * radians) * y * y;
    return 2 * earthRadiusKm * asin(sqrt(h));
}
}  // namespace AreaUtils
