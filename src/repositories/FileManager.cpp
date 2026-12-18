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

#include <array>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string_view>

using namespace std;
namespace fs = filesystem;

namespace {

string g_dataDir;
int g_skippedLines = 0;
string g_recoveryError;
string g_storageError;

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

// Nếu chỉ có tệp pending, lần lưu trước bị gián đoạn và cần khôi phục dữ liệu cũ.
// Nếu đã có committed, cả ba tệp đã được thay thành công.
bool recoverDirectory(fs::path dir) {
    fs::path pending = dir / ".tutorflow_pending";
    fs::path committed = dir / ".tutorflow_committed";
    error_code ec;
    if (!fs::exists(pending)) {
        if (fs::exists(committed)) fs::remove(committed, ec);
        return true;
    }

    ifstream input(pending, ios::binary);
    string flags;
    getline(input, flags);
    input.close();
    if (!flags.empty() && flags.back() == '\r') flags.pop_back();
    if (flags.size() != 5 || flags.substr(0, 2) != "v1" ||
        flags.find_first_not_of("01", 2) != string::npos) {
        g_recoveryError = "Nhật ký giao dịch không hợp lệ. Hãy sao lưu thư mục data và kiểm tra .tutorflow_pending.";
        return false;
    }

    array<string, 3> names = {"student.txt", "tutor.txt", "class.txt"};
    if (!fs::exists(committed)) {
        // Kiểm tra đủ bản sao trước khi thay bất kỳ tệp nào.
        for (size_t i = 0; i < names.size(); ++i) {
            if (flags[i + 2] == '1' && !fs::is_regular_file(dir / (names[i] + ".backup"))) {
                g_recoveryError = "Thiếu bản sao phục hồi " + names[i] + ".backup. Dừng ghi để tránh mất dữ liệu.";
                return false;
            }
        }
        for (size_t i = 0; i < names.size(); ++i) {
            fs::path target = dir / names[i];
            if (flags[i + 2] == '1') {
                fs::copy_file(dir / (names[i] + ".backup"), target,
                              fs::copy_options::overwrite_existing, ec);
            } else {
                fs::remove(target, ec);
            }
            if (ec) {
                g_recoveryError = "Không thể phục hồi " + names[i] + ": " + ec.message();
                return false;
            }
        }
    }

    // Xóa pending trước committed để tránh phục hồi nhầm bản cũ vào lần chạy sau.
    for (auto& name : names) {
        fs::remove(dir / (name + ".stage"), ec);
        fs::remove(dir / (name + ".backup"), ec);
    }
    fs::remove(pending, ec);
    if (!ec) fs::remove(committed, ec);
    g_recoveryError.clear();
    return !ec;
}

}  // namespace

void FileManager::setDataDirectory(string dir) {
    g_dataDir = dir;
    g_storageError.clear();
    g_skippedLines = 0;
    g_recoveryError.clear();
}

string FileManager::dataPath(string filename) {
    return (dataDirectory() / filename).string();
}

