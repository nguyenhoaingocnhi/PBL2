#include "FileManager.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace fs = std::filesystem;

#define CHECK(expr) do { if (!(expr)) throw std::runtime_error( \
    "Line " + std::to_string(__LINE__) + ": " #expr); } while (false)

namespace {

struct TestDirectory {
    fs::path dir;
    TestDirectory() {
        const auto tick = std::chrono::steady_clock::now().time_since_epoch().count();
        dir = fs::temp_directory_path() / ("tutorflow_storage_" + std::to_string(tick));
        CHECK(fs::create_directory(dir));
        FileManager::setDataDirectory(dir.string());
    }
    ~TestDirectory() {
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
    void put(const std::string& name, const std::string& text) const {
        std::ofstream file(dir / name, std::ios::binary);
        file << text;
        file.close();
        CHECK(file);
    }
    std::string get(const std::string& name) const {
        std::ifstream file(dir / name, std::ios::binary);
        CHECK(file);
        return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    }
};

const std::string student = "SV001|A||||01/01/2016|5|Toán|T2|||200000||false|area=Hải Châu";

void interruptedWrite() {
    TestDirectory data;
    data.put("student.txt", student + "\n");
    data.put("student.txt.stage", "partial");
    data.put("student.txt.backup", "incomplete copy");
    data.put(".tutorflow_preparing", "v1100\n");
    CHECK(FileManager::recoverIfNeeded());
    CHECK(data.get("student.txt") == student + "\n");
    CHECK(!fs::exists(data.dir / ".tutorflow_preparing"));
    CHECK(!fs::exists(data.dir / "student.txt.stage"));
    CHECK(!fs::exists(data.dir / "student.txt.backup"));

    data.put(".tutorflow_committed", "v21001\n");
    data.put("contracts.txt", "# new\n");
    data.put("contracts.txt.backup", "# old\n");
    data.put("tutor.txt", "");
    data.put("class.txt", "");
    CHECK(FileManager::recoverIfNeeded());
    CHECK(data.get("contracts.txt") == "# new\n");
    CHECK(!fs::exists(data.dir / "contracts.txt.backup"));
    CHECK(!fs::exists(data.dir / ".tutorflow_committed"));
}

void failedLoadLocksWrites() {
    TestDirectory data;
    data.put("student.txt", "partial\n");
    data.put("student.txt.backup", student + "\n");
    data.put("contracts.txt", "# partial\n");
    data.put(".tutorflow_pending", "v21001\n");
    auto students = FileManager::loadStudents();
    CHECK(students.empty() && !FileManager::recoveryError().empty());
    data.put("contracts.txt.backup", "# original\n");

    // Bổ sung bản sao thiếu không làm danh sách rỗng trong RAM trở nên hợp lệ.
    Vector<Tutor*> tutors;
    Vector<TutoringClass*> classes;
    CHECK(!FileManager::saveAll(students, tutors, classes));
    FileManager::saveStudents(students);
    CHECK(!FileManager::saveTextFile("contracts.txt", "# replacement\n"));
    CHECK(!FileManager::recoveryError().empty());
    CHECK(data.get("student.txt.backup") == student + "\n");
    CHECK(data.get("contracts.txt.backup") == "# original\n");

    FileManager::setDataDirectory(data.dir.string());
    students = FileManager::loadStudents();
    tutors = FileManager::loadTutors();
    classes = FileManager::loadClasses();
    CHECK(students.size() == 1 && students[0]->toString() == student);
    CHECK(data.get("contracts.txt") == "# original\n");
    CHECK(FileManager::saveAll(students, tutors, classes, nullptr, std::string("# saved\n")));
    CHECK(data.get("contracts.txt") == "# saved\n");
    CHECK(FileManager::recoveryError().empty());
    delete students[0];
}

void preserveUnknownFiles() {
    TestDirectory data;
    data.put("student.txt", student + "\n");
    for (auto name : {"student.txt.stage", "tutor.txt.backup", "contracts.txt.stage"}) {
        data.put(name, "unknown");
        CHECK(!FileManager::recoverIfNeeded());
        CHECK(FileManager::recoveryError().find(name) != std::string::npos);
        CHECK(data.get(name) == "unknown");
        CHECK(fs::remove(data.dir / name));
    }
    data.put("contracts.txt.tmp", "unknown");
    CHECK(!FileManager::saveTextFile("contracts.txt", "# replacement\n"));
    CHECK(data.get("contracts.txt.tmp") == "unknown");
    CHECK(!fs::exists(data.dir / "contracts.txt"));
    data.put("student.txt.stage", "keep");
    data.put(".tutorflow_preparing", "v1100\nextra\n");
    CHECK(!FileManager::recoverIfNeeded());
    CHECK(data.get("student.txt.stage") == "keep");
    CHECK(data.get("student.txt") == student + "\n");
    CHECK(data.get(".tutorflow_preparing") == "v1100\nextra\n");
}

void studentLockRoundTrip() {
    TestDirectory data;
    const auto locked = student + "|locked=true";
    data.put("student.txt", locked + "\n");
    auto students = FileManager::loadStudents();
    Vector<Tutor*> tutors;
    Vector<TutoringClass*> classes;
    CHECK(students.size() == 1 && students[0]->getIsLocked());
    CHECK(students[0]->toString() == locked);
    delete students[0];
    students.clear();
    Trash::Change change{Trash::Kind::Student, "SV001", locked};
    CHECK(FileManager::saveAll(students, tutors, classes, &change));
    auto deleted = FileManager::deletedStudents();
    CHECK(deleted.size() == 1 && deleted[0].getIsLocked());
    students.push_back(&deleted[0]);
    change.row.clear();
    CHECK(FileManager::saveAll(students, tutors, classes, &change));
    CHECK(data.get("student.txt") == locked + "\n");
    students[0]->setIsLocked(false);
    CHECK(FileManager::saveAll(students, tutors, classes));
    CHECK(data.get("student.txt") == student + "\n");

    data.put("student.txt", "DELETED|" + student + "|locked=invalid\n");
    CHECK(FileManager::deletedStudents().empty());
    CHECK(!FileManager::storageError().empty());
    CHECK(!FileManager::saveAll(students, tutors, classes));
    CHECK(data.get("student.txt") == "DELETED|" + student + "|locked=invalid\n");
}

const std::string lesson = "LH001|SV001|GS001|5 - Toán|T2|01/09/2026|Đang mở|150000|01/09/2026|01/09/2026|5||";

void classLockRoundTrip() {
    TestDirectory data;
    const std::string old = "LH002|SV001|GS001|5 - Toán|T3|01/09/2026|Hoàn thành|150000|01/09/2026|01/10/2026";
    const std::string normalized = "LH002|SV001|GS001|5 - Toán|T3|01/09/2026|Đang mở|150000|01/09/2026|01/10/2026";
    const std::string other = "LH003" + lesson.substr(5);
    const auto original = lesson + "\nDELETED|" + old + "\nLOCKED|" + other + "\n";
    const auto archived = "LOCKED|" + normalized + "\nLOCKED|" + other + "\n";
    data.put("class.txt", original);
    data.put("contracts.txt", "# original\n");

    Vector<Student*> students;
    Vector<Tutor*> tutors;
    auto classes = FileManager::loadClasses();
    CHECK(classes.size() == 1 && classes[0]->toString() == lesson);
    auto locked = FileManager::lockedClasses();
    CHECK(locked.size() == 2 && locked[0].getClassID() == "LH002");
    CHECK(locked[0].getStatus() == TutoringClass::OPEN && locked[1].toString() == other);
    CHECK(FileManager::deletedClasses().size() == 2);
    auto reserved = FileManager::deletedIds(Trash::Kind::Class);
    CHECK(reserved.size() == 2 && reserved[0] == "LH002" && reserved[1] == "LH003");
    CHECK(FileManager::storageError().empty() && data.get("class.txt") == original);

    // Lớp đang khóa không được cấp lại mã nếu chưa có thao tác mở khóa.
    classes.push_back(&locked[1]);
    CHECK(!FileManager::saveAll(students, tutors, classes));
    classes.pop_back();
    CHECK(data.get("class.txt") == original);
    FileManager::saveClasses(classes);
    CHECK(data.get("class.txt") == lesson + "\n" + archived);

    delete classes[0];
    classes.clear();
    Trash::Change change{Trash::Kind::Class, "LH001", lesson};
    const std::string canceled = "# locked\n";
    data.put("contracts.txt.stage", "busy");
    CHECK(!FileManager::saveAll(students, tutors, classes, &change, canceled));
    CHECK(data.get("class.txt") == lesson + "\n" + archived);
    CHECK(data.get("contracts.txt") == "# original\n" && data.get("contracts.txt.stage") == "busy");
    CHECK(fs::remove(data.dir / "contracts.txt.stage"));
    CHECK(FileManager::saveAll(students, tutors, classes, &change, canceled));
    CHECK(data.get("class.txt") == archived + "LOCKED|" + lesson + "\n");
    CHECK(data.get("contracts.txt") == canceled);
    CHECK(!FileManager::saveAll(students, tutors, classes, &change));

    FileManager::setDataDirectory(data.dir.string());
    CHECK(FileManager::loadClasses().empty());
    locked = FileManager::lockedClasses();
    CHECK(locked.size() == 3 && locked[2].toString() == lesson);
    classes.push_back(&locked[2]);
    change.row.clear();
    CHECK(FileManager::saveAll(students, tutors, classes, &change, std::string("# restored\n")));
    CHECK(data.get("class.txt") == lesson + "\n" + archived);
    CHECK(data.get("contracts.txt") == "# restored\n");
    CHECK(FileManager::lockedClasses().size() == 2);
    CHECK(!FileManager::saveAll(students, tutors, classes, &change));
}

void legacyLockedClassStatuses() {
    // Mẫu 11 cột có ngày kết thúc trước cột trạng thái.
    const std::string fields = "LH010|SV001|GS001|5 - Toán|T3|01/09/2026|01/10/2026|";
    const std::string tail = "|150000|01/09/2026|01/10/2026\n";
    const auto normalized = "LOCKED|" + fields + TutoringClass::OPEN + tail;
    for (const auto* marker : {"", "DELETED|", "LOCKED|"}) {
        for (const auto* status : {"Hoàn thành", "Đã khóa"}) {
            TestDirectory data;
            const auto original = marker + fields + status + tail;
            data.put("class.txt", original);
            auto classes = FileManager::loadClasses();
            auto locked = FileManager::lockedClasses();
            CHECK(classes.empty() && locked.size() == 1 && locked[0].getClassID() == "LH010");
            CHECK(locked[0].getStatus() == TutoringClass::OPEN && locked[0].getRatePerHour() == "150000");
            CHECK(FileManager::storageError().empty() && data.get("class.txt") == original);
            FileManager::saveClasses(classes);
            CHECK(data.get("class.txt") == normalized);
            FileManager::setDataDirectory(data.dir.string());
            CHECK(FileManager::loadClasses().empty() && FileManager::lockedClasses().size() == 1);
            FileManager::saveClasses(classes);
            CHECK(data.get("class.txt") == normalized);
        }
    }
}

void protectLoadedFilesBetweenSaves() {
    // Phân biệt tệp rỗng với tệp chưa có. Ghi trong ứng dụng phải cập nhật đúng mốc
    // dù tệp cũ có BOM, xuống dòng CRLF hoặc không có ký tự xuống dòng cuối.
    {
        TestDirectory data;
        data.put("student.txt", "\xEF\xBB\xBF" + student + "\r\n");
        data.put("class.txt", "LOCKED|" + lesson);
        auto students = FileManager::loadStudents();
        auto tutors = FileManager::loadTutors();
        auto classes = FileManager::loadClasses();
        CHECK(students.size() == 1 && tutors.empty() && classes.empty());
        CHECK(FileManager::protectLoadedFiles());
        students[0]->setGradeYear(2026);
        FileManager::saveStudents(students);
        CHECK(data.get("student.txt") == student + "|gradeYear=2026\n");
        FileManager::saveClasses(classes);
        CHECK(data.get("class.txt") == "LOCKED|" + lesson + "\n");
        CHECK(FileManager::saveAll(students, tutors, classes));
        CHECK(data.get("tutor.txt").empty());
        students[0]->setIsLocked(true);
        CHECK(FileManager::saveAll(students, tutors, classes, nullptr, std::string("# v1\n")));
        CHECK(FileManager::saveAll(students, tutors, classes));
        CHECK(data.get("student.txt") == student + "|locked=true|gradeYear=2026\n");

        // Một sửa đổi bên ngoài có cùng kích thước với nội dung ứng dụng vừa ghi.
        auto external = data.get("student.txt");
        external.replace(external.find("|A|"), 3, "|B|");
        data.put("student.txt", external);
        CHECK(!FileManager::saveAll(students, tutors, classes, nullptr, std::string("# v2\n")));
        CHECK(FileManager::storageError().find("student.txt") != std::string::npos);
        CHECK(data.get("student.txt") == external && data.get("contracts.txt") == "# v1\n");
        FileManager::saveStudents(students);
        CHECK(data.get("student.txt") == external);
        delete students[0];

        FileManager::setDataDirectory(data.dir.string());
        students = FileManager::loadStudents();
        tutors = FileManager::loadTutors();
        classes = FileManager::loadClasses();
        CHECK(FileManager::protectLoadedFiles());
        CHECK(students.size() == 1 && students[0]->getFullName() == "B");
        CHECK(FileManager::saveAll(students, tutors, classes));
        CHECK(fs::remove(data.dir / "tutor.txt"));
        CHECK(!FileManager::saveAll(students, tutors, classes));
        CHECK(FileManager::storageError().find("tutor.txt") != std::string::npos);
        CHECK(!fs::exists(data.dir / "tutor.txt"));
        delete students[0];
    }
    {
        TestDirectory data;
        data.put("class.txt", "");
        auto students = FileManager::loadStudents();
        auto tutors = FileManager::loadTutors();
        auto classes = FileManager::loadClasses();
        CHECK(FileManager::protectLoadedFiles());
        const auto external = "LOCKED|" + lesson + "\n";
        data.put("class.txt", external);
        CHECK(FileManager::lockedClasses().size() == 1);
        CHECK(!FileManager::saveAll(students, tutors, classes));
        CHECK(FileManager::storageError().find("class.txt") != std::string::npos);
        CHECK(data.get("class.txt") == external && !fs::exists(data.dir / "student.txt"));
    }
    {
        TestDirectory data;
        CHECK(FileManager::loadStudents().empty());
        data.put("student.txt", "");
        CHECK(FileManager::loadTutors().empty());
        CHECK(FileManager::loadClasses().empty());
        CHECK(!FileManager::protectLoadedFiles());
        CHECK(FileManager::storageError().find("student.txt") != std::string::npos);
    }
}

void invalidClassMarkers() {
    const auto completed = lesson.substr(0, lesson.find("Đang mở")) + "Hoàn thành" +
                           lesson.substr(lesson.find("|150000|"));
    for (const auto& input : {"LOCKED|" + lesson + "\nDELETED|" + lesson,
                              lesson + "\n" + completed, completed + "\nLOCKED|" + lesson,
                              lesson + "\nLOCKED|" + lesson, "LOCKED|LOCKED|" + lesson,
                              "LOCKED|DELETED|" + lesson, "DELETED|LOCKED|" + lesson,
                              "LOCKED" + lesson, "LOCKED|" + lesson.substr(5)}) {
        TestDirectory data;
        data.put("class.txt", input + "\n");
        auto classes = FileManager::loadClasses();
        CHECK(!FileManager::storageError().empty());
        Vector<Student*> students;
        Vector<Tutor*> tutors;
        CHECK(!FileManager::saveAll(students, tutors, classes));
        FileManager::saveClasses(classes);
        CHECK(data.get("class.txt") == input + "\n");
        for (auto* item : classes) delete item;
    }
}
} // namespace

int main() {
    try {
        interruptedWrite();
        failedLoadLocksWrites();
        preserveUnknownFiles();
        studentLockRoundTrip();
        classLockRoundTrip();
        legacyLockedClassStatuses();
        invalidClassMarkers();
        protectLoadedFilesBetweenSaves();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
