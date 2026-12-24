#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <thread>
#endif

#include "ClassService.h"
#include "ContractService.h"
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

const std::string ledger =
    "C|CTC1|CLASS|LH001|01/01/2026|150000|400000|1|\n"
    "P|PAY1|CTC1|02/01/2026|150000|\n";
const std::string openLesson =
    "LH001|SV001|GS001|5 - Toán|T2 08:00-09:00|31/01/2095|Đang mở|150000|01/01/2026|01/01/2026|5||\n";

struct LoadedLists {
    Vector<Student*> students = FileManager::loadStudents();
    Vector<Tutor*> tutors = FileManager::loadTutors();
    Vector<TutoringClass*> classes = FileManager::loadClasses();
    ClassService service{students, tutors, classes};

    LoadedLists() = default;
    LoadedLists(const LoadedLists&) = delete;
    LoadedLists& operator=(const LoadedLists&) = delete;
    ~LoadedLists() {
        for (auto* item : students) delete item;
        for (auto* item : tutors) delete item;
        for (auto* item : classes) delete item;
    }
};

void seedLedger(const TestDirectory& data) {
    data.put("student.txt", "SV001|A||||01/01/2016|5|Toán|T2 08:00-10:00|||200000||true|area=Hải Châu\n");
    data.put("tutor.txt", "GS001|B||||01/01/1990|Toán|Đại học|3||150000|T2 08:00-10:00|Hải Châu|true|1|grades=5\n");
    data.put("class.txt", openLesson);
    data.put("contracts.txt", ledger);
}

#ifdef _WIN32
HANDLE openReader(const fs::path& file) {
    HANDLE reader = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    CHECK(reader != INVALID_HANDLE_VALUE);
    return reader;
}

