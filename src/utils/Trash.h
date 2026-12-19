#pragma once

#include <string>
#include <string_view>

// Giữ nguyên các trường dữ liệu sau tiền tố để có thể khôi phục bản ghi.
namespace Trash {
inline constexpr char prefix[] = "DELETED|";
inline constexpr char classPrefix[] = "LOCKED|";

inline bool stripMarker(std::string& line, std::string_view marker = prefix) {
    if (line.compare(0, marker.size(), marker) != 0) return false;
    line.erase(0, marker.size());
    return true;
}

// Chỉ class.txt nhận cả hai định dạng. Chỉ bỏ một tiền tố để phát hiện dòng bị ghi lặp.
inline bool stripClassMarker(std::string& line) {
    return stripMarker(line, classPrefix) || stripMarker(line);
}

enum class Kind { Student, Tutor, Class };

// Dòng không có tiền tố khi khóa lớp hoặc xóa hồ sơ. Để trống khi mở khóa hoặc khôi phục.
struct Change {
    Kind kind;
    std::string id;
    std::string row;
};
}  // namespace Trash
