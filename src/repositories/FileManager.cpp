#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include "FileManager.h"

#include "AreaUtils.h"
#include "ContractService.h"
#include "GradeUtils.h"
#include "ScheduleUtils.h"
#include "Sha256.h"
#include "SubjectUtils.h"
#include "TextUtils.h"
#include "Validator.h"

#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string_view>
#include <utility>

using namespace std;
namespace fs = filesystem;

namespace {

string g_dataDir;
int g_skippedLines = 0;
string g_recoveryError;
string g_storageError;
bool g_loadFailed = false;
// Chỉ các lần nạp danh sách chính mới đặt mốc. Đọc lớp khóa không thay mốc của phiên.
// nullopt là tệp chưa tồn tại khi nạp, khác với tệp tồn tại nhưng rỗng.
map<string, optional<string>> g_loadedFiles;
bool g_protectLoadedFiles = false;

void refuseUnsafeData(string message) {
    // Giữ lỗi đầu tiên để người dùng biết cần sửa ở đâu trước khi lưu lại.
    if (g_storageError.empty()) g_storageError = message;
    ++g_skippedLines;
}

// Bỏ BOM UTF-8 nếu file được lưu bằng Notepad.
void stripBom(string& s) {
    if (s.size() >= 3 && static_cast<unsigned char>(s[0]) == 0xEF &&
        static_cast<unsigned char>(s[1]) == 0xBB && static_cast<unsigned char>(s[2]) == 0xBF) {
        s.erase(0, 3);
    }
}

bool isHex64(string_view s) {
    if (s.size() != 64) return false;
    for (char c : s) {
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    }
    return true;
}

// Cho phép so sánh thời gian cố định để tránh lộ thông tin qua thời gian phản hồi.
bool constantTimeEquals(string_view a, string_view b) {
    if (a.size() != b.size()) return false;
    unsigned char diff = 0;
    for (size_t i = 0; i < a.size(); ++i) diff |= static_cast<unsigned char>(a[i] ^ b[i]);
    return diff == 0;
}

// Chọn thư mục cho cả bộ hồ sơ để tránh ghép dữ liệu từ hai nơi khác nhau.
fs::path dataDirectory() {
    if (!g_dataDir.empty()) return g_dataDir;
    if (fs::is_directory("data")) return "data";
    if (fs::is_directory("../data")) return "../data";
    return "data";
}

// Thứ tự này cũng là thứ tự các cờ tồn tại tệp trong nhật ký.
Vector<string> transactionFiles(bool withContracts) {
    Vector<string> names{"student.txt", "tutor.txt", "class.txt"};
    if (withContracts) names.push_back("contracts.txt");
    return names;
}

// Không đi theo liên kết và không xóa thư mục mang tên một tệp giao dịch.
fs::file_type pathType(const fs::path& path) {
    error_code ec;
    return fs::symlink_status(path, ec).type();
}

// Sổ có thể chưa tồn tại khi nâng cấp từ bản cũ. Giữ dấu vết này khác với tệp rỗng.
bool readLedgerSnapshot(optional<string>& bytes, string& error) {
    bytes.reset();
    const auto path = dataDirectory() / "contracts.txt";
    const auto type = pathType(path);
    if (type == fs::file_type::not_found) return true;
    if (type != fs::file_type::regular) {
        error = "Không thể kiểm tra tệp contracts.txt.";
        return false;
    }
    ifstream input(path, ios::binary);
    if (!input) {
        error = "Không thể đọc contracts.txt.";
        return false;
    }
    auto& text = bytes.emplace();
    char buffer[8192];
    while (input.read(buffer, sizeof buffer) || input.gcount() > 0)
        text.append(buffer, static_cast<size_t>(input.gcount()));
    if (input.bad() || !input.eof()) {
        error = "Lỗi khi đọc contracts.txt.";
        return false;
    }
    return true;
}

void changedOutsideSession(const string& file) {
    if (g_storageError.empty()) {
        g_storageError = "Tệp " + file + " đã thay đổi hoặc không còn đọc được. "
                         "Đã dừng lưu. Hãy kiểm tra dữ liệu rồi đăng nhập lại.";
    }
}

bool sameContents(const fs::path& path, optional<string_view> expected) {
    const auto type = pathType(path);
    if (!expected) return type == fs::file_type::not_found;
    if (type != fs::file_type::regular) return false;
    ifstream input(path, ios::binary);
    if (!input) return false;
    size_t offset = 0;
    char buffer[8192];
    while (input.read(buffer, sizeof buffer) || input.gcount() > 0) {
        const auto count = static_cast<size_t>(input.gcount());
        if (expected->compare(offset, count, buffer, count) != 0) return false;
        offset += count;
    }
    return input.eof() && !input.bad() && offset == expected->size();
}

// Trong khi lưu, các tệp đã thay phải khớp với nội dung mới, các tệp còn lại
// phải khớp với phiên đã nạp. Chỉ cập nhật mốc của phiên khi giao dịch thành công.
struct WriteProgress {
    const Vector<string>& names;
    const Vector<string>& values;
    size_t replaced = 0;
};

bool loadedFilesUnchanged(const WriteProgress* progress = nullptr) {
    if (!g_protectLoadedFiles) return true;
    const auto dir = dataDirectory();
    for (const auto& [file, original] : g_loadedFiles) {
        optional<string_view> expected = original;
        if (progress) {
            for (size_t i = 0; i < progress->replaced; ++i) {
                if (progress->names[i] == file) expected = progress->values[i];
            }
        }
        if (!sameContents(dir / file, expected)) {
            changedOutsideSession(file);
            return false;
        }
    }
    return true;
}

// Thay trực tiếp để không phải xóa tệp gốc nếu đổi tên thất bại.
bool replaceFile(const fs::path& source, const fs::path& target, bool checkSession,
                 const WriteProgress* progress = nullptr) {
    if (checkSession && !loadedFilesUnchanged(progress)) return false;
#ifdef _WIN32
    // Trình đọc trên Windows có thể tạm giữ tệp khi đang quét dữ liệu vừa lưu.
    // Chờ tối đa 150 ms. Trong lúc chờ, cả những tệp khác cũng có thể đã thay đổi.
    for (int attempt = 0; ; ++attempt) {
        if (MoveFileExW(source.c_str(), target.c_str(),
                        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
        const DWORD reason = GetLastError();
        // Khi tệp đích mở không có FILE_SHARE_DELETE, MoveFileExW cũng có thể trả mã 5.
        const bool busy = reason == ERROR_SHARING_VIOLATION || reason == ERROR_LOCK_VIOLATION ||
                          (reason == ERROR_ACCESS_DENIED &&
                           !(GetFileAttributesW(target.c_str()) & FILE_ATTRIBUTE_READONLY));
        if (!busy || attempt >= 6) return false;
        Sleep(25);
        if (checkSession && !loadedFilesUnchanged(progress)) return false;
    }
#else
    error_code ec;
    fs::rename(source, target, ec);
    return !ec;
#endif
}

bool recoveryFailure(string message) {
    g_recoveryError = move(message);
    return false;
}

bool removeTransactionFile(const fs::path& path) {
    const auto type = pathType(path);
    if (type == fs::file_type::not_found) return true;
    error_code ec;
    if (type == fs::file_type::regular && fs::remove(path, ec)) return true;
    return recoveryFailure("Không thể dọn tệp giao dịch " + path.filename().string() + ".");
}

bool readMarker(const fs::path& path, string& value) {
    if (pathType(path) != fs::file_type::regular) return false;
    ifstream input(path, ios::binary);
    if (!getline(input, value) || input.peek() != char_traits<char>::eof() || input.bad()) return false;
    if (!value.empty() && value.back() == '\r') value.pop_back();
    return true;
}

bool validFlags(const string& flags) {
    return ((flags.size() == 5 && flags.substr(0, 2) == "v1") ||
            (flags.size() == 6 && flags.substr(0, 2) == "v2")) &&
           flags.find_first_not_of("01", 2) == string::npos;
}

// Chỉ các tệp được nhật ký hợp lệ liệt kê mới được phép dọn tự động.
bool checkOrphanFiles(const fs::path& dir) {
    for (const auto& name : transactionFiles(true)) {
        for (const auto* suffix : {".stage", ".backup"}) {
            if (pathType(dir / (name + suffix)) != fs::file_type::not_found)
                return recoveryFailure("Tệp " + name + suffix +
                    " không có nhật ký giao dịch. Hãy sao lưu và kiểm tra tệp trước khi mở lại.");
        }
    }
    return true;
}

// Chỉ pending cần hoàn tác. Khi đang chuẩn bị, tệp gốc chưa bị thay.
// Sau khi thay đủ các tệp, đổi tên pending thành committed để xác nhận một lần.
bool recoverDirectory(const fs::path& dir, bool checkOrphans = true,
                      const WriteProgress* progress = nullptr) {
    if (g_loadFailed) return false;
    g_recoveryError.clear();
    const auto preparing = dir / ".tutorflow_preparing";
    const auto pending = dir / ".tutorflow_pending";
    const auto committed = dir / ".tutorflow_committed";
    const bool hasPreparing = pathType(preparing) != fs::file_type::not_found;
    const bool hasPending = pathType(pending) != fs::file_type::not_found;
    const bool hasCommitted = pathType(committed) != fs::file_type::not_found;
    if (!hasPreparing && !hasPending && !hasCommitted)
        return !checkOrphans || checkOrphanFiles(dir);

    const string invalid = "Nhật ký giao dịch không hợp lệ. Hãy sao lưu thư mục data và kiểm tra các tệp .tutorflow_*.";
    if (hasPreparing && (hasPending || hasCommitted)) return recoveryFailure(invalid);

    string flags;
    if (hasCommitted) {
        if (!readMarker(committed, flags)) return recoveryFailure(invalid);
        // Phiên bản cũ ghi thêm tệp committed rồi xóa pending trước.
        if (flags == "committed") {
            if (!hasPending) return checkOrphanFiles(dir) && removeTransactionFile(committed);
        } else if (hasPending) {
            return recoveryFailure(invalid);
        }
    }
    if ((hasPreparing && !readMarker(preparing, flags)) ||
        (hasPending && !readMarker(pending, flags)) || !validFlags(flags))
        return recoveryFailure(invalid);

    const bool rollback = hasPending && !hasCommitted;
    const auto names = transactionFiles(flags[1] == '2');
    // Kiểm tra cả bộ trước khi sao chép hay xóa bất kỳ tệp nào.
    for (size_t i = 0; i < names.size(); ++i) {
        const auto target = pathType(dir / names[i]);
        const auto backup = pathType(dir / (names[i] + ".backup"));
        const auto stage = pathType(dir / (names[i] + ".stage"));
        const bool existed = flags[i + 2] == '1';
        if ((target != fs::file_type::not_found && target != fs::file_type::regular) ||
            (stage != fs::file_type::not_found && stage != fs::file_type::regular) ||
            (backup != fs::file_type::not_found && (backup != fs::file_type::regular || !existed)))
            return recoveryFailure("Tệp giao dịch bất thường của " + names[i] + ". Dữ liệu được giữ nguyên.");
        if (rollback && existed && backup != fs::file_type::regular)
            return recoveryFailure("Thiếu bản sao phục hồi " + names[i] + ".backup. Dừng ghi để tránh mất dữ liệu.");
        if ((hasCommitted || (hasPreparing && existed)) && target != fs::file_type::regular)
            return recoveryFailure("Thiếu " + names[i] + ". Giữ lại các bản sao để kiểm tra.");
    }

    if (rollback) {
        error_code ec;
        // Khi còn trong phiên ghi, chỉ hoàn tác các tệp đã thay thành công. Tệp đang
        // bị giữ có thể vừa được sửa từ bên ngoài. Sau khi bị ngắt, phục hồi cả bộ.
        const size_t count = progress ? progress->replaced : names.size();
        for (size_t i = 0; i < count; ++i) {
            const auto target = dir / names[i];
            // Không đè bản sửa bên ngoài bằng bản sao trước giao dịch.
            if (progress && g_protectLoadedFiles && !sameContents(target, progress->values[i])) {
                changedOutsideSession(names[i]);
                continue;
            }
            if (flags[i + 2] == '1') {
                fs::copy_file(dir / (names[i] + ".backup"), target,
                              fs::copy_options::overwrite_existing, ec);
            } else {
                fs::remove(target, ec);
            }
            if (ec) return recoveryFailure("Không thể phục hồi " + names[i] + ": " + ec.message());
        }
        // Từ đây chỉ còn dọn tệp. Nếu bị ngắt, lần sau không cần đủ bản sao nữa.
        fs::rename(pending, preparing, ec);
        if (ec) return recoveryFailure("Không thể xác nhận đã khôi phục dữ liệu.");
    }

    for (const auto& name : names) {
        if (!removeTransactionFile(dir / (name + ".stage")) ||
            !removeTransactionFile(dir / (name + ".backup"))) return false;
    }
    if (hasCommitted && hasPending && !removeTransactionFile(pending)) return false;
    if (!removeTransactionFile(hasCommitted ? committed : preparing)) return false;
    return !checkOrphans || checkOrphanFiles(dir);
}

// Khi nạp thất bại, các danh sách trong RAM có thể trống hoặc thiếu bản ghi.
// Không cho một lần thử ghi sau đó tự mở khóa và ghi đè dữ liệu vừa khôi phục.
bool recoverForLoad() {
    if (recoverDirectory(dataDirectory())) return true;
    g_loadFailed = true;
    return false;
}

}  // namespace

void FileManager::setDataDirectory(string dir) {
    g_dataDir = dir;
    g_loadedFiles.clear();
    g_protectLoadedFiles = false;
    g_loadFailed = false;
    g_storageError.clear();
    g_skippedLines = 0;
    g_recoveryError.clear();
}

bool FileManager::protectLoadedFiles() {
    if (!g_storageError.empty() || !recoverIfNeeded()) return false;
    for (const auto& file : transactionFiles(false)) {
        if (!g_loadedFiles.count(file)) {
            g_storageError = "Chưa nạp " + file + ". Hãy mở lại ứng dụng trước khi lưu.";
            return false;
        }
    }
    if (!g_protectLoadedFiles) {
        // Đọc lại sổ để hiển thị không được thay đổi mốc dùng để xác nhận lần ghi.
        if (!readLedgerSnapshot(g_loadedFiles["contracts.txt"], g_storageError)) return false;
        g_protectLoadedFiles = true;
    }
    return loadedFilesUnchanged();
}

bool FileManager::readContractFile(string& text, string& error) {
    optional<string> current;
    if (!readLedgerSnapshot(current, error)) return false;
    if (g_protectLoadedFiles && current != g_loadedFiles.at("contracts.txt"))
        changedOutsideSession("contracts.txt");
    text = current ? move(*current) : string{};
    return true;
}

string FileManager::dataPath(string filename) {
    return (dataDirectory() / filename).string();
}

bool FileManager::saveTextFile(string filename, string_view content) {
    if (!g_storageError.empty() || !recoverIfNeeded() || !loadedFilesUnchanged()) return false;
    if (!writeFileAtomically(dataPath(filename), content, true)) return false;
    auto saved = g_loadedFiles.find(filename);
    if (saved != g_loadedFiles.end()) saved->second = string(content);
    return true;
}

int FileManager::skippedLineCount() {
    return g_skippedLines;
}

string FileManager::storageError() {
    return g_storageError;
}

bool FileManager::recoverIfNeeded() {
    return recoverDirectory(dataDirectory());
}

string FileManager::recoveryError() {
    return g_recoveryError;
}

// Chỉ thay tệp gốc sau khi đã ghi xong tệp tạm.
bool FileManager::writeFileAtomically(string path, string_view content, bool checkSession) {
    if (g_loadFailed) return false;
    string tmp = path + ".tmp";
    if (pathType(tmp) != fs::file_type::not_found) return false;
    {
        ofstream out(tmp, ios::binary | ios::trunc);
        if (!out) return false;
        out << content;
        out.close();
        if (!out) {
            removeTransactionFile(tmp);
            return false;
        }
    }
    // Kiểm tra cả thay đổi trong thời gian ghi tệp tạm, giống giao dịch nhiều tệp.
    if (!replaceFile(tmp, path, checkSession)) {
        error_code ec;
        fs::remove(tmp, ec);
        return false;
    }
    return true;
}

Vector<string> FileManager::splitString(string text, char delimiter) {
    if (text.empty()) return {};
    if (delimiter == ',') return TextUtils::splitTrimmed(text, delimiter);

    // Giữ cả cột trống ở cuối dòng để thứ tự cột trong tệp không thay đổi.
    Vector<string> fields;
    size_t start = 0;
    for (size_t i = 0; i <= text.size(); ++i) {
        if (i == text.size() || text[i] == delimiter) {
            fields.push_back(TextUtils::trim(text.substr(start, i - start)));
            start = i + 1;
        }
    }
    return fields;
}

namespace {

Vector<string> readLines(string path, const string& loadedName = {}) {
    Vector<string> lines;
    ifstream in(path, ios::binary);
    error_code ec;
    if (!in && fs::exists(path, ec)) {
        refuseUnsafeData("Không thể đọc file " + path + ". Không lưu để tránh mất dữ liệu.");
        return lines;
    }
    if (ec) {
        refuseUnsafeData("Không thể kiểm tra file " + path + ": " + ec.message());
        return lines;
    }
    string* original = nullptr;
    if (!loadedName.empty() && !g_protectLoadedFiles) {
        auto& bytes = g_loadedFiles[loadedName];
        if (in) original = &bytes.emplace();
        else bytes.reset();
    }
    string line;
    bool first = true;
    while (getline(in, line)) {
        // Ghi nhận cả BOM, CRLF và dòng cuối không có dấu xuống dòng trước khi chuẩn hóa.
        if (original) {
            original->append(line);
            if (!in.eof()) original->push_back('\n');
        }
        if (first) {
            stripBom(line);
            first = false;
        }
        line = TextUtils::trim(line);
        if (!line.empty()) lines.push_back(line);
    }
    if (in.bad()) refuseUnsafeData("Lỗi đọc dữ liệu " + path + ".");
    return lines;
}

// Tiền tố lặp hoặc thiếu dấu phân cách không được coi là mã bản ghi.
bool validStoredId(const string& id) {
    return !id.empty() && id.rfind("DELETED", 0) != 0 && id.rfind("LOCKED", 0) != 0;
}

constexpr size_t MAX_STUDENT_COLUMNS = 17;

// Học sinh và gia sư có chung sáu cột đầu. Mỗi mã chỉ xuất hiện một lần trong tệp.
bool validProfileRow(Vector<string>& fields, size_t requiredColumns, set<string>& seenIds) {
    const size_t maximum = requiredColumns == 14 ? MAX_STUDENT_COLUMNS : requiredColumns + 1;
    if (fields.size() < requiredColumns || fields.size() > maximum || !validStoredId(fields[0])) return false;

    return seenIds.insert(fields[0]).second;
}

PersonInfo readPerson(Vector<string>& fields) {
    PersonInfo person;
    person.personID = fields[0];
    person.fullName = fields[1];
    person.phone = fields[2];
    person.address = fields[3];
    person.gender = fields[4];
    person.dateOfBirth = fields[5];
    return person;
}

bool validBoolean(string& text) {
    return text == "true" || text == "false";
}

bool validCount(string& text, int maximum) {
    if (!Validator::isNonNegativeNumber(text)) return false;

    long long number = TextUtils::toLongLong(text, -1);
    return number >= 0 && number <= maximum;
}

bool validGradeYear(int year) {
    return year >= 1900 && year <= 9999;
}

// Cùng một bộ đọc kiểm tra cả dòng đang dùng và dòng nằm trong thùng rác.
bool readProfile(Vector<string>& fields, Student& student) {
    PersonInfo person = readPerson(fields);
    StudentProfile profile;
    profile.grade = fields[6];
    profile.needSubjects = FileManager::splitString(fields[7], ',');
    profile.availableSchedule = fields[8];
    profile.learningLevel = fields[9];
    profile.preferredTutorGender = fields[10];
    profile.budgetPerHour = fields[11];
    profile.notes = fields[12];
    profile.isMatched = fields[13] == "true";

    // Dữ liệu cũ có thể ghi riêng tên quận ở cột địa chỉ.
    // Chỉ chuyển sang khu vực khi cả cột khớp với một tên quận, huyện.
    bool hasArea = fields.size() >= 15 && fields[14].rfind("area=", 0) == 0;
    string rawArea = hasArea ? fields[14].substr(5) : person.address;
    profile.area = AreaUtils::canonical(rawArea);
    if (!hasArea && !profile.area.empty()) {
        person.address.clear();
    }

    student = Student(person, profile);
    // Dòng cũ có thể có một cột phụ, nhưng hai trường mới phải nằm sau area=.
    if (!hasArea && fields.size() >= 15 &&
        (fields.size() > 15 || fields[14].rfind("locked=", 0) == 0 ||
         fields[14].rfind("gradeYear=", 0) == 0)) {
        return false;
    }
    size_t next = 15;
    if (next < fields.size() && fields[next].rfind("locked=", 0) == 0) {
        if (fields[next] != "locked=true" && fields[next] != "locked=false") return false;
        student.setIsLocked(fields[next] == "locked=true");
        ++next;
    }
    if (next < fields.size()) {
        constexpr string_view prefix = "gradeYear=";
        const auto& field = fields[next];
        if (next + 1 != fields.size() || field.rfind(prefix, 0) != 0) return false;
        const auto digits = field.substr(prefix.size());
        if (digits.size() != 4 || digits.find_first_not_of("0123456789") != string::npos) return false;
        const int year = TextUtils::toInt(digits, 0);
        if (!validGradeYear(year)) return false;
        student.setGradeYear(year);
    }
    return GradeUtils::valid(profile.grade) &&
           Validator::isNonNegativeNumber(profile.budgetPerHour) &&
           ScheduleUtils::validAvailability(profile.availableSchedule) &&
           (!hasArea || rawArea.empty() || !profile.area.empty()) &&
           Validator::isValidDate(person.dateOfBirth) && validBoolean(fields[13]);
}

bool readProfile(Vector<string>& fields, Tutor& tutor) {
    PersonInfo person = readPerson(fields);
    TutorProfile profile;
    profile.subjects = FileManager::splitString(fields[6], ',');
    profile.degrees = fields[7];
    profile.yearsOfExperience = TextUtils::toInt(fields[8], 0);
    profile.experienceDetails = fields[9];
    profile.ratePerHour = fields[10];
    profile.availability = fields[11];
    profile.teachingAreas = FileManager::splitString(fields[12], ',');
    profile.isAvailable = fields[13] == "true";
    profile.currentStudents = TextUtils::toInt(fields[14], 0);

    // Kiểm tra chuỗi gốc vì số không đọc được cũng có giá trị mặc định bằng 0.
    bool valid = validCount(fields[8], 1000) && validCount(fields[14], 1000000) &&
                 Validator::isNonNegativeNumber(profile.ratePerHour) &&
                 ScheduleUtils::valid(profile.availability) &&
                 Validator::isValidDate(person.dateOfBirth) && validBoolean(fields[13]);
    if (fields.size() == 16 && fields[15].rfind("grades=", 0) == 0) {
        profile.teachingGrades = FileManager::splitString(fields[15].substr(7), ',');
        if (!GradeUtils::validList(profile.teachingGrades)) {
            valid = false;
            profile.teachingGrades.clear();
        }
    }
    tutor = Tutor(person, profile);
    return valid;
}

// Đọc lại ở mỗi lần lưu để giữ nguyên các hồ sơ đã xóa và lớp đang khóa.
struct StoredRows {
    Vector<string> archived;
    bool hasRequests = false;
};

template <typename T>
StoredRows readProfiles(string file, size_t columns, Vector<T*>* active, Vector<T>* deleted) {
    StoredRows stored;
    set<string> seenIds;
    auto lines = readLines(FileManager::dataPath(file), active ? file : "");
    for (size_t i = 0; i < lines.size(); ++i) {
        bool removed = Trash::stripMarker(lines[i]);
        auto fields = FileManager::splitString(lines[i], '|');
        if (!validProfileRow(fields, columns, seenIds)) {
            refuseUnsafeData(file + ": dòng " + to_string(i + 1) +
                             " sai số cột, trống ID hoặc trùng ID. Hãy sửa file trước khi lưu.");
            continue;
        }
        T profile;
        if (!readProfile(fields, profile)) {
            refuseUnsafeData(file + ": dòng " + to_string(i + 1) +
                             " có thông tin hồ sơ không hợp lệ.");
            // Vẫn cho xem hồ sơ lỗi như trước, nhưng không cho khôi phục dòng lỗi.
            if (removed) continue;
        }
        if (removed) {
            stored.archived.push_back(lines[i]);
            if (deleted) deleted->push_back(move(profile));
        } else if (active) {
            active->push_back(new T(move(profile)));
        }
    }
    return stored;
}

StoredRows readStudents(Vector<Student*>* active = nullptr, Vector<Student>* deleted = nullptr) {
    return readProfiles("student.txt", 14, active, deleted);
}

StoredRows readTutors(Vector<Tutor*>* active = nullptr, Vector<Tutor>* deleted = nullptr) {
    return readProfiles("tutor.txt", 15, active, deleted);
}

constexpr char LEGACY_REQUEST[] = "Cần gia sư";
constexpr char ARCHIVE_NAME[] = "class_before_two_states";

// Chỉ tách yêu cầu chưa có gia sư khỏi danh sách lớp nếu học sinh vẫn đăng ký đủ môn.
struct Registration {
    string grade;
    Vector<string> subjects;
};
using Registrations = map<string, Registration>;

Registrations readRegistrations() {
    Registrations result;
    for (auto& line : readLines(FileManager::dataPath("student.txt"))) {
        if (Trash::stripMarker(line)) continue;
        auto fields = FileManager::splitString(line, '|');
        if (fields.size() < 14 || fields.size() > MAX_STUDENT_COLUMNS) continue;

        string& studentId = fields[0];
        Registration registration{fields[6], FileManager::splitString(fields[7], ',')};
        if (!result.emplace(studentId, registration).second) {
            refuseUnsafeData("student.txt: trùng mã học sinh " + studentId + ".");
        }
    }
    return result;
}

bool registeredRequest(Registrations& profiles, TutoringClassData& request) {
    auto student = profiles.find(request.studentID);
    if (student == profiles.end()) return false;

    Registration& registration = student->second;
    string titleGrade = GradeUtils::fromTitle(request.subject);
    if (!GradeUtils::valid(registration.grade)) return false;
    if (!request.grade.empty() && request.grade != registration.grade) return false;
    if (!titleGrade.empty() && titleGrade != registration.grade) return false;

    auto subjects = SubjectUtils::parseClassSubjects(request.subject);
    return !subjects.empty() && SubjectUtils::containsAll(registration.subjects, subjects);
}

// Riêng định dạng 11 cột có thêm ngày kết thúc ngay trước trạng thái.
size_t classStatusColumn(size_t fieldCount) {
    return fieldCount == 11 ? 7 : 6;
}

// Chỉ thay cột trạng thái của dòng đã kiểm tra, giữ cả ngày kết thúc ở định dạng 11 cột.
void normalizeLockedRow(string& line, size_t statusColumn) {
    size_t start = 0;
    for (size_t i = 0; i < statusColumn; ++i) start = line.find('|', start) + 1;
    line.replace(start, line.find('|', start) - start, TutoringClass::OPEN);
}

TutoringClassData readClassData(Vector<string>& fields, string& status) {
    size_t statusColumn = classStatusColumn(fields.size());
    TutoringClassData row;
    row.classID = fields[0];
    row.studentID = fields[1];
    row.tutorID = fields[2];
    row.subject = fields[3];
    row.schedule = fields[4];
    row.startDate = fields[5];
    row.status = status;
    row.ratePerHour = fields[statusColumn + 1];
    row.createdAt = fields[statusColumn + 2];
    row.updatedAt = fields[statusColumn + 3];

    if (fields.size() >= 12) {
        row.grade = fields[10];
        row.gradeException = fields[11];
        if (fields.size() >= 13) row.tutorConsent = fields[12];
        if (fields.size() == 14) row.previousGrade = fields[13] == "previousGrade=true";
    } else {
        row.grade = GradeUtils::fromTitle(row.subject);
        if (status != LEGACY_REQUEST) row.gradeException = "legacy";
    }
    return row;
}

bool validClassGrade(TutoringClassData& row) {
    if (!row.grade.empty() && !GradeUtils::valid(row.grade)) return false;
    if (!row.gradeException.empty() && row.gradeException != "confirmed" &&
        row.gradeException != "legacy") return false;

    return row.tutorConsent.empty() || row.tutorConsent == "confirmed";
}

bool validClassData(TutoringClassData& row, size_t columns) {
    if (columns == 14 && (!row.previousGrade || row.status == LEGACY_REQUEST)) return false;
    // Yêu cầu chưa ghép ở phiên bản cũ có thể bỏ trống ngày tạo hoặc cập nhật.
    if (row.status == LEGACY_REQUEST && (row.createdAt.empty() || row.updatedAt.empty())) {
        if (!row.createdAt.empty() && !Validator::isValidDate(row.createdAt)) return false;
        if (!row.updatedAt.empty() && !Validator::isValidDate(row.updatedAt)) return false;
    } else if (!Validator::validClassDates(row.createdAt, row.updatedAt)) {
        return false;
    }
    return Validator::isValidDate(row.startDate) && Validator::isNonNegativeNumber(row.ratePerHour) &&
           ScheduleUtils::valid(row.schedule) && validClassGrade(row);
}

StoredRows readClassRows(Vector<TutoringClass*>* classes = nullptr,
                         Vector<TutoringClass>* locked = nullptr) {
    StoredRows stored;
    Registrations profiles;
    set<string> seenIds;
    auto lines = readLines(FileManager::dataPath("class.txt"), classes ? "class.txt" : "");
    for (size_t i = 0; i < lines.size(); ++i) {
        const bool markedLocked = Trash::stripClassMarker(lines[i]);
        auto fields = FileManager::splitString(lines[i], '|');
        if (fields.size() < 10 || fields.size() > 14 || !validStoredId(fields[0]) ||
            fields[1].empty() || fields[3].empty() || !seenIds.insert(fields[0]).second) {
            refuseUnsafeData("class.txt: dòng " + to_string(i + 1) +
                             " sai số cột, thiếu thông tin hoặc trùng mã lớp.");
            continue;
        }

        const size_t statusColumn = classStatusColumn(fields.size());
        string status = fields[statusColumn];
        const bool legacyLocked = status == "Hoàn thành" || status == "Đã khóa";
        const bool isLocked = markedLocked || legacyLocked;
        if (legacyLocked || status == "Đang học" || status == "Chờ xếp lịch") {
            status = TutoringClass::OPEN;
        }
        bool isRequest = !isLocked && status == LEGACY_REQUEST && fields[2].empty();
        if (!isRequest && (fields[2].empty() || !TutoringClass::validStatus(status))) {
            refuseUnsafeData("class.txt: lớp " + fields[0] + " thiếu gia sư hoặc sai trạng thái.");
            continue;
        }
        TutoringClassData row = readClassData(fields, status);
        if (!validClassData(row, fields.size())) {
            refuseUnsafeData("class.txt: dòng " + to_string(i + 1) +
                             " có ngày, học phí, lịch hoặc thông tin khối không hợp lệ.");
            continue;
        }
        if (isLocked) {
            normalizeLockedRow(lines[i], statusColumn);
            stored.archived.push_back(lines[i]);
            if (locked) locked->push_back(TutoringClass(row));
            continue;
        }

        if (!isRequest) {
            if (classes) classes->push_back(new TutoringClass(row));
            continue;
        }

        if (!stored.hasRequests) profiles = readRegistrations();
        stored.hasRequests = true;
        if (!row.gradeException.empty() || !row.tutorConsent.empty() || !registeredRequest(profiles, row)) {
            refuseUnsafeData("class.txt: yêu cầu " + row.classID +
                             " không khớp hồ sơ học sinh " + row.studentID + ".");
        } else if (ContractService::hasSavedReference("CLASS", row.classID)) {
            refuseUnsafeData("class.txt: kiểm tra hợp đồng của yêu cầu " + row.classID +
                             " trước khi chuyển dữ liệu.");
        }
    }
    return stored;
}

bool archiveRequests(fs::path path) {
    auto dir = path.parent_path() / "archive";
    error_code ec;
    fs::create_directories(dir, ec);
    for (int n = 1; !ec; ++n) {
        auto target = dir / (string(ARCHIVE_NAME) + (n == 1 ? "" : "_" + to_string(n)) + ".txt");
        if (fs::exists(target, ec)) continue;
        if (!ec && fs::copy_file(path, target, fs::copy_options::none, ec)) return true;
        break;
    }
    refuseUnsafeData("Không thể sao lưu class.txt vào thư mục archive. Dữ liệu cũ được giữ nguyên.");
    return false;
}

StoredRows readStoredRows(Trash::Kind kind) {
    switch (kind) {
        case Trash::Kind::Student: return readStudents();
        case Trash::Kind::Tutor: return readTutors();
        case Trash::Kind::Class: return readClassRows();
    }
    return {};
}

// Áp dụng cùng bộ đọc cho dòng sắp ghi và dòng lưu trữ, kể cả khi nâng cấp dữ liệu cũ.
bool validSerializedRow(Trash::Kind kind, const string& id, const string& text) {
    if (text.find_first_of("\r\n") != string::npos) return false;
    auto fields = FileManager::splitString(text, '|');
    if (fields.empty() || fields[0] != id) return false;
    switch (kind) {
        case Trash::Kind::Student: {
            Student student;
            return fields.size() >= 15 && fields.size() <= MAX_STUDENT_COLUMNS &&
                   fields[14].rfind("area=", 0) == 0 && readProfile(fields, student);
        }
        case Trash::Kind::Tutor: {
            Tutor tutor;
            return fields.size() == 16 && fields[15].rfind("grades=", 0) == 0 &&
                   readProfile(fields, tutor);
        }
        case Trash::Kind::Class: {
            if ((fields.size() != 13 && fields.size() != 14) || fields[1].empty() || fields[2].empty() ||
                fields[3].empty() || !TutoringClass::validStatus(fields[6])) return false;
            auto row = readClassData(fields, fields[6]);
            return validClassData(row, fields.size());
        }
    }
    return false;
}

string rowId(const string& row) {
    return TextUtils::trim(row.substr(0, row.find('|')));
}

// Chỉ bỏ dòng lưu trữ khi đối tượng cùng mã đã được đưa lại vào danh sách chính.
template <typename T>
bool serializeRows(Vector<T*>& records, Trash::Kind kind, string& content,
                   const Trash::Change* change = nullptr) {
    auto stored = readStoredRows(kind);
    if (!g_storageError.empty()) return false;
    if (change && change->kind != kind) change = nullptr;

    set<string> ids;
    for (auto* record : records) {
        if (!record) return false;
        string row = record->toString();
        string id = rowId(row);
        if (!validStoredId(id) || !ids.insert(id).second || !validSerializedRow(kind, id, row)) return false;
        content += row + "\n";
    }

    bool restoring = change && change->row.empty();
    if (restoring && !ids.count(change->id)) return false;
    // Đổi dấu DELETED cũ của lớp ngay trong lần lưu, không sửa tệp lúc đọc.
    const auto* marker = kind == Trash::Kind::Class ? Trash::classPrefix : Trash::prefix;
    bool found = false;
    for (auto& row : stored.archived) {
        string id = rowId(row);
        if (restoring && id == change->id) {
            found = true;
            continue;
        }
        if (!ids.insert(id).second) return false;
        content += marker + row + "\n";
    }
    if (restoring && !found) return false;
    if (change && !restoring) {
        if (ids.count(change->id) || !validSerializedRow(kind, change->id, change->row)) return false;
        content += marker + change->row + "\n";
    }
    return !stored.hasRequests || archiveRequests(FileManager::dataPath("class.txt"));
}

void collectRequestIds(fs::path file, Vector<string>& ids) {
    for (auto& line : readLines(file.string())) {
        if (Trash::stripClassMarker(line)) continue;
        if (line.find(LEGACY_REQUEST) == string::npos) continue;

        auto fields = FileManager::splitString(line, '|');
        if (fields.size() >= 10 && fields.size() <= 13 && fields[2].empty() &&
            fields[classStatusColumn(fields.size())] == LEGACY_REQUEST) {
            ids.push_back(fields[0]);
        }
    }
}

}  // namespace

Vector<Student*> FileManager::loadStudents() {
    g_skippedLines = 0;
    if (!recoverForLoad()) return {};
    Vector<Student*> students;
    readStudents(&students);
    return students;
}

Vector<Tutor*> FileManager::loadTutors() {
    if (!recoverForLoad()) return {};
    Vector<Tutor*> tutors;
    readTutors(&tutors);
    return tutors;
}

Vector<TutoringClass*> FileManager::loadClasses() {
    if (!recoverForLoad()) return {};

    Vector<TutoringClass*> classes;
    readClassRows(&classes);
    return classes;
}

Vector<Student> FileManager::deletedStudents() {
    Vector<Student> deleted;
    if (recoverDirectory(dataDirectory(), false)) readStudents(nullptr, &deleted);
    return deleted;
}

Vector<Tutor> FileManager::deletedTutors() {
    Vector<Tutor> deleted;
    if (recoverDirectory(dataDirectory(), false)) readTutors(nullptr, &deleted);
    return deleted;
}

Vector<TutoringClass> FileManager::lockedClasses() {
    Vector<TutoringClass> locked;
    if (recoverDirectory(dataDirectory(), false)) readClassRows(nullptr, &locked);
    return locked;
}

Vector<TutoringClass> FileManager::deletedClasses() {
    return lockedClasses();
}

Vector<string> FileManager::deletedIds(Trash::Kind kind) {
    if (!recoverDirectory(dataDirectory(), false)) return {};
    Vector<string> ids;
    auto stored = readStoredRows(kind);
    for (auto& row : stored.archived) ids.push_back(rowId(row));
    return ids;
}

Vector<string> FileManager::legacyRequestIds() {
    Vector<string> ids;
    collectRequestIds(dataPath("class.txt"), ids);

    error_code ec;
    fs::path dir = dataPath("archive");
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        auto& file = it->path();
        if (file.filename().string().rfind(ARCHIVE_NAME, 0) == 0 &&
            file.extension() == ".txt" && it->is_regular_file(ec)) {
            collectRequestIds(file, ids);
        }
    }
    return ids;
}

void FileManager::saveStudents(Vector<Student*>& students) {
    if (!g_storageError.empty() || !recoverIfNeeded()) return;
    string content;
    if (serializeRows(students, Trash::Kind::Student, content)) {
        saveTextFile("student.txt", content);
    }
}

void FileManager::saveTutors(Vector<Tutor*>& tutors) {
    if (!g_storageError.empty() || !recoverIfNeeded()) return;
    string content;
    if (serializeRows(tutors, Trash::Kind::Tutor, content)) {
        saveTextFile("tutor.txt", content);
    }
}

void FileManager::saveClasses(Vector<TutoringClass*>& classes) {
    if (!g_storageError.empty() || !recoverIfNeeded()) return;
    string content;
    if (serializeRows(classes, Trash::Kind::Class, content)) {
        saveTextFile("class.txt", content);
    }
}

bool FileManager::saveAll(Vector<Student*>& students, Vector<Tutor*>& tutors,
                          Vector<TutoringClass*>& classes, const Trash::Change* change,
                          const optional<string>& contracts) {
    fs::path dir = dataDirectory();
    error_code ec;
    if (!g_storageError.empty() || !recoverIfNeeded() || !loadedFilesUnchanged() ||
        !fs::is_directory(dir, ec)) return false;
    if (change) {
        if (!validStoredId(change->id)) return false;
        if (!change->row.empty() &&
            (change->kind == Trash::Kind::Student || change->kind == Trash::Kind::Tutor)) {
            for (auto* lesson : classes) {
                if (!lesson) return false;
                if (change->kind == Trash::Kind::Student && lesson->getStudentID() == change->id) return false;
                if (change->kind == Trash::Kind::Tutor && lesson->getTutorID() == change->id) return false;
            }
            Vector<TutoringClass> locked;
            readClassRows(nullptr, &locked);
            if (!g_storageError.empty()) return false;
            for (auto& lesson : locked) {
                if (change->kind == Trash::Kind::Student && lesson.getStudentID() == change->id) return false;
                if (change->kind == Trash::Kind::Tutor && lesson.getTutorID() == change->id) return false;
            }
        }
    }

    const bool withContracts = contracts.has_value();
    if (withContracts && change && change->kind != Trash::Kind::Class) return false;
    const auto names = transactionFiles(withContracts);
    Vector<fs::path> paths(names.size()), stage(names.size()), backup(names.size());
    fs::path preparing = dir / ".tutorflow_preparing";
    fs::path pending = dir / ".tutorflow_pending";
    fs::path committed = dir / ".tutorflow_committed";
    // v1 có ba cờ cho hai hồ sơ và lớp. v2 có thêm cờ thứ tư cho hợp đồng.
    string flags = withContracts ? "v2" : "v1";
    if (withContracts && pathType(dir / "contracts.txt.tmp") != fs::file_type::not_found) return false;
    for (size_t i = 0; i < paths.size(); ++i) {
        paths[i] = dir / names[i];
        stage[i] = dir / (names[i] + ".stage");
        backup[i] = dir / (names[i] + ".backup");
        const auto type = pathType(paths[i]);
        if (type != fs::file_type::not_found && type != fs::file_type::regular) return false;
        flags += type == fs::file_type::regular ? '1' : '0';
    }

    Vector<string> values(names.size());
    if (!serializeRows(students, Trash::Kind::Student, values[0], change) ||
        !serializeRows(tutors, Trash::Kind::Tutor, values[1], change) ||
        !serializeRows(classes, Trash::Kind::Class, values[2], change)) return false;
    if (withContracts) values[3] = *contracts;

    // Đánh dấu trước khi ghi stage. Chỉ sau khi chuẩn bị đủ bản sao mới
    // được đổi trạng thái sang pending và bắt đầu thay các tệp gốc.
    {
        ofstream marker(preparing, ios::binary | ios::trunc);
        if (!marker) return false;
        marker << flags << "\n";
        marker.close();
        if (!marker) {
            removeTransactionFile(preparing);
            return false;
        }
    }

    // Chuẩn bị dữ liệu mới và bản sao lưu trước khi thay các tệp gốc.
    for (size_t i = 0; i < paths.size(); ++i) {
        ofstream output(stage[i], ios::binary | ios::trunc);
        if (!output) {
            recoverIfNeeded();
            return false;
        }
        output.write(values[i].data(), static_cast<streamsize>(values[i].size()));
        // Đóng trước khi dọn tệp tạm, kể cả khi ghi lỗi trên Windows.
        output.close();
        if (!output) {
            recoverIfNeeded();
            return false;
        }
    }
    for (size_t i = 0; i < paths.size(); ++i) {
        if (flags[i + 2] != '1') continue;
        ec.clear();
        fs::copy_file(paths[i], backup[i], fs::copy_options::none, ec);
        if (ec) {
            recoverIfNeeded();
            return false;
        }
    }

    // Tệp có thể thay đổi trong lúc chuẩn bị bản sao. Tại đây chưa thay bất kỳ tệp gốc nào.
    if (!loadedFilesUnchanged()) {
        recoverIfNeeded();
        return false;
    }
    // Sau khi ghi xong pending, nếu thay tệp thất bại phải phục hồi cả bộ dữ liệu.
    fs::rename(preparing, pending, ec);
    if (ec) {
        recoverIfNeeded();
        return false;
    }
    WriteProgress progress{names, values};
    for (size_t i = 0; i < paths.size(); ++i) {
        if (!replaceFile(stage[i], paths[i], true, &progress)) {
            recoverDirectory(dir, true, &progress);
            return false;
        }
        ++progress.replaced;
    }

    if (!loadedFilesUnchanged(&progress)) {
        recoverDirectory(dir, true, &progress);
        return false;
    }
    fs::rename(pending, committed, ec);
    if (ec) {
        recoverDirectory(dir, true, &progress);
        return false;
    }

    // Chỉ tiến mốc sau khi cả giao dịch đã hoàn tất, kể cả khi chưa dọn được tệp tạm.
    for (size_t i = 0; i < names.size(); ++i) {
        auto saved = g_loadedFiles.find(names[i]);
        if (saved != g_loadedFiles.end()) saved->second = move(values[i]);
    }
    recoverIfNeeded();
    return true;
}

// admin.txt lưu tên đăng nhập, muối và giá trị băm, phân cách bằng dấu '|'.
bool FileManager::validateAdminLogin(string username, string password) {
    string path = dataPath("admin.txt");
    Vector<string> lines = readLines(path);
    if (lines.size() != 1 || username.empty() || password.empty()) return false;

    auto parts = splitString(lines[0], '|');
    if (parts.size() < 2 || parts[0] != username || parts[1].empty()) return false;
    if (parts.size() == 3) {
        return isHex64(parts[2]) &&
               constantTimeEquals(Sha256::hashPassword(parts[1], password), parts[2]);
    }

    // Chỉ dòng có đúng hai cột mới là định dạng mật khẩu cũ.
    if (parts.size() != 2 || !constantTimeEquals(parts[1], password)) return false;
    string salt = Sha256::generateSalt();
    string hash = Sha256::hashPassword(salt, password);
    return writeFileAtomically(path, username + "|" + salt + "|" + hash + "\n");
}

bool FileManager::changeAdminPassword(string username, string oldPassword, string newPassword) {
    if (TextUtils::trim(newPassword).size() < 6 || newPassword == oldPassword ||
        newPassword.find_first_of("|\r\n") != string::npos) return false;
    if (!validateAdminLogin(username, oldPassword)) return false;

    string salt = Sha256::generateSalt();
    string hash = Sha256::hashPassword(salt, newPassword);
    return writeFileAtomically(dataPath("admin.txt"), username + "|" + salt + "|" + hash + "\n");
}