void temporaryFileLock() {
    TestDirectory data;
    seedLedger(data);
    LoadedLists lists;
    CHECK(FileManager::protectLoadedFiles());
    lists.service.synchronize();
    std::string error;
    const auto file = data.dir / "contracts.txt";
    const auto oldStudent = data.get("student.txt"), oldTutor = data.get("tutor.txt");
    // Nếu sổ đang bị giữ, cả lớp, hồ sơ và sổ phải cùng trở về trạng thái trước khi lưu.
    HANDLE reader = openReader(file);
    const bool blocked = !lists.service.lockClass("LH001", error);
    CloseHandle(reader);
    CHECK(blocked && FileManager::recoverIfNeeded() && lists.classes.size() == 1);
    CHECK(data.get("student.txt") == oldStudent && data.get("tutor.txt") == oldTutor);
    CHECK(data.get("class.txt") == openLesson && data.get("contracts.txt") == ledger);
    CHECK(lists.students[0]->getIsMatched() && lists.tutors[0]->getCurrentStudents() == 1);

    // Một trình đọc thả tệp sau vài chục mili giây không làm hỏng lần lưu tiếp theo.
    reader = openReader(file);
    std::thread release([reader] {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        CloseHandle(reader);
    });
    const bool saved = lists.service.lockClass("LH001", error);
    release.join();
    CHECK(saved && lists.classes.empty());
    ContractService book(lists.students, lists.tutors, lists.classes);
    CHECK(book.reload(error) && book.forClass("LH001") && !book.forClass("LH001")->active);
    CHECK(book.totalRevenue() == 150000 && book.outstanding("CTC1") == 0);

    // Nếu sổ bị sửa trong lúc chờ, hoàn tác ba tệp đã thay và giữ bản sửa bên ngoài.
    const auto lockedStudent = data.get("student.txt"), lockedTutor = data.get("tutor.txt");
    const auto lockedClass = data.get("class.txt"), lockedLedger = data.get("contracts.txt");
    reader = openReader(file);
    std::thread edit([&data] {
        const auto pending = data.dir / ".tutorflow_pending";
        for (int i = 0; i < 500; ++i) {
            if (fs::exists(pending)) {
                std::ofstream(data.dir / "contracts.txt", std::ios::binary | std::ios::app) << "# other\n";
                return;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    });
    const bool rejected = !lists.service.unlockClass("LH001", error);
    edit.join();
    CloseHandle(reader);
    CHECK(rejected && lists.classes.empty() && !FileManager::storageError().empty());
    CHECK(data.get("student.txt") == lockedStudent && data.get("tutor.txt") == lockedTutor);
    CHECK(data.get("class.txt") == lockedClass && data.get("contracts.txt") == lockedLedger + "# other\n");
}

void editAnotherFileWhileWaiting() {
    enum class Change { LaterLedger, ReplacedStudent, StudentDuringPayment };
    for (auto change : {Change::LaterLedger, Change::ReplacedStudent, Change::StudentDuringPayment}) {
        TestDirectory data;
        seedLedger(data);
        LoadedLists lists;
        CHECK(FileManager::protectLoadedFiles());
        lists.service.synchronize();
        ContractService book(lists.students, lists.tutors, lists.classes);
        const bool payment = change == Change::StudentDuringPayment;
        const bool editLedger = change == Change::LaterLedger;
        const auto oldStudent = data.get("student.txt"), oldTutor = data.get("tutor.txt");
        auto studentAfter = oldStudent, ledgerAfter = ledger;
        if (editLedger) ledgerAfter += "P|PAY2|CTC1|03/01/2026|50000|\n";
        else studentAfter.replace(studentAfter.find("|A|"), 3, "|C|");

        // Giữ một tệp khi ghi, rồi sửa tệp khác trước khi cho phép thay tệp đang giữ.
        HANDLE reader = openReader(data.dir / (editLedger ? "student.txt" : "contracts.txt"));
        bool edited = false;
        std::thread edit([&] {
            const auto marker = data.dir / (payment ? "contracts.txt.tmp" : ".tutorflow_pending");
            const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(2);
            while (std::chrono::steady_clock::now() < limit) {
                // Khi class.txt.stage đã được chuyển đi, hồ sơ học sinh đã được thay.
                if (fs::exists(marker) &&
                    (change != Change::ReplacedStudent || !fs::exists(data.dir / "class.txt.stage"))) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                    std::ofstream file(data.dir / (editLedger ? "contracts.txt" : "student.txt"), std::ios::binary);
                    file << (editLedger ? ledgerAfter : studentAfter);
                    file.close();
                    edited = file.good();
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CloseHandle(reader);
        });
        std::string error;
        const bool saved = payment ? book.addPayment({"", "CTC1", "03/01/2026", 20000, ""}, error)
                                   : lists.service.lockClass("LH001", error);
        edit.join();
        if (!edited || saved || FileManager::storageError().empty()) {
            std::cerr << "change=" << static_cast<int>(change) << " edited=" << edited << " saved=" << saved
                      << " service=" << error << " recovery=" << FileManager::recoveryError()
                      << " storage=" << FileManager::storageError() << std::endl;
        }
        CHECK(edited && !saved && !FileManager::storageError().empty());
        CHECK(lists.classes.size() == 1 && lists.students[0]->getIsMatched());
        CHECK(book.totalRevenue() == 150000 && book.outstanding("CTC1") == 250000);
        CHECK(data.get("contracts.txt") == ledgerAfter && data.get("student.txt") == studentAfter);
        CHECK(data.get("tutor.txt") == oldTutor && data.get("class.txt") == openLesson);
    }
}
#endif

void validateClassHistoryDates() {
    const auto prefix = openLesson.substr(0, openLesson.find("01/01/2026"));
    const std::string request = "LH002|SV001||5 - Toán|T2|01/09/2026|Cần gia sư|150000|";
    for (const auto& row : {prefix + "31/02/2026|01/03/2026|5||\n",
                            prefix + "01/01/2026|29/02/2026|5||\n",
                            prefix + "01/01/2026||5||\n",
                            "LOCKED|" + prefix + "01/01/2026|31/12/2025|5||\n",
                            "DELETED|" + prefix + "01/01/2026|31/04/2026\n",
                            request + "|31/02/2026\n"}) {
        TestDirectory data;
        seedLedger(data);
        data.put("class.txt", row);
        LoadedLists lists;
        CHECK(FileManager::storageError().find("class.txt") != std::string::npos);
        CHECK(!FileManager::saveAll(lists.students, lists.tutors, lists.classes));
        CHECK(!FileManager::saveTextFile("contracts.txt", "# replacement\n"));
        CHECK(data.get("class.txt") == row && data.get("contracts.txt") == ledger);
    }
    {
        TestDirectory data;
        seedLedger(data);
        const auto original = openLesson + request + "|\n";
        data.put("class.txt", original);
        LoadedLists lists;
        CHECK(FileManager::protectLoadedFiles() && lists.classes.size() == 1);
        CHECK(data.get("class.txt") == original);
        auto badDate = *lists.classes[0];
        badDate.setUpdatedAt("31/12/2025");
        std::string error;
        CHECK(!lists.service.update("LH001", badDate, error) && error.find("Ngày tạo") != std::string::npos);
        lists.classes[0]->setUpdatedAt("31/12/2025");
        CHECK(!FileManager::saveAll(lists.students, lists.tutors, lists.classes));
        CHECK(data.get("class.txt") == original && data.get("contracts.txt") == ledger);
    }
}

void failedProfileLock() {
    TestDirectory data;
    seedLedger(data);
    LoadedLists lists;
    CHECK(FileManager::protectLoadedFiles());
    lists.service.synchronize();
    std::string error;
    data.put("contracts.txt", ledger + "# other\n");
    auto& s = *lists.students[0];
    auto& t = *lists.tutors[0];
    CHECK(!lists.service.setStudentLocked(s, true, error));
    CHECK(!s.getIsLocked() && s.getIsMatched() && s.getEnrolledClasses().size() == 1);
    CHECK(!lists.service.setTutorLocked(t, true, error));
    CHECK(t.getIsAvailable() && t.getCurrentStudents() == 1 && t.getTeachingClasses().size() == 1);
    CHECK(data.get("contracts.txt") == ledger + "# other\n" && data.get("class.txt") == openLesson);
}

void protectLedgerBetweenSaves() {
    TestDirectory data;
    seedLedger(data);
    data.put("contracts.txt", "\xEF\xBB\xBF" + ledger + "\r\n");
    LoadedLists lists;
    CHECK(FileManager::protectLoadedFiles());
    lists.service.synchronize();
    ContractService book(lists.students, lists.tutors, lists.classes);
    std::string error;
    CHECK(book.writeBlockReason().empty());
    CHECK(book.addPayment({"", "CTC1", "03/01/2026", 20000, ""}, error));
    CHECK(lists.service.lockClass("LH001", error));
    CHECK(book.reload(error) && book.totalPaid("CTC1") == 170000 && book.outstanding("CTC1") == 0);
    CHECK(lists.service.unlockClass("LH001", error));
    CHECK(book.reload(error) && book.outstanding("CTC1") == 230000);
    CHECK(book.writeBlockReason().empty());

    // Mô phỏng một phiếu mới được ghi ngay sau khi lớp chuẩn bị khóa.
    std::optional<std::string> prepared;
    CHECK(book.prepareClassCancellation("LH001", prepared, error) && prepared);
    const auto external = data.get("contracts.txt") + "P|PAY99|CTC1|04/01/2026|200000|\n";
    const auto original = data.get("class.txt");
    data.put("contracts.txt", external);
    Trash::Change lock{Trash::Kind::Class, "LH001", lists.classes[0]->toString()};
    Vector<TutoringClass*> none;
    CHECK(!FileManager::saveAll(lists.students, lists.tutors, none, &lock, prepared));
    CHECK(FileManager::storageError().find("contracts.txt") != std::string::npos);
    CHECK(!FileManager::protectLoadedFiles());
    CHECK(book.reload(error) && book.totalPaid("CTC1") == 370000);
    CHECK(!book.writeBlockReason().empty());
    CHECK(!book.voidPayment("PAY99", "Sai số tiền", error));
    CHECK(data.get("contracts.txt") == external && data.get("class.txt") == original);

    FileManager::setDataDirectory(data.dir.string());
    LoadedLists fresh;
    CHECK(FileManager::protectLoadedFiles());
    ContractService current(fresh.students, fresh.tutors, fresh.classes);
    CHECK(current.writeBlockReason().empty() && current.totalPaid("CTC1") == 370000);
    data.put("contracts.txt", "");
    CHECK(!fresh.service.lockClass("LH001", error));
    CHECK(fresh.classes.size() == 1 && data.get("class.txt") == original && data.get("contracts.txt").empty());
}

void fillUnsetClassFee() {
    TestDirectory data;
    seedLedger(data);
    const std::string original = "C|CTC1|CLASS|LH001|01/01/2026|150000|0|1|Ghi chú cũ\n";
    data.put("contracts.txt", original);
    LoadedLists lists;
    CHECK(FileManager::protectLoadedFiles());
    ContractService book(lists.students, lists.tutors, lists.classes);
    std::string error;
    CHECK(book.outstanding("CTC1") == 300000 && data.get("contracts.txt") == original);
    CHECK(book.ensureClassContracts(error));
    const auto saved = data.get("contracts.txt");
    CHECK(saved.find("|150000|300000|1|Ghi chú cũ") != std::string::npos);
    CHECK(book.reload(error) && book.ensureClassContracts(error) && data.get("contracts.txt") == saved);
    CHECK(book.addPayment({"", "CTC1", "03/01/2026", 300000, ""}, error));
    CHECK(book.reload(error) && book.outstanding("CTC1") == 0 && book.totalRevenue() == 300000);
}

void preserveFeeWithVoidedReceipt() {
    TestDirectory data;
    seedLedger(data);
    LoadedLists lists;
    CHECK(FileManager::protectLoadedFiles());
    ContractService book(lists.students, lists.tutors, lists.classes);
    std::string error;
    CHECK(book.voidPayment("PAY1", "Ghi nhầm", error));
    const auto saved = data.get("contracts.txt");
    CHECK(book.reload(error) && book.ensureClassContracts(error));
    CHECK(book.hasPaymentHistory("CTC1") && book.totalPaid("CTC1") == 0);
    CHECK(book.outstanding("CTC1") == 400000 && data.get("contracts.txt") == saved);
}

void ambiguousLedgerIsReadOnly() {
    TestDirectory data;
    seedLedger(data);
    const auto ambiguous = ledger + "DELETED|C|CTC2|CLASS|LH001|01/01/2026|150000|400000|1|\n";
    data.put("contracts.txt", ambiguous);
    LoadedLists lists;
    CHECK(FileManager::protectLoadedFiles());
    ContractService sync(lists.students, lists.tutors, lists.classes);
    std::string error;
    CHECK(!sync.ensureClassContracts(error));

    // Trang hợp đồng tạo dịch vụ riêng sau lần đồng bộ đầu tiên.
    ContractService page(lists.students, lists.tutors, lists.classes);
    CHECK(page.reload(error) && !page.writeBlockReason().empty());
    CHECK(!page.addPayment({"", "CTC1", "03/01/2026", 50000, ""}, error));
    CHECK(!page.voidPayment("PAY1", "Sai ngày", error));
    CHECK(page.find("CTC1"));
    auto edit = *page.find("CTC1");
    edit.notes = "Thay đổi ghi chú";
    CHECK(!page.update(edit.id, edit, error));
    CHECK(page.totalPaid("CTC1") == 150000 && page.outstanding("CTC1") == 250000);
    CHECK(data.get("contracts.txt") == ambiguous);
}

void conflictingClassesKeepExistingContracts() {
    TestDirectory data;
    seedLedger(data);
    data.put("class.txt", openLesson + "LH002" + openLesson.substr(5));
    LoadedLists lists;
    CHECK(FileManager::protectLoadedFiles());
    ContractService book(lists.students, lists.tutors, lists.classes);
    std::string error;
    CHECK(!book.ensureClassContracts(error) && error.find("LH002") != std::string::npos);
    CHECK(data.get("contracts.txt") == ledger && !book.forClass("LH002"));

    FileManager::setDataDirectory(data.dir.string());
    const auto existing = ledger + "C|CTC2|CLASS|LH002|01/01/2026|150000|300000|1|\n";
    data.put("contracts.txt", existing);
    LoadedLists fresh;
    CHECK(FileManager::protectLoadedFiles());
    ContractService complete(fresh.students, fresh.tutors, fresh.classes);
    CHECK(complete.ensureClassContracts(error) && complete.forClass("LH002"));
    CHECK(data.get("contracts.txt") == existing);
}

void invalidGradesDoNotRewriteOldRows() {
    TestDirectory data;
    seedLedger(data);
    auto bad = student;
    bad.replace(bad.find("|5|"), 3, "|13|");
    const std::string old = "LH001|SV001|GS001|Toán|T2|01/09/2026|Đang mở|150000|01/09/2026|01/09/2026\n";
    data.put("student.txt", bad + "\n");
    data.put("class.txt", old);
    LoadedLists lists;
    CHECK(!FileManager::protectLoadedFiles());
    CHECK(FileManager::storageError().find("student.txt") != std::string::npos);
    lists.service.synchronize();
    CHECK(!FileManager::saveAll(lists.students, lists.tutors, lists.classes));
    CHECK(data.get("class.txt") == old && data.get("student.txt") == bad + "\n");

    FileManager::setDataDirectory(data.dir.string());
    seedLedger(data);
    const auto original = data.get("student.txt");
    LoadedLists fresh;
    CHECK(FileManager::protectLoadedFiles() && fresh.students.size() == 1 && fresh.classes.size() == 1);
    fresh.students[0]->setGrade("13");
    CHECK(!FileManager::saveAll(fresh.students, fresh.tutors, fresh.classes));
    fresh.students[0]->setGrade("5");
    fresh.classes[0]->setGrade("13");
    CHECK(!FileManager::saveAll(fresh.students, fresh.tutors, fresh.classes));
    CHECK(data.get("student.txt") == original && data.get("class.txt") == openLesson);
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
        validateClassHistoryDates();
#ifdef _WIN32
        temporaryFileLock();
        editAnotherFileWhileWaiting();
#endif
        protectLoadedFilesBetweenSaves();
        failedProfileLock();
        protectLedgerBetweenSaves();
        fillUnsetClassFee();
        preserveFeeWithVoidedReceipt();
        ambiguousLedgerIsReadOnly();
        conflictingClassesKeepExistingContracts();
        invalidGradesDoNotRewriteOldRows();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