bool FileManager::saveTextFile(string filename, string_view content) {
    if (!g_storageError.empty() || !recoverIfNeeded()) return false;
    return writeFileAtomically(dataPath(filename), content);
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
bool FileManager::writeFileAtomically(string path, string_view content) {
    string tmp = path + ".tmp";
    {
        ofstream out(tmp, ios::binary | ios::trunc);
        if (!out) return false;
        out << content;
        out.flush();
        if (!out) return false;
    }
    // Trên Windows dùng MoveFileExW để thay tệp đích đã tồn tại.
#ifdef _WIN32
    bool replaced = MoveFileExW(fs::path(tmp).c_str(), fs::path(path).c_str(),
                               MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!replaced) {
        error_code ec;
        fs::remove(tmp, ec);
        return false;
    }
#else
    error_code ec;
    fs::rename(tmp, path, ec);
    if (ec) {
        fs::remove(tmp, ec);
        return false;
    }
#endif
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

Vector<string> readLines(string path) {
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
    string line;
    bool first = true;
    while (getline(in, line)) {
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

// Học sinh và gia sư có chung sáu cột đầu. Mỗi mã chỉ xuất hiện một lần trong tệp.
bool validProfileRow(Vector<string>& fields, size_t requiredColumns, set<string>& seenIds) {
    bool validSize = fields.size() == requiredColumns || fields.size() == requiredColumns + 1;
    if (!validSize || fields[0].empty()) return false;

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

// Mỗi đối tượng tự chuyển thông tin của mình thành một dòng trong tệp.
template <typename T>
string serializeRows(Vector<T*>& records) {
    string content;
    for (auto* record : records) {
        content += record->toString() + "\n";
    }
    return content;
}

}  // namespace

Vector<Student*> FileManager::loadStudents() {
    g_skippedLines = 0;
    if (!recoverIfNeeded()) return {};

    Vector<Student*> students;
    set<string> seenIds;
    auto lines = readLines(dataPath("student.txt"));
    for (size_t i = 0; i < lines.size(); ++i) {
        auto fields = splitString(lines[i], '|');
        if (!validProfileRow(fields, 14, seenIds)) {
            refuseUnsafeData("student.txt: dòng " + to_string(i + 1) +
                             " sai số cột, trống ID hoặc trùng ID. Hãy sửa file trước khi lưu.");
            continue;
        }

        PersonInfo person = readPerson(fields);
        StudentProfile profile;
        profile.grade = fields[6];
        profile.needSubjects = splitString(fields[7], ',');
        profile.availableSchedule = fields[8];
        profile.learningLevel = fields[9];
        profile.preferredTutorGender = fields[10];
        profile.budgetPerHour = fields[11];
        profile.notes = fields[12];
        profile.isMatched = fields[13] == "true";

        // Dữ liệu cũ có thể ghi riêng tên quận ở cột địa chỉ.
        // Chỉ chuyển sang khu vực khi cả cột khớp với một tên quận, huyện.
        bool hasArea = fields.size() == 15 && fields[14].rfind("area=", 0) == 0;
        string rawArea = hasArea ? fields[14].substr(5) : person.address;
        profile.area = AreaUtils::canonical(rawArea);
        if (!hasArea && !profile.area.empty()) {
            person.address.clear();
        }

        if (!Validator::isNonNegativeNumber(profile.budgetPerHour) ||
            !ScheduleUtils::valid(profile.availableSchedule) ||
            (hasArea && !rawArea.empty() && profile.area.empty()) ||
            !Validator::isValidDate(person.dateOfBirth) || !validBoolean(fields[13])) {
            refuseUnsafeData("student.txt: dòng " + to_string(i + 1) +
                             " có khu vực, lịch, ngày, ngân sách hoặc trạng thái không hợp lệ.");
        }

        students.push_back(new Student(person, profile));
    }
    return students;
}

void FileManager::saveStudents(Vector<Student*>& students) {
    if (!g_storageError.empty() || !recoverIfNeeded()) return;

    writeFileAtomically(dataPath("student.txt"), serializeRows(students));
}

Vector<Tutor*> FileManager::loadTutors() {
    if (!recoverIfNeeded()) return {};

    Vector<Tutor*> tutors;
    set<string> seenIds;
    auto lines = readLines(dataPath("tutor.txt"));
    for (size_t i = 0; i < lines.size(); ++i) {
        auto fields = splitString(lines[i], '|');
        if (!validProfileRow(fields, 15, seenIds)) {
            refuseUnsafeData("tutor.txt: dòng " + to_string(i + 1) +
                             " sai số cột, trống ID hoặc trùng ID. Hãy sửa file trước khi lưu.");
            continue;
        }

        PersonInfo person = readPerson(fields);
        TutorProfile profile;
        profile.subjects = splitString(fields[6], ',');
        profile.degrees = fields[7];
        profile.yearsOfExperience = TextUtils::toInt(fields[8], 0);
        profile.experienceDetails = fields[9];
        profile.ratePerHour = fields[10];
        profile.availability = fields[11];
        profile.teachingAreas = splitString(fields[12], ',');
        profile.isAvailable = fields[13] == "true";
        profile.currentStudents = TextUtils::toInt(fields[14], 0);

        // Kiểm tra chuỗi gốc vì số không đọc được cũng có giá trị mặc định bằng 0.
        if (!validCount(fields[8], 1000) || !validCount(fields[14], 1000000) ||
            !Validator::isNonNegativeNumber(profile.ratePerHour) ||
            !ScheduleUtils::valid(profile.availability) ||
            !Validator::isValidDate(person.dateOfBirth) || !validBoolean(fields[13])) {
            refuseUnsafeData("tutor.txt: dòng " + to_string(i + 1) +
                             " có số, lịch, ngày hoặc trạng thái không hợp lệ.");
        }

        if (fields.size() == 16 && fields[15].rfind("grades=", 0) == 0) {
            profile.teachingGrades = splitString(fields[15].substr(7), ',');
            if (!GradeUtils::validList(profile.teachingGrades)) {
                refuseUnsafeData("tutor.txt: khối giảng dạy không hợp lệ tại dòng " + to_string(i + 1));
                profile.teachingGrades.clear();
            }
        }

        tutors.push_back(new Tutor(person, profile));
    }
    return tutors;
}

void FileManager::saveTutors(Vector<Tutor*>& tutors) {
    if (!g_storageError.empty() || !recoverIfNeeded()) return;

    writeFileAtomically(dataPath("tutor.txt"), serializeRows(tutors));
}

namespace {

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
        auto fields = FileManager::splitString(line, '|');
        if (fields.size() != 14 && fields.size() != 15) continue;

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
        if (fields.size() == 13) row.tutorConsent = fields[12];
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

// Khi lưu, truyền nullptr để chỉ kiểm tra các yêu cầu cũ cần sao lưu.
bool readClassRows(string path, Vector<TutoringClass*>* classes) {
    bool hasRequests = false;
    Registrations profiles;
    set<string> seenIds;
    auto lines = readLines(path);
    for (size_t i = 0; i < lines.size(); ++i) {
        auto fields = FileManager::splitString(lines[i], '|');
        if (fields.size() < 10 || fields.size() > 13 || fields[0].empty() ||
            fields[1].empty() || fields[3].empty() || !seenIds.insert(fields[0]).second) {
            refuseUnsafeData("class.txt: dòng " + to_string(i + 1) +
                             " sai số cột, thiếu thông tin hoặc trùng mã lớp.");
            continue;
        }

        string status = fields[classStatusColumn(fields.size())];
        if (status == "Đang học" || status == "Chờ xếp lịch") {
            status = TutoringClass::OPEN;
        }
        bool isRequest = status == LEGACY_REQUEST && fields[2].empty();
        if (!isRequest && (fields[2].empty() || !TutoringClass::validStatus(status))) {
            refuseUnsafeData("class.txt: lớp " + fields[0] + " thiếu gia sư hoặc sai trạng thái.");
            continue;
        }
        if (!classes && !isRequest) continue;

        TutoringClassData row = readClassData(fields, status);
        if (!Validator::isValidDate(row.startDate) || !Validator::isNonNegativeNumber(row.ratePerHour) ||
            !ScheduleUtils::valid(row.schedule)) {
            refuseUnsafeData("class.txt: dòng " + to_string(i + 1) +
                             " có ngày, học phí hoặc lịch không hợp lệ.");
            continue;
        }
        if (fields.size() >= 12 && !validClassGrade(row)) {
            refuseUnsafeData("class.txt: thông tin khối không hợp lệ tại dòng " + to_string(i + 1));
            continue;
        }

        if (!isRequest) {
            classes->push_back(new TutoringClass(row));
            continue;
        }

        if (!hasRequests) profiles = readRegistrations();
        hasRequests = true;
        if (!row.gradeException.empty() || !row.tutorConsent.empty() || !registeredRequest(profiles, row)) {
            refuseUnsafeData("class.txt: yêu cầu " + row.classID +
                             " không khớp hồ sơ học sinh " + row.studentID + ".");
        } else if (ContractService::hasSavedReference("CLASS", row.classID)) {
            refuseUnsafeData("class.txt: kiểm tra hợp đồng của yêu cầu " + row.classID +
                             " trước khi chuyển dữ liệu.");
        }
    }
    return hasRequests;
}

bool archiveRequests(fs::path path) {
    bool required = readClassRows(path.string(), nullptr);
    if (!g_storageError.empty()) return false;
    if (!required) return true;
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

bool validClassRows(Vector<TutoringClass*>& classes) {
    for (auto* lesson : classes) {
        if (lesson->getTutorID().empty() || !TutoringClass::validStatus(lesson->getStatus())) {
            return false;
        }
    }
    return true;
}

void collectRequestIds(fs::path file, Vector<string>& ids) {
    for (auto& line : readLines(file.string())) {
        if (line.find(LEGACY_REQUEST) == string::npos) continue;

        auto fields = FileManager::splitString(line, '|');
        if (fields.size() >= 10 && fields[2].empty() &&
            fields[classStatusColumn(fields.size())] == LEGACY_REQUEST) {
            ids.push_back(fields[0]);
        }
    }
}

}  // namespace

Vector<TutoringClass*> FileManager::loadClasses() {
    if (!recoverIfNeeded()) return {};

    Vector<TutoringClass*> classes;
    readClassRows(dataPath("class.txt"), &classes);
    return classes;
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

void FileManager::saveClasses(Vector<TutoringClass*>& classes) {
    if (!g_storageError.empty() || !recoverIfNeeded()) return;

    auto path = dataPath("class.txt");
    if (!validClassRows(classes)) return;
    string content = serializeRows(classes);
    if (archiveRequests(path)) {
        writeFileAtomically(path, content);
    }
}

bool FileManager::saveAll(Vector<Student*>& students, Vector<Tutor*>& tutors,
                          Vector<TutoringClass*>& classes) {
    fs::path dir = dataDirectory();
    if (!g_storageError.empty() || !recoverIfNeeded() || !fs::is_directory(dir)) return false;
    if (!validClassRows(classes)) return false;

    // Ba tệp luôn theo cùng thứ tự khi ghi và phục hồi.
    array<fs::path, 3> paths = {dir / "student.txt", dir / "tutor.txt", dir / "class.txt"};
    array<string, 3> values = {
        serializeRows(students),
        serializeRows(tutors),
        serializeRows(classes)
    };
    if (!archiveRequests(paths[2])) return false;

    fs::path pending = dir / ".tutorflow_pending";
    fs::path committed = dir / ".tutorflow_committed";
    array<fs::path, 3> stage, backup;
    // Ba ký tự sau "v1" cho biết từng tệp gốc có tồn tại trước khi lưu hay không.
    string flags = "v1";
    error_code ec;
    for (size_t i = 0; i < paths.size(); ++i) {
        stage[i] = paths[i].string() + ".stage";
        backup[i] = paths[i].string() + ".backup";
        if (fs::exists(stage[i]) || fs::exists(backup[i])) return false;
        flags += fs::exists(paths[i]) ? '1' : '0';
    }

    auto cleanupUncommitted = [&]() {
        for (size_t i = 0; i < paths.size(); ++i) {
            fs::remove(stage[i], ec);
            fs::remove(backup[i], ec);
        }
        fs::remove(pending, ec);
        fs::remove(committed, ec);
    };

    // Chuẩn bị dữ liệu mới và bản sao lưu trước khi thay các tệp gốc.
    for (size_t i = 0; i < paths.size(); ++i) {
        ofstream output(stage[i], ios::binary | ios::trunc);
        if (!output) {
            cleanupUncommitted();
            return false;
        }
        output.write(values[i].data(), static_cast<streamsize>(values[i].size()));
        output.flush();
        if (!output) {
            cleanupUncommitted();
            return false;
        }
        output.close();
        if (!output) {
            cleanupUncommitted();
            return false;
        }
    }
    for (size_t i = 0; i < paths.size(); ++i) {
        if (flags[i + 2] != '1') continue;
        ec.clear();
        fs::copy_file(paths[i], backup[i], fs::copy_options::none, ec);
        if (ec) {
            cleanupUncommitted();
            return false;
        }
    }

    // Sau khi ghi xong pending, nếu thay tệp thất bại phải phục hồi cả bộ dữ liệu.
    {
        ofstream marker(pending, ios::binary | ios::trunc);
        if (!marker) {
            cleanupUncommitted();
            return false;
        }
        marker << flags << "\n";
        marker.flush();
        if (!marker) {
            cleanupUncommitted();
            return false;
        }
    }
    for (size_t i = 0; i < paths.size(); ++i) {
        ec.clear();
        fs::rename(stage[i], paths[i], ec);
        if (ec) {
            ec.clear();
            fs::remove(paths[i], ec);
            if (!ec) fs::rename(stage[i], paths[i], ec);
        }
        if (ec) {
            recoverIfNeeded();
            return false;
        }
    }

    {
        ofstream marker(committed, ios::binary | ios::trunc);
        if (!marker) {
            recoverIfNeeded();
            return false;
        }
        marker << "committed\n";
        marker.flush();
        if (!marker) {
            marker.close();
            fs::remove(committed, ec);
            recoverIfNeeded();
            return false;
        }
    }

    // Dữ liệu đã lưu xong. Nếu còn tệp tạm, lần khởi động sau sẽ dọn tiếp.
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
