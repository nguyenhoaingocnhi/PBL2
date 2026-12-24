// Bộ kiểm thử backend: chạy bằng `ctest` hoặc trực tiếp `backend_tests`.
// Trả về mã khác 0 nếu có bất kỳ kiểm tra nào thất bại.

#include "Algorithms.h"
#include "AreaUtils.h"
#include "FileManager.h"
#include "ClassService.h"
#include "ContractService.h"
#include "GradeUtils.h"
#include "HashMap.h"
#include "IdGenerator.h"
#include "MatchingService.h"
#include "Sha256.h"
#include "Student.h"
#include "TextUtils.h"
#include "SubjectUtils.h"
#include "ScheduleUtils.h"
#include "Tutor.h"
#include "Validator.h"
#include "Vector.h"

#include <array>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>

using namespace std;

static int g_failed = 0;
static int g_total = 0;

#define CHECK(cond)                                                                   \
    do {                                                                              \
        ++g_total;                                                                    \
        if (!(cond)) {                                                                \
            ++g_failed;                                                               \
            cerr << "  [FAIL] " << __FILE__ << ":" << __LINE__ << "  " #cond << endl; \
        }                                                                             \
    } while (0)

static void section(string name) { cout << "- " << name << endl; }

static Tutor* makeTutor(string id, string gender, Vector<string> subjects, int years,
                        string rate, string schedule, Vector<string> areas, int current = 0,
                        bool available = true) {
    return new Tutor(id, "Gia su " + id, "0905000000", "Hai Chau", gender, "01/01/1995",
                     subjects, "DH", years, "Kinh nghiem", rate, schedule, available, current, {}, areas, "", {"10"});
}

static Student makeStudent(Vector<string> subjects, string area, string schedule,
                           string budget, string preferredGender = "Khong") {
    Student student("SV900", "Hoc Sinh", "0905111111", "", "Nam", "01/01/2010", "10", subjects,
                    schedule, "Kha", preferredGender, budget, "", false);
    student.setArea(area);
    return student;
}

static void testEntityRows() {
    section("Đa hình và thứ tự cột trong các tệp TXT");

    PersonInfo studentInfo{"SV001", "Bảo", "0905000001", "12 A|B", "Nam", "01/01/2010"};
    StudentProfile request;
    request.grade = "10";
    request.needSubjects = {"Toán", "Lý"};
    request.availableSchedule = "T2 18:00-19:30";
    request.budgetPerHour = "200000";
    request.area = "Quan Thanh Khe";

    Student student(studentInfo, request);
    student.registerSubject(" Vật lý ");
    CHECK(student.getNeedSubjects().size() == 2);
    Person& learner = student;
    string name = learner.getFullName();
    name += " An";
    CHECK(name == "Bảo An" && learner.getFullName() == "Bảo");
    learner.setFullName(name);
    CHECK(student.getFullName() == "Bảo An");
    student.setFullName(studentInfo.fullName);
    CHECK(learner.getAddress() == "12 A|B");
    CHECK(learner.toString() == "SV001|Bảo|0905000001|12 A/B|Nam|01/01/2010|10|Toán,Lý|"
                                "T2 18:00-19:30|||200000||false|area=Thanh Khê");

    PersonInfo tutorInfo{"GS001", "An", "0905000002", "3 B", "Nữ", "01/01/1999"};
    TutorProfile teaching;
    teaching.subjects = {"Toán", "Vật lý"};
    teaching.teachingGrades = {"10", "9", "10"};
    teaching.teachingAreas = {"Thanh Khê", "Liên Chiểu"};
    teaching.ratePerHour = "180000";
    teaching.availability = "T2 17:00-20:00";

    Tutor tutor(tutorInfo, teaching);
    Person& teacher = tutor;
    CHECK(teacher.toString() == "GS001|An|0905000002|3 B|Nữ|01/01/1999|Toán,Vật lý||0||"
                                "180000|T2 17:00-20:00|Thanh Khê,Liên Chiểu|true|0|grades=9,10");
    CHECK(SubjectUtils::containsAll(tutor.getSubjects(), student.getNeedSubjects()));
    CHECK(!SubjectUtils::containsAll(tutor.getSubjects(), {"Toán", "Sinh"}));

    TutoringClassData row;
    row.classID = "LH001";
    row.studentID = learner.getPersonID();
    row.tutorID = teacher.getPersonID();
    row.grade = student.getGrade();
    row.subject = "10 - Toán";
    row.schedule = student.getAvailableSchedule();
    row.startDate = "10/01/2026";
    row.status = TutoringClass::OPEN;
    row.ratePerHour = tutor.getRatePerHour();
    row.createdAt = "08/01/2026";
    row.updatedAt = row.createdAt;
    TutoringClass lesson(row);
    CHECK(lesson.toString() == "LH001|SV001|GS001|10 - Toán|T2 18:00-19:30|10/01/2026|"
                               "Đang mở|180000|08/01/2026|08/01/2026|10||");
}

static void testVector() {
    section("Vector");
    Vector<int> v;
    for (int i = 0; i < 100; ++i) v.push_back(i);
    CHECK(v.size() == 100);
    CHECK(v[99] == 99);
    v.erase(static_cast<size_t>(0));
    CHECK(v.size() == 99 && v[0] == 1);
    Vector<int> copy = v;
    copy[0] = 42;
    CHECK(v[0] == 1);  // sao chép sâu
    bool threw = false;
    try {
        v[1000] = 1;
    } catch (const out_of_range&) {
        threw = true;
    }
    CHECK(threw);

    // Khi vừa đủ bốn phần tử, lần thêm tiếp theo phải cấp phát lại.
    Vector<string> words;
    for (char c = 'a'; c <= 'd'; ++c) words.push_back(string(100, c));
    words.push_back(words[0]);
    CHECK(words.size() == 5 && words[0] == string(100, 'a') && words[4] == words[0]);
    auto* next = words.erase(words.begin() + 1);
    CHECK(next == words.begin() + 1 && *next == string(100, 'c'));
    next = words.erase(words.end() - 1);
    CHECK(next == words.end());

    Vector<unique_ptr<int>> owners;
    for (int i = 0; i < 4; ++i) owners.push_back(make_unique<int>(i));
    owners.push_back(move(owners[0]));
    CHECK(owners.size() == 5 && !owners[0] && owners[4] && *owners[4] == 0);
    CHECK(owners[1] && *owners[1] == 1);

    // Các phần tử bị bỏ phải trả tài nguyên ngay, kể cả khi Vector còn dung lượng.
    Vector<shared_ptr<int>> handles;
    handles.push_back(make_shared<int>(5));
    handles.push_back(make_shared<int>(7));
    weak_ptr<int> first = handles[0], last = handles[1];
    handles.pop_back();
    CHECK(last.expired() && !first.expired());
    handles.erase(handles.begin());
    CHECK(first.expired() && handles.empty());
    handles.pop_back();
    handles.push_back(make_shared<int>(9));
    CHECK(handles.size() == 1 && *handles[0] == 9);

    // Nếu phần tử mới không sao chép được thì không thay đổi kích thước hay dữ liệu đã lưu.
    struct CheckedValue {
        int value;
        explicit CheckedValue(int n) : value(n) {}
        CheckedValue(const CheckedValue& other) : value(other.value) {
            if (value < 0) throw runtime_error("copy");
        }
        CheckedValue(CheckedValue&&) noexcept = default;
    };
    Vector<CheckedValue> checked;
    CheckedValue invalid(-1);
    for (int i = 1; i <= 4; ++i) {
        checked.push_back(CheckedValue(i));
        bool failed = false;
        try { checked.push_back(invalid); }
        catch (const runtime_error&) { failed = true; }
        CHECK(failed && checked.size() == static_cast<size_t>(i) && checked[i - 1].value == i);
    }
}

static void testHashMap() {
    section("HashMap");
    HashMap<string, int> m;
    for (int i = 0; i < 1000; ++i) m.insert("K" + to_string(i), i);  // trước đây: "HashMap is full" sau 16 phần tử
    CHECK(m.size() == 1000);
    bool allFound = true;
    for (int i = 0; i < 1000; ++i) {
        int* p = m.get("K" + to_string(i));
        if (!p || *p != i) allFound = false;
    }
    CHECK(allFound);

    m.insert("K5", 555);  // cập nhật, không tăng size
    CHECK(m.size() == 1000 && *m.get("K5") == 555);

    // Xóa không được làm đứt chuỗi dò (lỗi cũ: get(17) NOT FOUND sau remove(1)).
    HashMap<int, int> t(16);
    t.insert(1, 10);
    t.insert(17, 20);
    t.insert(33, 30);
    CHECK(t.remove(1));
    CHECK(t.get(17) != nullptr && *t.get(17) == 20);
    CHECK(t.get(33) != nullptr && *t.get(33) == 30);
    CHECK(!t.contains(1));
    CHECK(!t.remove(1));
    t.insert(1, 11);  // tái sử dụng ô đã xóa
    CHECK(*t.get(1) == 11 && t.size() == 3);

    // Thêm/xóa liên tục không được làm bảng đầy ô "đã xóa".
    HashMap<int, int> churn(8);
    for (int round = 0; round < 5000; ++round) {
        churn.insert(round, round);
        churn.remove(round);
    }
    churn.insert(7, 7);
    CHECK(churn.size() == 1 && churn.contains(7));
    CHECK(churn.bucketCount() < 64);

    const HashMap<int, int>& cref = t;
    CHECK(cref.contains(17));
    CHECK(cref.get(17) == t.get(17));
    CHECK(cref.get(1) && *cref.get(1) == 11);
    t.clear();
    CHECK(t.size() == 0 && t.empty());
}

static void testMergeSort() {
    section("mergeSort");
    Vector<int> v;
    for (int i = 0; i < 500; ++i) v.push_back((i * 7919) % 503);
    mergeSort(v, [](int a, int b) { return a < b; });
    bool sorted = true;
    for (size_t i = 1; i < v.size(); ++i) {
        if (v[i - 1] > v[i]) sorted = false;
    }
    CHECK(sorted);

    // Ổn định: phần tử cùng khóa giữ nguyên thứ tự ban đầu.
    struct P {
        int key = 0;
        int order = 0;
    };
    Vector<P> ps;
    for (int i = 0; i < 50; ++i) ps.push_back(P{i % 3, i});
    mergeSort(ps, [](P& a, P& b) { return a.key < b.key; });
    bool stable = true;
    for (size_t i = 1; i < ps.size(); ++i) {
        if (ps[i - 1].key == ps[i].key && ps[i - 1].order > ps[i].order) stable = false;
    }
    CHECK(stable);

    Vector<int> empty;
    mergeSort(empty, [](int a, int b) { return a < b; });
    CHECK(empty.empty());
}

static void testTextUtils() {
    section("TextUtils");
    CHECK(TextUtils::normalize("  Hải  Châu ") == "hai chau");
    CHECK(TextUtils::normalize("ĐÀ NẴNG") == "da nang");
    CHECK(TextUtils::normalize("Toán") == "toan");
    CHECK(TextUtils::normalize("Tiếng Anh") == "tieng anh");
    CHECK(TextUtils::normalize("Lý") == "ly");
    CHECK(TextUtils::normalize("Thanh Khê") == TextUtils::normalize("thanh khe"));
    // Dạng NFD (dấu tách rời) cũng được chuẩn hóa.
    CHECK(TextUtils::normalize("Toa\xCC\x81n") == "toan");

    CHECK(TextUtils::cleanField("a|b\nc") == "a/b c");
    CHECK(TextUtils::toInt("12", -1) == 12);
    CHECK(TextUtils::toInt("abc", -1) == -1);
    CHECK(TextUtils::toInt("12x", -1) == -1);
    CHECK(TextUtils::toLongLong("", 7) == 7);

    Vector<string> parts = TextUtils::splitTrimmed(" T2 , T4 ,, T6 ", ',');
    CHECK(parts.size() == 3 && parts[1] == "T4");
}

static void testValidator() {
    section("Validator");
    CHECK(Validator::isValidDate("29/02/2024"));
    CHECK(!Validator::isValidDate("29/02/2023"));
    CHECK(!Validator::isValidDate("31/04/2026"));
    CHECK(!Validator::isValidDate("1/1/2026"));
    CHECK(Validator::isValidDate("29/02/2000"));
    CHECK(!Validator::isValidDate("29/02/1900"));
    CHECK(!Validator::isValidDate("00/01/2010"));
    CHECK(!Validator::isValidDate("01/13/2010"));
    CHECK(!Validator::isValidDate("01-01-2010"));
    CHECK(!Validator::isValidDate("01/1/2010"));
    CHECK(!Validator::isValidDate("01/01/2010x"));
    CHECK(!Validator::isValidDate(""));
    CHECK(!Validator::isValidDate("ab/cd/efgh"));
    CHECK(Validator::compareDates("01/09/2026", "31/12/2026") < 0);
    CHECK(Validator::compareDates("01/01/2027", "31/12/2026") > 0);
    CHECK(Validator::isValidPhone("0905123456"));
    CHECK(Validator::isValidPhone("0905 123 456"));
    CHECK(!Validator::isValidPhone("905123456"));
    CHECK(!Validator::isValidPhone("09051abc56"));
    CHECK(Validator::isNonNegativeNumber("200000"));
    CHECK(!Validator::isNonNegativeNumber("-5"));
    CHECK(!Validator::isNonNegativeNumber(""));
}

static void testIdGenerator() {
    section("IdGenerator");
    Vector<string> ids;
    CHECK(IdGenerator::next("SV", ids) == "SV001");
    ids.push_back("SV001");
    ids.push_back("SV002");
    ids.push_back("SV005");  // đã xóa SV003, SV004
    CHECK(IdGenerator::next("SV", ids) == "SV006");
    ids.push_back("SV099");
    ids.push_back("SV100");
    CHECK(IdGenerator::next("SV", ids) == "SV101");
    ids.push_back("GS999");  // tiền tố khác không ảnh hưởng
    CHECK(IdGenerator::next("SV", ids) == "SV101");
    ids.push_back("SV1000000000");
    CHECK(IdGenerator::next("SV", ids) == "SV1000000001");
}

static void testSha256() {
    section("SHA-256 / mật khẩu");
    CHECK(Sha256::hashHex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(Sha256::hashHex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    string salt = Sha256::generateSalt();
    CHECK(salt.size() == 32);
    CHECK(Sha256::hashPassword(salt, "123456") == Sha256::hashPassword(salt, "123456"));
    CHECK(Sha256::hashPassword(salt, "123456") != Sha256::hashPassword(salt, "123457"));
    CHECK(Sha256::hashPassword(salt, "123456") != Sha256::hashPassword("khac", "123456"));
}

static void testMatching() {
    section("MatchingService");
    CHECK(MatchingService::calculatePriceScore(100000, 0) < 45.0);  // lỗi cũ: ngân sách 0 được 45 điểm
    CHECK(MatchingService::calculatePriceScore(0, 100000) < 45.0);
    CHECK(MatchingService::calculatePriceScore(80000, 100000) == 45.0);
    CHECK(MatchingService::calculatePriceScore(200000, 100000) == 10.0);

    Vector<string> areas = {"Hải Châu", "Thanh Khê"};
    CHECK(MatchingService::calculateLocationScore("Hai Chau", areas) == 10.0);  // khác dấu vẫn khớp
    CHECK(MatchingService::calculateLocationScore("Liên Chiểu", areas) < 10.0);
    CHECK(MatchingService::calculateScheduleScore("T2,T4,T6", "T2, T4 ,T6,T7") == 20.0);
    CHECK(MatchingService::calculateScheduleScore("T2,T4,T6", "T3,T5") == 0.0);
    CHECK(MatchingService::calculateScheduleScore("T2,T4", "T2") == 10.0);

    Vector<Tutor*> tutors;
    tutors.push_back(makeTutor("GS001", "Nam", {"Toán", "Lý"}, 8, "170000", "T2,T4,T6", {"Hải Châu"}));
    tutors.push_back(makeTutor("GS002", "Nu", {"Hóa"}, 12, "100000", "T2,T4,T6", {"Hải Châu"}));          // sai môn
    tutors.push_back(makeTutor("GS003", "Nam", {"Toan"}, 2, "400000", "T3,T5", {"Liên Chiểu"}));           // đắt, lệch lịch
    tutors.push_back(makeTutor("GS004", "Nam", {"Toan"}, 9, "150000", "T2,T4,T6", {"Hải Châu"}, 0, false));  // không nhận
    tutors.push_back(makeTutor("GS005", "Nam", {"Toan"}, 9, "150000", "T2,T4,T6", {"Hải Châu"}, 8));        // đủ học sinh (tối đa 8)

    Student s = makeStudent({"Toan"}, "Hai Chau", "T2,T4,T6", "200000");
    Vector<MatchResult> res = MatchingService::matchStudentsToTutors(s, tutors);
    CHECK(res.size() == 1);  // gia sư đắt, lệch lịch bị loại
    if (res.size() == 1) {
        CHECK(res[0].tutor->getPersonID() == "GS001");
        CHECK(res[0].totalScore <= 100.0 && res[0].totalScore >= 0.0);
        CHECK(!res[0].reasons.empty());
        CHECK(res[0].subjectCoverage == 1.0);
    }

    // Ngân sách = 0 không được đẩy gia sư lên đầu một cách vô lý.
    Student noBudget = makeStudent({"Toan"}, "Hai Chau", "T2,T4,T6", "0");
    Vector<MatchResult> res2 = MatchingService::matchStudentsToTutors(noBudget, tutors);
    CHECK(res2.size() == 1);
    if (!res2.empty()) CHECK(res2[0].priceScore < 45.0);

    // Giới tính mong muốn.
    Vector<Tutor*> two;
    two.push_back(makeTutor("GS010", "Nam", {"Toan"}, 5, "150000", "T2", {"Hai Chau"}));
    two.push_back(makeTutor("GS011", "Nữ", {"Toan"}, 5, "150000", "T2", {"Hai Chau"}));
    Student wantFemale = makeStudent({"Toan"}, "Hai Chau", "T2", "200000", "Nữ");
    Vector<MatchResult> res3 = MatchingService::matchStudentsToTutors(wantFemale, two);
    CHECK(res3.size() == 2 && res3[0].tutor->getPersonID() == "GS011");

    // matchTopN
    CHECK(MatchingService::matchTopN(s, tutors, 1).size() == 1);
    CHECK(MatchingService::matchTopN(s, tutors, 10).size() == 1);

    // Ghép lớp cần ít nhất một môn đã đăng ký.
    Student anySubject = makeStudent({}, "Hai Chau", "T2,T4,T6", "200000");
    CHECK(MatchingService::matchStudentsToTutors(anySubject, tutors).empty());
    CHECK(!MatchingService::meetsMandatoryRequirements(anySubject, *tutors[0]));

    for (size_t i = 0; i < tutors.size(); ++i) delete tutors[i];
    for (size_t i = 0; i < two.size(); ++i) delete two[i];
}

// Lỗi nghiêm trọng đã sửa: sau khi lưu, toàn bộ học sinh/gia sư biến mất khi đọc lại.
static void testFileRoundTrip() {
    section("FileManager: lưu rồi đọc lại");
    namespace fs = filesystem;
    fs::path dir = fs::temp_directory_path() / "pbl2_test_data";
    fs::remove_all(dir);
    fs::create_directories(dir);
    FileManager::setDataDirectory(dir.string());

    Vector<Student*> students;
    students.push_back(new Student("SV001", "Nguyễn Minh Anh", "0905123456", "Hải Châu", "Nam",
                                   "10/05/2010", "10", {"Toán", "Lý"}, "T2,T4,T6", "Khá", "Khong", "200000",
                                   "ghi|chú\nxấu", true));
    FileManager::saveStudents(students);
    Vector<Student*> s2 = FileManager::loadStudents();
    CHECK(s2.size() == 1);
    if (s2.size() == 1) {
        CHECK(s2[0]->getPersonID() == "SV001");
        CHECK(s2[0]->getGrade() == "10");
        CHECK(s2[0]->getNeedSubjects().size() == 2);
        CHECK(s2[0]->getAvailableSchedule() == "T2,T4,T6");
        CHECK(s2[0]->getBudgetPerHour() == "200000");
        CHECK(s2[0]->getIsMatched());
        CHECK(s2[0]->getNotes() == "ghi/chú xấu");  // '|' và xuống dòng không phá định dạng
    }

    Vector<Tutor*> tutors;
    tutors.push_back(new Tutor("GS001", "Trần Quốc Huy", "0905111222", "Hải Châu", "Nam", "10/05/2000",
                               {"Toán", "Lý"}, "ĐHBK", 8, "Dạy 5 năm", "170000", "T2,T4,T6", true, 2, {},
                               {"Hải Châu", "Thanh Khê"}, ""));
    FileManager::saveTutors(tutors);
    Vector<Tutor*> t2 = FileManager::loadTutors();
    CHECK(t2.size() == 1);
    if (t2.size() == 1) {
        CHECK(t2[0]->getYearsOfExperience() == 8);
        CHECK(t2[0]->getExperienceDetails() == "Dạy 5 năm");
        CHECK(t2[0]->getRatePerHour() == "170000");
        CHECK(t2[0]->getTeachingAreas().size() == 2);
        CHECK(t2[0]->getCurrentStudents() == 2);
        CHECK(t2[0]->getIsAvailable());
    }

    // File có dòng hỏng / BOM / dòng trống: không crash, bỏ qua dòng hỏng và đếm lại.
    {
        ofstream out(dir / "tutor.txt", ios::binary);
        out << "\xEF\xBB\xBF" << tutors[0]->toString() << "\r\n\r\n";
        out << "GS002|thieu cot\r\n";
        out << "GS003|A|0|a@b.c|x|Nam|01/01/2000|Toan|DH|khongphaiso|kn|100000|T2|x|true|abc\r\n";
    }
    Vector<Tutor*> t3 = FileManager::loadTutors();
    CHECK(t3.size() == 2);  // GS001 + GS003 (số sai -> mặc định 0, không ném lỗi)
    CHECK(FileManager::skippedLineCount() == 2);  // one malformed row + one bad numeric row
    CHECK(!FileManager::storageError().empty());  // never overwrite coerced numeric data
    if (t3.size() == 2) {
        CHECK(t3[1]->getYearsOfExperience() == 0 && t3[1]->getCurrentStudents() == 0);
    }

    for (size_t i = 0; i < students.size(); ++i) delete students[i];
    for (size_t i = 0; i < s2.size(); ++i) delete s2[i];
    for (size_t i = 0; i < tutors.size(); ++i) delete tutors[i];
    for (size_t i = 0; i < t2.size(); ++i) delete t2[i];
    for (size_t i = 0; i < t3.size(); ++i) delete t3[i];
    fs::remove_all(dir);
}

static void testAdminLogin() {
    section("Đăng nhập admin (băm mật khẩu)");
    namespace fs = filesystem;
    fs::path dir = fs::temp_directory_path() / "pbl2_test_admin";
    fs::remove_all(dir);
    fs::create_directories(dir);
    FileManager::setDataDirectory(dir.string());

    // Dòng cũ dạng thô vẫn đăng nhập được và được nâng cấp thành dạng băm.
    {
        ofstream out(dir / "admin.txt");
        out << "admin|123456\n";
    }
    CHECK(!FileManager::validateAdminLogin("admin", "sai"));
    CHECK(FileManager::validateAdminLogin("admin", "123456"));
    string content;
    {
        ifstream in(dir / "admin.txt");
        getline(in, content);
    }
    CHECK(content.find("123456") == string::npos);  // không còn mật khẩu thô trong file
    CHECK(content.size() > 64);
    CHECK(FileManager::validateAdminLogin("admin", "123456"));  // vẫn đúng sau khi băm
    CHECK(!FileManager::validateAdminLogin("admin", "12345"));
    CHECK(!FileManager::validateAdminLogin("root", "123456"));

    CHECK(!FileManager::changeAdminPassword("admin", "sai", "matkhaumoi"));
    CHECK(!FileManager::changeAdminPassword("admin", "123456", "123"));  // quá ngắn
    CHECK(FileManager::changeAdminPassword("admin", "123456", "matkhaumoi"));
    CHECK(!FileManager::validateAdminLogin("admin", "123456"));
    CHECK(FileManager::validateAdminLogin("admin", "matkhaumoi"));
    CHECK(!FileManager::changeAdminPassword("admin", "matkhaumoi", "matkhaumoi"));
    CHECK(!FileManager::changeAdminPassword("admin", "matkhaumoi", "bi\nxuongdong"));
    ofstream(dir / "admin.txt") << "admin|salt|gia-tri-bam-loi\n";
    CHECK(!FileManager::validateAdminLogin("admin", "salt"));
    ofstream(dir / "admin.txt") << "admin|123456\nkhac|654321\n";
    CHECK(!FileManager::validateAdminLogin("khac", "654321"));

    fs::remove_all(dir);
}


static TutoringClass makeClass(string id, string student,
                              string tutor, string status = TutoringClass::OPEN,
                              string subject = "Toán Lớp 10",
                              string schedule = "T2,T4", string rate = "150000") {
    return TutoringClass(id, student, tutor, subject, schedule, "01/09/2026",
                         status, rate, "01/09/2026", "01/09/2026");
}

static void testStudentAvailabilityMinimums() {
    section("Nhiều khung rảnh mỗi thứ và trạng thái hết lịch");
    const Vector<string> subjects{"Toán", "Tiếng Anh"};
    const string hours =
        "T2 08:00-10:00,T2 14:00-16:00,T4 08:00-10:00,T4 14:00-16:00";
    CHECK(SubjectUtils::minimumAvailabilityWindows(subjects) == 4);
    CHECK(SubjectUtils::minimumAvailabilityWindows({"Anh", "Tiếng Anh"}) == 2);
    CHECK(ScheduleUtils::validAvailability(hours, false));
    CHECK(!ScheduleUtils::validAvailability(
        "T2 08:00-10:00,T2 09:00-11:00", false));
    CHECK(ScheduleUtils::commonSlots(
        "T2 08:00-10:00,T2 14:00-16:00",
        "T2 09:00-11:00,T2 15:00-17:00").size() == 2);
    // Mỗi thứ chỉ đóng góp một lần, kể cả khi một bên rảnh nhiều khung trong ngày.
    CHECK(MatchingService::calculateScheduleScore(hours, hours) == 20.0);
    CHECK(MatchingService::calculateScheduleScore(hours, "T2 08:00-09:00") == 5.0);
    CHECK(MatchingService::calculateScheduleScore(hours, "T2 08:00-09:00,T2 14:00-15:00") == 5.0);
    CHECK(MatchingService::calculateScheduleScore(hours, "T2 08:00-08:59,T4 14:00-14:59") == 0.0);
    CHECK(MatchingService::calculateScheduleScore("T2 08:00-10:00,T2 14:00-15:00,CN",
                                                 "T2 14:00-15:00,CN 09:00-10:00") == 15.0);

    Student student = makeStudent(subjects, "Hải Châu", hours, "250000");
    Vector<Student*> students{&student};
    Vector<Tutor*> tutors{
        makeTutor("GS901", "Nam", {"Toán"}, 5, "150000",
                  "T2 08:00-10:00,T4 08:00-10:00", {"Hai Chau"})
    };
    auto first = makeClass("LH901", "SV900", "GS901", TutoringClass::OPEN,
                           "Toán", "T2 08:00-10:00");
    auto second = makeClass("LH902", "SV900", "GS902", TutoringClass::OPEN,
                            "Tiếng Anh", "T2 14:00-16:00");
    auto third = makeClass("LH903", "SV900", "GS903", TutoringClass::OPEN,
                           "Toán", "T4 08:00-10:00");
    auto fourth = makeClass("LH904", "SV900", "GS904", TutoringClass::OPEN,
                            "Tiếng Anh", "T4 14:00-16:00");
    Vector<TutoringClass*> classes;
    ClassService service(students, tutors, classes);
    CHECK(service.studentFreeSlots(student).size() == 4);
    CHECK(service.studentState(student) == ClassService::StudentState::NeedsTutor);
    // Cùng học phí và kinh nghiệm, gia sư có lịch tốt hơn phải được xếp trước mã nhỏ.
    auto* lessTime = makeTutor("GS900", "Nam", {"Toán"}, 5, "150000",
                               "T2 08:00-09:00", {"Hai Chau"});
    Vector<Tutor*> ranked{lessTime, tutors[0]};
    auto scores = MatchingService::analyzeForSubjects(student, ranked, {"Toán"}, &service);
    CHECK(scores.eligibleCandidates.size() == 2 && scores.eligibleCandidates[0].tutor == tutors[0] &&
          scores.eligibleCandidates[0].scheduleScore == 20.0 &&
          scores.eligibleCandidates[1].scheduleScore == 5.0);
    delete lessTime;
    classes.push_back(&first);
    auto tutorRemaining = service.tutorFreeSlots(*tutors[0]);
    CHECK(tutorRemaining.size() == 1 && tutorRemaining[0] == "T4 08:00-10:00");
    auto remaining = service.studentFreeSlots(student);
    CHECK(remaining.size() == 3 && remaining[0] == "T2 14:00-16:00" &&
          remaining[1] == "T4 08:00-10:00" && remaining[2] == "T4 14:00-16:00");
    classes.push_back(&second);
    classes.push_back(&third);
    classes.push_back(&fourth);
    CHECK(service.studentFreeSlots(student).empty());
    service.synchronize();
    CHECK(service.studentState(student) == ClassService::StudentState::NoSchedule);
    student.setIsLocked(true);
    CHECK(service.studentState(student) == ClassService::StudentState::Locked);
    student.setIsLocked(false);
    CHECK(service.tutorFreeSlots(*tutors[0]).size() == 1);
    auto fifth = makeClass("LH905", "SV901", "GS901", TutoringClass::OPEN,
                           "Toán", "T4 08:00-10:00");
    classes.push_back(&fifth);
    CHECK(service.tutorFreeSlots(*tutors[0]).empty());
    CHECK(service.tutorBlockReason(*tutors[0]) == "Đã kín lịch dạy.");
    classes.pop_back();
    CHECK(service.tutorFreeSlots(*tutors[0]).size() == 1);
    CHECK(service.tutorBlockReason(*tutors[0]).empty());
    delete tutors[0];
}

static void testClassAudit() {
    section("Đối chiếu liên lớp khi đọc dữ liệu cũ, cảnh báo cả hai mã lớp");
    Student student = makeStudent({"Toán", "Anh"}, "Hải Châu", "T2,T3,T4", "200000");
    Student other = student;
    other.setPersonID("SV901");
    Vector<Student*> students{&student, &other};
    auto* tutorA = makeTutor("GS001", "Nam", {"Toán", "Anh"}, 4, "150000", "T2,T3,T4", {});
    auto* tutorB = makeTutor("GS002", "Nữ", {"Toán", "Anh"}, 4, "150000", "T2,T3,T4", {});
    Vector<Tutor*> tutors{tutorA, tutorB};
    auto first = makeClass("LH001", "SV900", "GS001", TutoringClass::OPEN, "10 - Toán", "T2 08:00-09:00");
    auto second = makeClass("LH002", "SV900", "GS002", TutoringClass::OPEN, "Toán học", "T3");
    Vector<TutoringClass*> classes{&first, &second};
    ClassService service(students, tutors, classes);
    service.synchronize();
    CHECK(service.hasBlockingConflicts() && service.countInvalidClasses() == 2);
    CHECK(service.countDuplicateAssignments() == 0 && service.countInvalidClasses(false) == 0);
    auto warnings = service.classWarnings();
    CHECK(warnings.size() == 2 && warnings["LH001"].find("Trùng môn với lớp LH002") != string::npos);
    CHECK(warnings["LH002"].find("Trùng môn với lớp LH001") != string::npos);

    second.setSubject("10 - Tiếng Anh");
    second.setSchedule("T2 08:59-10:00");
    CHECK(service.classWarnings()["LH001"].find("Trùng lịch học sinh") != string::npos);
    second.setSchedule("T2 09:00-10:00");
    service.synchronize();
    CHECK(service.classWarnings().empty() && !service.hasBlockingConflicts());
    CHECK(service.studentState(student) == ClassService::StudentState::Matched);
    second.setTutorID("GS001");
    CHECK(service.classWarnings()["LH002"].find("Trùng cặp") != string::npos);
    second.setStudentID("SV901");
    CHECK(!service.hasBlockingConflicts());
    second.setSchedule("T2 08:00-09:15");
    CHECK(service.classWarnings()["LH001"].find("Trùng lịch gia sư") != string::npos);

    // Thỏa thuận khác với hồ sơ mới cần đối chiếu nhưng không cản xử lý lớp khác.
    second.setSchedule("T3");
    other.setBudgetPerHour("120000");
    other.setAvailableSchedule("T2");
    other.setNeedSubjects({"Toán"});
    tutorA->setSubjects({"Toán"});
    warnings = service.classWarnings();
    CHECK(!service.hasBlockingConflicts() && service.countInvalidClasses() == 0);
    CHECK(warnings.size() == 1 && warnings["LH002"].find("ngân sách") != string::npos);
    CHECK(warnings["LH002"].find("giờ rảnh của học sinh") != string::npos);
    CHECK(warnings["LH002"].find("đăng ký hiện tại của học sinh") != string::npos);
    CHECK(warnings["LH002"].find("đăng ký dạy đủ môn") != string::npos);

    // Sĩ số tính theo học sinh khác nhau. Chín giờ liền nhau không trùng lịch.
    array<Student, 9> pupils;
    array<TutoringClass, 9> lessons;
    classes.clear();
    students.clear();
    for (int i = 0; i < 9; ++i) {
        pupils[i] = student;
        pupils[i].setPersonID("SV10" + to_string(i));
        lessons[i] = makeClass("LH10" + to_string(i), pupils[i].getPersonID(), "GS001",
            TutoringClass::OPEN, "Toán", "T2 " + to_string(10+i) + ":00-" + to_string(11+i) + ":00");
        students.push_back(&pupils[i]);
        classes.push_back(&lessons[i]);
    }
    service.synchronize();
    CHECK(service.countInvalidClasses() == 9 && service.countInvalidClasses(false) == 0);
    CHECK(service.classWarnings()["LH108"].find("vượt giới hạn") != string::npos);
    classes.pop_back();
    CHECK(service.classWarnings().empty());
    delete tutorA;
    delete tutorB;
}

static void testIncompleteClassEnrollment() {
    section("Lớp thiếu một hồ sơ vẫn hiển thị và giữ lịch trên hồ sơ còn lại");
    auto student = makeStudent({"Toán"}, "Hải Châu", "T2", "200000");
    student.setIsMatched(true);
    unique_ptr<Tutor> tutor(makeTutor("GS900", "Nam", {"Toán", "Anh"}, 4, "150000", "T3,T4,T5", {}));
    Vector<Student*> students{&student};
    Vector<Tutor*> tutors{tutor.get()};
    auto noTutor = makeClass("LH001", "SV900", "GS999", TutoringClass::OPEN, "10 - Toán", "T2");
    auto first = makeClass("LH002", "SV901", "GS900", TutoringClass::OPEN, "10 - Toán", "T3");
    auto second = makeClass("LH003", "SV901", "GS900", TutoringClass::OPEN, "10 - Anh", "T4");
    auto third = makeClass("LH004", "SV902", "GS900", TutoringClass::OPEN, "10 - Toán", "T5");
    Vector<TutoringClass*> classes{&noTutor, &first, &second, &third};
    ClassService service(students, tutors, classes);
    service.synchronize();
    service.synchronize(); // Làm mới lần nữa không được nhân đôi liên kết.
    const auto enrolled = student.getEnrolledClasses();
    CHECK(enrolled.size() == 1 && enrolled[0] == "LH001");
    CHECK(!student.getIsMatched() && service.unmatchedSubjects(student).size() == 1);
    CHECK(!service.hasAssignedSubject("SV900", "Toán") && service.studentFreeSlots(student).empty());
    CHECK(tutor->getTeachingClasses().size() == 3 && service.tutorFreeSlots(*tutor).empty());
    CHECK(tutor->getCurrentStudents() == 2);
    CHECK(tutor->getCurrentStudents() == service.studentCountForTutor("GS900"));
}

static void testAreaAndHourMatching() {
    section("Khu vực, địa chỉ và giờ học");
    CHECK(AreaUtils::names().size() == 8);
    CHECK(AreaUtils::canonical(" QUAN  LIEN CHIEU ") == "Liên Chiểu");
    CHECK(AreaUtils::canonical("Huyện Hòa Vang") == "Hòa Vang");
    CHECK(AreaUtils::canonical("12 đường Thanh Khê").empty());
    double near = AreaUtils::distanceKm("Liên Chiểu", "Thanh Khê");
    double far = AreaUtils::distanceKm("Liên Chiểu", "Ngũ Hành Sơn");
    CHECK(near > 0 && near < far);
    CHECK(AreaUtils::distanceKm("Thanh Khe", "Lien Chieu") == near);
    CHECK(MatchingService::calculateLocationScore("Liên Chiểu", {"Lien Chieu"}) == 10.0);
    CHECK(MatchingService::calculateLocationScore("", {"Thanh Khê"}) == 5.0);
    CHECK(MatchingService::calculateLocationScore("Liên Chiểu", {"không rõ"}) == 5.0);
    CHECK(MatchingService::calculateLocationScore("Liên Chiểu", {"Ngũ Hành Sơn", "Thanh Khê"}) ==
          MatchingService::calculateLocationScore("Liên Chiểu", {"Thanh Khê"}));

    CHECK(ScheduleUtils::valid("T2 18:00-20:00, T4, CN 07:30-09:00"));
    for (auto& invalid : {"T2 8:00-09:00", "T2 18:30-18:30", "T2 20:00-18:00", "CN 12:60-14:00",
                                "T3 07:00-24:00", "T4,T4 12:00-13:00", "CN 09:00-11:00,T8"})
        CHECK(!ScheduleUtils::valid(invalid));
    CHECK(ScheduleUtils::intersects("T2", "T2 18:00-20:00"));
    CHECK(!ScheduleUtils::intersects("T2 16:00-18:00", "T2 18:00-19:00"));
    CHECK(!ScheduleUtils::intersects("T2 16:00-18:00", "T3 16:00-18:00"));
    CHECK(ScheduleUtils::isSubset("T2 18:15-19:15", "T2 18:00-20:00"));
    CHECK(!ScheduleUtils::isSubset("T2 17:45-19:15", "T2 18:00-20:00"));
    CHECK(MatchingService::calculateScheduleScore("T2 18:00-20:00", "T2 19:00-21:00") == 10.0);
    CHECK(MatchingService::calculateScheduleScore("T2 18:00-20:00,CN", "T2 19:00-21:00,T8") == 15.0);
    CHECK(MatchingService::calculateScheduleScore("T2", "T2 19:00-21:00") == 20.0);
    CHECK(MatchingService::calculateScheduleScore("T2 19:00-21:00", "T2") == 20.0);

    Student student = makeStudent({"Toán"}, "Lien Chieu", "T2 18:00-20:00", "200000");
    student.setAddress("12 đường Ngũ Hành Sơn");
    Vector<Tutor*> tutors = {
        makeTutor("GS001", "Nam", {"Toán"}, 5, "150000", "T2 19:00-21:00", {"Ngũ Hành Sơn"}),
        makeTutor("GS002", "Nam", {"Toán"}, 5, "150000", "T2 19:00-21:00", {"Thanh Khê"}),
        makeTutor("GS003", "Nam", {"Toán"}, 5, "150000", "T2 20:00-22:00", {"Liên Chiểu"})
    };
    auto result = MatchingService::analyzeForSubject(student, tutors, "Toan");
    CHECK(result.eligibleCandidates.size() == 2 && result.rejectedBySchedule == 1);
    if (result.eligibleCandidates.size() == 2) {
        auto& first = result.eligibleCandidates[0];
        auto& second = result.eligibleCandidates[1];
        CHECK(first.tutor == tutors[1] && first.locationScore > second.locationScore);
        CHECK(first.totalScore > second.totalScore && first.scheduleScore == 10.0);
    }
    CHECK(!MatchingService::meetsMandatoryRequirements(student, *tutors[2]));
    for (auto* tutor : tutors) delete tutor;
}

static void testTimedBookings() {
    section("Giờ học còn trống, đặt lớp và đọc lại dữ liệu");
    namespace fs = filesystem;
    fs::path dir = fs::temp_directory_path() / "tutorflow_timed_bookings";
    fs::remove_all(dir);
    fs::create_directories(dir);
    FileManager::setDataDirectory(dir.string());
    Student a = makeStudent({"Toán", "Anh"}, "Liên Chiểu", "T2 17:00-21:00,T4", "250000");
    Student b = a;
    b.setPersonID("SV901");
    b.setAddress("123 Tôn Đức Thắng, Hòa Khánh Nam");
    Vector<Student*> students = {&a, &b};
    Vector<Tutor*> tutors = {
        makeTutor("GS001", "Nam", {"Toán"}, 5, "150000", "T2 18:00-21:00,T4", {"Thanh Khê"}),
        makeTutor("GS002", "Nam", {"Anh"}, 3, "150000", "T2 17:00-21:00,T4", {"Hải Châu"})
    };
    tutors[0]->setAddress("12 Hàm Nghi");
    Vector<TutoringClass*> classes;
    ClassService service(students, tutors, classes);
    string error;
    CHECK(!service.create(makeClass("LH001", "SV900", "GS001", TutoringClass::OPEN, "Toán", "T2"), error));
    CHECK(!service.create(makeClass("LH001", "SV900", "GS001", TutoringClass::OPEN, "Toán", "T2 17:30-19:00"), error));
    CHECK(service.create(makeClass("LH001", "SV900", "GS001", TutoringClass::OPEN, "Toán", "T2 18:00-19:00,T4"), error));
    CHECK(!service.create(makeClass("LH002", "SV901", "GS002", TutoringClass::OPEN, "Anh", "T2 20:30-21:00"), error));
    CHECK(service.create(makeClass("LH002", "SV901", "GS002", TutoringClass::OPEN, "Anh", "T2 20:00-21:00"), error));
    auto windows = service.availableSlots(b, *tutors[0]);
    CHECK(windows.size() == 1 && windows[0] == "T2 19:00-20:00");
    auto partial = MatchingService::analyzeForSubjects(b, tutors, {"Toán"}, &service);
    CHECK(partial.eligibleCandidates.size() == 1 &&
          partial.eligibleCandidates[0].freeSchedule == "T2 19:00-20:00" &&
          partial.eligibleCandidates[0].scheduleScore == 2.5);
    auto assignment = makeClass("LH003", "SV901", "GS001", TutoringClass::OPEN, "Toán", "T2 18:30-19:30");
    CHECK(!service.create(assignment, error) && error.find("trùng giờ") != string::npos);
    assignment.setSchedule("T2 19:00-20:00");
    CHECK(service.create(assignment, error));
    CHECK(service.availableSlots(b, *tutors[0]).empty());
    auto full = MatchingService::analyzeForSubjects(b, tutors, {"Toán"}, &service);
    CHECK(full.eligibleCandidates.empty());
    auto ownHours = service.availableSlots(b, *tutors[0], "LH003");
    CHECK(ownHours.size() == 1 && ownHours[0] == "T2 19:00-20:00");
    auto edit = *classes[2];
    edit.setSchedule("T2 19:30-20:45");
    CHECK(!service.update("LH003", edit, error) && error.find("trùng giờ") != string::npos);
    CHECK(classes[2]->getSchedule() == assignment.getSchedule());
    CHECK(service.countInvalidClasses() == 0);

    auto loadedStudents = FileManager::loadStudents();
    auto loadedTutors = FileManager::loadTutors();
    auto loadedClasses = FileManager::loadClasses();
    CHECK(FileManager::storageError().empty());
    CHECK(loadedStudents.size() == 2 && loadedStudents[1]->getArea() == "Liên Chiểu" &&
          loadedStudents[1]->getAddress() == b.getAddress() && loadedStudents[1]->getAvailableSchedule() == b.getAvailableSchedule());
    CHECK(loadedTutors.size() == 2 && loadedTutors[0]->getTeachingAreas().size() == 1 &&
          loadedTutors[0]->getTeachingAreas()[0] == "Thanh Khê" && loadedTutors[0]->getAddress() == "12 Hàm Nghi" &&
          loadedTutors[0]->getAvailability() == "T2 18:00-21:00,T4");
    CHECK(loadedClasses.size() == 3 && loadedClasses[2]->getSchedule() == assignment.getSchedule());
    for (auto* item : loadedStudents) delete item;
    for (auto* item : loadedTutors) delete item;
    for (auto* item : loadedClasses) delete item;
    for (auto* item : tutors) delete item;
    for (auto* item : classes) delete item;
    fs::remove_all(dir);
}

// A user may reject rank #1 and choose any later eligible tutor.
// This verifies descending ranking and creation for the explicitly selected row.
static void testRankedCandidateChoice() {
    section("Matching: ranked list and choose a non-top tutor");
    namespace fs = filesystem;
    fs::path dir = fs::temp_directory_path() / "pbl2_test_ranked_choice";
    fs::remove_all(dir);
    fs::create_directories(dir);
    FileManager::setDataDirectory(dir.string());

    Vector<Student*> students;
    auto* student = new Student(makeStudent({"Toán"}, "Hai Chau", "T2,T4", "250000"));
    student->setPersonID("SV123");
    students.push_back(student);
    Vector<Tutor*> tutors;
    tutors.push_back(makeTutor("GS901", "Nam", {"Toán"}, 12, "150000", "T2,T4", {"Hai Chau"}));
    tutors.push_back(makeTutor("GS902", "Nam", {"Toán"}, 4, "170000", "T2,T4", {"Hai Chau"}));
    tutors.push_back(makeTutor("GS903", "Nam", {"Toán"}, 2, "190000", "T2,T4", {"Hai Chau"}));
    tutors.push_back(makeTutor("GS904", "Nam", {"Hóa"}, 10, "120000", "T2,T4", {"Hai Chau"}));
    Vector<TutoringClass*> classes;
    ClassService service(students, tutors, classes);
    service.synchronize();

    Vector<MatchResult> candidates = MatchingService::matchStudentsToTutors(*student, tutors);
    CHECK(candidates.size() == 3);  // ineligible subject is excluded
    if (candidates.size() >= 3) {
        CHECK(candidates[0].totalScore >= candidates[1].totalScore);
        CHECK(candidates[1].totalScore >= candidates[2].totalScore);
        CHECK(candidates[0].tutor != candidates[1].tutor);
        CHECK(candidates[1].tutor->getPersonID() == "GS902");

        // Simulate UI selection of the SECOND row instead of the default top.
        Tutor* chosen = candidates[1].tutor;
        string error;
        CHECK(MatchingService::meetsMandatoryRequirements(*student, *chosen));
        CHECK(service.create(makeClass("LH901", student->getPersonID(),
                                       chosen->getPersonID(), TutoringClass::OPEN, "Toán Lớp 10",
                                       "T2", chosen->getRatePerHour()), error));
        CHECK(service.isAssignedTo("SV123", "GS902"));
        CHECK(!service.isAssignedTo("SV123", "GS901"));
        CHECK(student->getIsMatched());
        CHECK(chosen->getCurrentStudents() == 1);
        CHECK(tutors[0]->getCurrentStudents() == 0);
        CHECK(!service.create(makeClass("LH902", "SV123", "GS901"), error));
    }
    for (size_t i = 0; i < students.size(); ++i) delete students[i];
    for (size_t i = 0; i < tutors.size(); ++i) delete tutors[i];
    for (size_t i = 0; i < classes.size(); ++i) delete classes[i];
    fs::remove_all(dir);
}

static void testClassBusinessLogic() {
    section("ClassService: vòng đời lớp và đồng bộ dữ liệu");
    namespace fs = filesystem;
    fs::path dir = fs::temp_directory_path() / "pbl2_test_class_logic";
    fs::remove_all(dir);
    fs::create_directories(dir);
    FileManager::setDataDirectory(dir.string());

    Vector<Student*> students;
    auto* first = new Student(makeStudent({"Toán"}, "Hai Chau", "T2,T4", "200000"));
    first->setPersonID("SV001");
    students.push_back(first);
    auto* second = new Student(makeStudent({"Toán"}, "Hai Chau", "T2,T4", "200000"));
    second->setPersonID("SV002");
    students.push_back(second);
    Vector<Tutor*> tutors;
    tutors.push_back(makeTutor("GS001", "Nam", {"Toan"}, 5, "150000", "T2,T4", {"Hai Chau"}));
    tutors.push_back(makeTutor("GS002", "Nam", {"Toan"}, 5, "150000", "T2,T4", {"Hai Chau"}));
    Vector<TutoringClass*> classes;
    ClassService service(students, tutors, classes);
    string error;

    // Labels from older files are accepted only when importing data.
    CHECK(!service.create(makeClass("LH001", "SV001", "GS001", "Hoàn thành"), error));
    CHECK(!service.create(makeClass("LH001", "SV001", "GS001", "Đã khóa"), error));
    CHECK(!service.create(makeClass("LH001", "SV001", "GS001", TutoringClass::OPEN, "Toán", ""), error));
    CHECK(!service.create(makeClass("LH001", "SV001", "GS001", "Chờ xếp lịch"), error));
    CHECK(!service.create(makeClass("LH001", "SV001", "GS001", "Đang học"), error));
    CHECK(classes.empty() && !first->getIsMatched());
    CHECK(tutors[0]->getCurrentStudents() == 0);
    CHECK(service.canDeleteStudent("SV001"));
    CHECK(service.nextClassId() == "LH001");
    CHECK(!service.create(makeClass("LHbad", "missing", "GS001"), error));
    CHECK(!service.create(makeClass("LH002", "SV002", "missing"), error));
    CHECK(!service.create(makeClass("LH002", "SV002", "", TutoringClass::OPEN), error));
    CHECK(!service.create(makeClass("LH002", "SV002", "GS001", "Cần gia sư"), error));
    CHECK(!service.create(makeClass("LH002", "SV002", "GS001", TutoringClass::OPEN, "Hóa Lớp 10"), error));
    CHECK(!service.create(makeClass("LH002", "SV002", "GS001", TutoringClass::OPEN, "Toán Lớp 10", "T3"), error));
    CHECK(!service.create(makeClass("LH002", "SV002", "GS001", TutoringClass::OPEN, "Toán Lớp 10", "T2", "300000"), error));
    CHECK(classes.empty() && !first->getIsMatched());

    auto assigned = makeClass("LH001", "SV001", "GS001", TutoringClass::OPEN, "Toán", "T2");
    auto early = assigned;
    early.setStartDate("31/08/2026");
    CHECK(!service.create(early, error));
    CHECK(!service.update("LH001", assigned, error));
    CHECK(service.create(assigned, error));
    {
        ContractService ledger(students, tutors, classes);
        auto* issued = ledger.forClass("LH001");
        CHECK(issued && issued->id == "CTC1" && issued->active);
    }
    auto originalClass = *classes[0];
    auto future = originalClass;
    future.setStartDate("31/12/2100");
    CHECK(!service.update("LH001", future, error)); // Hợp đồng đã được lập khi tạo lớp.
    CHECK(classes[0]->getStartDate() == originalClass.getStartDate());
    future.setStatus("Hoàn thành");
    CHECK(!service.update("LH001", future, error));
    CHECK(service.update("LH001", originalClass, error));
    CHECK(!service.create(makeClass("LH001", "SV002", "GS002"), error)); // duplicate ID
    CHECK(classes.size() == 1 && classes[0]->getCreatedAt() == assigned.getCreatedAt());
    CHECK(!service.canDeleteStudent("SV001"));
    CHECK(service.countBrokenReferences() == 0);
    CHECK(first->getIsMatched() && tutors[0]->getCurrentStudents() == 1);
    CHECK(first->getEnrolledClasses().size() == 1 && tutors[0]->getTeachingClasses().size() == 1);
    CHECK(service.isAssignedTo("SV001", "GS001"));
    CHECK(!service.canDeleteTutor("GS001"));

    // Exact pair cannot be assigned twice; different student may use same tutor.
    CHECK(!service.create(makeClass("LH002", "SV001", "GS001"), error));
    CHECK(service.create(makeClass("LH002", "SV002", "GS001", TutoringClass::OPEN, "Toán Lớp 10", "T4"), error));
    CHECK(tutors[0]->getCurrentStudents() == 2);
    CHECK(second->getIsMatched());

    // Edits must not bypass matching or change the price or selected subjects.
    TutoringClass reassigned = *classes[1];
    reassigned.setTutorID("GS002");
    CHECK(!service.update("LH002", reassigned, error));
    reassigned = *classes[1]; reassigned.setStudentID("SV001");
    CHECK(!service.update("LH002", reassigned, error));
    reassigned = *classes[1]; reassigned.setRatePerHour("100000");
    CHECK(!service.update("LH002", reassigned, error));
    reassigned = *classes[1]; reassigned.setSubject("Lý");
    CHECK(!service.update("LH002", reassigned, error));
    reassigned = *classes[1];
    CHECK(tutors[0]->getCurrentStudents() == 2 && tutors[1]->getCurrentStudents() == 0);
    CHECK(second->getIsMatched());
    CHECK(service.isAssignedTo("SV002", "GS001"));

    reassigned.setStatus("Chờ xếp lịch");
    CHECK(!service.update("LH002", reassigned, error));
    CHECK(classes[1]->getStatus() == TutoringClass::OPEN);
    // Không thể khóa lớp bằng cách đổi trường trạng thái trong màn hình sửa.
    reassigned.setStatus("Hoàn thành");
    CHECK(!service.update("LH002", reassigned, error));
    reassigned.setStatus("Đã khóa");
    CHECK(!service.update("LH002", reassigned, error));
    reassigned = *classes[1];
    reassigned.setSchedule("T2"); // Trùng lịch gia sư với LH001.
    CHECK(!service.update("LH002", reassigned, error));
    reassigned = *classes[1];
    CHECK(service.lockClass("LH002", error));
    CHECK(classes.size() == 1 && !service.isAssignedTo("SV002", "GS001"));
    CHECK(tutors[0]->getCurrentStudents() == 1 && !second->getIsMatched());
    CHECK(!service.update("LH002", reassigned, error));
    reassigned.setStartDate("02/09/2026");
    CHECK(!service.update("LH002", reassigned, error));
    reassigned.setSchedule("T4 18:00-19:00");
    CHECK(!service.update("LH002", reassigned, error));
    auto locked = FileManager::lockedClasses();
    CHECK(locked.size() == 1 && locked[0].getClassID() == "LH002" &&
          locked[0].getStartDate() == "01/09/2026" && locked[0].getSchedule() == "T4");
    CHECK(!service.canDeleteTutor("GS001")); // LH001 vẫn đang mở.

    // Lớp đã khóa vẫn tham chiếu HS/GS nên không cho xóa hồ sơ còn liên kết.
    CHECK(service.lockClass("LH001", error));
    CHECK(!first->getIsMatched());
    CHECK(tutors[0]->getCurrentStudents() == 0);
    CHECK(!service.canDeleteStudent("SV001") && service.canDeleteTutor("GS002"));
    CHECK(!service.canDeleteTutor("GS001") && !service.canDeleteStudent("SV002"));
    CHECK(!service.lockClass("LH001", error));

    // Files agree with derived state after a successful transaction.
    auto loadedStudents = FileManager::loadStudents();
    auto loadedTutors = FileManager::loadTutors();
    auto loadedClasses = FileManager::loadClasses();
    CHECK(loadedStudents.size() == 2 && loadedTutors.size() == 2 && loadedClasses.empty());
    CHECK(FileManager::lockedClasses().size() == 2);
    if (loadedStudents.size() == 2 && loadedTutors.size() == 2) {
        CHECK(!loadedStudents[0]->getIsMatched() && !loadedStudents[1]->getIsMatched());
        CHECK(loadedTutors[0]->getCurrentStudents() == 0 && loadedTutors[1]->getCurrentStudents() == 0);
    }

    for (size_t i = 0; i < loadedStudents.size(); ++i) delete loadedStudents[i];
    for (size_t i = 0; i < loadedTutors.size(); ++i) delete loadedTutors[i];
    for (size_t i = 0; i < loadedClasses.size(); ++i) delete loadedClasses[i];
    for (size_t i = 0; i < students.size(); ++i) delete students[i];
    for (size_t i = 0; i < tutors.size(); ++i) delete tutors[i];
    for (size_t i = 0; i < classes.size(); ++i) delete classes[i];
    fs::remove_all(dir);
}

static void testClassCapacityAndRollback() {
    section("ClassService: giới hạn sức chứa và rollback khi lưu lỗi");
    namespace fs = filesystem;
    fs::path dir = fs::temp_directory_path() / "pbl2_test_capacity_logic";
    fs::remove_all(dir);
    fs::create_directories(dir);
    FileManager::setDataDirectory(dir.string());
    Vector<Student*> students;
    Vector<Tutor*> tutors;
    Vector<TutoringClass*> classes;
    tutors.push_back(makeTutor("GS001", "Nam", {"Toan"}, 3, "150000", "T2,T4", {"Hai Chau"}));
    for (int i = 0; i < MatchingService::kMaxStudentsPerTutor + 1; ++i) {
        auto* student = new Student(makeStudent({"Toán"}, "Hai Chau", "T2,T4", "200000"));
        student->setPersonID("SV" + to_string(i + 1));
        students.push_back(student);
    }
    ClassService service(students, tutors, classes);
    string error;
    for (int i = 0; i < MatchingService::kMaxStudentsPerTutor; ++i) {
        string day = "T2 " + to_string(10 + i) + ":00-" + to_string(11 + i) + ":00";
        CHECK(service.create(makeClass("LH" + to_string(i + 1), "SV" + to_string(i + 1),
                                        "GS001", TutoringClass::OPEN, "Toán Lớp 10", day), error));
    }
    CHECK(tutors[0]->getCurrentStudents() == MatchingService::kMaxStudentsPerTutor);
    CHECK(!service.canReceiveStudents(*tutors[0]));
    CHECK(!service.tutorBlockReason(*tutors[0]).empty());
    auto extra = makeClass("LH99", "SV9", "GS001", TutoringClass::OPEN, "Toán Lớp 10", "T4");
    CHECK(!service.create(extra, error));
    extra.setTutorConsent("confirmed");
    CHECK(!service.create(extra, error));
    CHECK(tutors[0]->getCurrentStudents() == MatchingService::kMaxStudentsPerTutor);
    CHECK(classes.size() == MatchingService::kMaxStudentsPerTutor);
    tutors[0]->setCurrentStudents(0); // stale cached count must not permit overload
    CHECK(!service.create(extra, error));
    service.synchronize();
    CHECK(service.lockClass("LH1", error));
    CHECK(service.canReceiveStudents(*tutors[0]));
    CHECK(service.create(extra, error));
    CHECK(!service.canReceiveStudents(*tutors[0]));
    // Không cho mở lại lớp cũ nếu gia sư đã đạt tối đa 8 học sinh.
    CHECK(!service.unlockClass("LH1", error));
    CHECK(!service.isAssignedTo("SV1", "GS001") && classes.size() == MatchingService::kMaxStudentsPerTutor);
    CHECK(tutors[0]->getCurrentStudents() == MatchingService::kMaxStudentsPerTutor);
    CHECK(!service.canReceiveStudents(*tutors[0]));
    CHECK(service.lockClass("LH2", error));
    CHECK(tutors[0]->getCurrentStudents() == MatchingService::kMaxStudentsPerTutor - 1);
    CHECK(service.unlockClass("LH1", error));
    CHECK(service.isAssignedTo("SV1", "GS001") && classes.size() == MatchingService::kMaxStudentsPerTutor);
    CHECK(tutors[0]->getCurrentStudents() == MatchingService::kMaxStudentsPerTutor);
    CHECK(service.lockClass("LH1", error));
    CHECK(service.create(makeClass("LH98", "SV1", "GS001", TutoringClass::OPEN, "Toán Lớp 10", "T2 10:00-11:00"), error));

    // Simulate an unwritable/missing destination and verify no in-memory class
    // or workload is changed after the failed transaction.
    size_t beforeCount = classes.size();
    int beforeStudents = tutors[0]->getCurrentStudents();
    FileManager::setDataDirectory((dir / "missing" / "subdir").string());
    CHECK(!service.lockClass("LH99", error));
    CHECK(classes.size() == beforeCount);
    CHECK(tutors[0]->getCurrentStudents() == beforeStudents);
    CHECK(service.isAssignedTo("SV9", "GS001"));
    FileManager::setDataDirectory(dir.string());
    auto saved = FileManager::loadClasses();
    CHECK(saved.size() == beforeCount);
    for (size_t i = 0; i < saved.size(); ++i) delete saved[i];
    for (size_t i = 0; i < students.size(); ++i) delete students[i];
    for (size_t i = 0; i < tutors.size(); ++i) delete tutors[i];
    for (size_t i = 0; i < classes.size(); ++i) delete classes[i];
    fs::remove_all(dir);
}


static void testSubjectRegistrationAndMatching() {
    section("Đăng ký môn -> ghép theo môn -> nhiều lớp -> khóa lớp");
    namespace fs = filesystem;
    fs::path dir = fs::temp_directory_path() / "pbl2_test_multi_subject";
    fs::remove_all(dir);
    fs::create_directories(dir);
    FileManager::setDataDirectory(dir.string());

    Vector<Student*> students;
    auto* s = new Student(makeStudent({"Toán", "Anh"}, "Hải Châu", "T2,T4", "250000"));
    s->setPersonID("SV001");
    CHECK(s->getRegisteredSubjects().size() == 2);
    s->registerSubject(" toan ");
    CHECK(s->getRegisteredSubjects().size() == 2); // trim/normalize; no duplicated subject
    CHECK(s->unregisterSubject("ANH"));
    CHECK(s->getRegisteredSubjects().size() == 1);
    s->registerSubject("Anh");
    CHECK(s->getRegisteredSubjects().size() == 2);
    students.push_back(s);

    Vector<Tutor*> tutors;
    tutors.push_back(makeTutor("GS001", "Nam", {"Toán"}, 3, "150000", "T2,T4", {"Hải Châu"}));
    tutors.push_back(makeTutor("GS002", "Nữ", {"Anh"}, 5, "200000", "T2,T4", {"Hải Châu"}));
    tutors.push_back(makeTutor("GS003", "Nam", {"Toan"}, 7, "150000", "T2,T4", {"Hải Châu"}));
    Vector<TutoringClass*> classes;
    ClassService service(students, tutors, classes);
    string error;

    CHECK(MatchingService::matchStudentsToTutors(*s, tutors).empty());  // API cũ: đòi đủ cả hai môn

    // API dùng cho UI mới: tìm theo môn, KHÔNG loại gia sư chỉ vì không dạy môn còn lại.
    Vector<MatchResult> mathMatches = MatchingService::matchForSubject(*s, tutors, "Toán");
    CHECK(mathMatches.size() == 2);  // GS001 và GS003 chỉ dạy Toán, vẫn được đề xuất
    if (mathMatches.size() == 2) {
        CHECK(mathMatches[0].tutor->getPersonID() == "GS003");  // kinh nghiệm cao hơn
        CHECK(mathMatches[0].subjectCoverage == 1.0);
        CHECK(mathMatches[1].subjectCoverage == 1.0);
    }
    Vector<MatchResult> englishMatches = MatchingService::matchForSubject(*s, tutors, "Anh");
    CHECK(englishMatches.size() == 1);
    if (englishMatches.size() == 1) CHECK(englishMatches[0].tutor->getPersonID() == "GS002");
    CHECK(MatchingService::matchForSubject(*s, tutors, "toán học").size() == 2); // tên môn tương đương
    CHECK(MatchingService::matchForSubject(*s, tutors, "Hóa").empty()); // môn chưa đăng ký
    CHECK(MatchingService::matchForSubject(*s, tutors, "").empty());
    CHECK(s->getNeedSubjects().size() == 2);  // không làm thay đổi hồ sơ học sinh

    Student diagnosticStudent = makeStudent({"Toán"}, "Hải Châu", "T2,T4", "250000");
    Vector<Tutor*> diagnosticTutors = {
        makeTutor("GS101", "Nam", {"Toán"}, 4, "150000", "T2", {"Hải Châu"}),
        makeTutor("GS102", "Nam", {"Toán"}, 4, "300000", "T2", {"Hải Châu"}),
        makeTutor("GS103", "Nam", {"Toán"}, 4, "150000", "T5", {"Hải Châu"}),
        makeTutor("GS104", "Nam", {"Toán"}, 4, "150000", "T2", {"Hải Châu"}, 0, false),
        makeTutor("GS105", "Nam", {"Toán"}, 4, "150000", "T2", {"Hải Châu"},
                  MatchingService::kMaxStudentsPerTutor),
        makeTutor("GS106", "Nam", {"Toán"}, 4, "300000", "T5", {"Hải Châu"}, 0, false),
        makeTutor("GS107", "Nam", {"Anh"}, 4, "150000", "T2", {"Hải Châu"})
    };
    MatchAnalysis analysis =
        MatchingService::analyzeForSubject(diagnosticStudent, diagnosticTutors, "Toán");
    CHECK(analysis.eligibleCandidates.size() == 1);
    CHECK(analysis.eligibleCandidates.size() == 1 && analysis.eligibleCandidates[0].tutor == diagnosticTutors[0]);
    CHECK(analysis.rejectedByPrice == 2);
    CHECK(analysis.rejectedBySchedule == 2);
    CHECK(analysis.rejectedByAvailability == 2);
    CHECK(analysis.rejectedByCapacity == 1);
    CHECK(analysis.rejectedBySubject == 1);
    for (size_t i = 1; i < diagnosticTutors.size(); ++i)
        CHECK(!MatchingService::meetsRequirementsForSubject(diagnosticStudent, *diagnosticTutors[i], "Toán"));

    Vector<string> multiSubjects = {"Toán", "Anh"};
    Vector<Tutor*> multiSubjectTutors = {
        makeTutor("GS108", "Nam", {"Toán", "Anh"}, 6, "200000", "T2,T4", {"Hải Châu"}),
        makeTutor("GS109", "Nữ", {"Toán"}, 6, "200000", "T2,T4", {"Hải Châu"})
    };
    MatchAnalysis multiSubjectAnalysis =
        MatchingService::analyzeForSubjects(*s, multiSubjectTutors, multiSubjects);
    CHECK(multiSubjectAnalysis.eligibleCandidates.size() == 1);
    CHECK(multiSubjectAnalysis.rejectedBySubject == 1);
    CHECK(MatchingService::meetsRequirementsForSubjects(*s, *multiSubjectTutors[0],
                                                        multiSubjects));
    CHECK(!MatchingService::meetsRequirementsForSubjects(*s, *multiSubjectTutors[1],
                                                         multiSubjects));
    CHECK(MatchingService::analyzeForSubjects(*s, multiSubjectTutors,
                                              Vector<string>{"Toán"}).eligibleCandidates.size() == 2);

    CHECK(MatchingService::meetsRequirementsForSubject(*s, *tutors[0], "Toán"));
    CHECK(!MatchingService::meetsRequirementsForSubject(*s, *tutors[0], "Anh"));
    CHECK(!MatchingService::meetsRequirementsForSubject(*s, *tutors[0], "Hóa"));
    CHECK(!MatchingService::meetsRequirementsForSubject(*s, *tutors[0], ""));

    Student mathRequest = *s;
    mathRequest.setNeedSubjects({"Toan"});
    CHECK(MatchingService::matchStudentsToTutors(mathRequest, tutors).size() == 2);
    Student englishRequest = *s;
    englishRequest.setNeedSubjects({"Anh"});
    CHECK(MatchingService::matchStudentsToTutors(englishRequest, tutors).size() == 1);
    auto checkMatched = [&](bool expected) {
        CHECK(s->getIsMatched() == expected);
        auto saved = FileManager::loadStudents();
        CHECK(saved.size() == 1 && saved[0]->getIsMatched() == expected);
        for (auto* item : saved) delete item;
    };
    CHECK(!service.create(makeClass("LH00", "SV001", "", "Cần gia sư", "Sinh Lớp 10"), error));
    CHECK(service.create(makeClass("LH01", "SV001", "GS001", TutoringClass::OPEN, "Toán Lớp 10", "T2"), error));
    checkMatched(false);
    auto partial = service.unmatchedSubjects(*s);
    CHECK(partial.size() == 1 && partial[0] == "Anh");
    CHECK(service.hasAssignedSubject("SV001", "toan"));
    CHECK(!service.hasAssignedSubject("SV001", "anh"));
    CHECK(!service.create(makeClass("LH03", "SV001", "GS003", TutoringClass::OPEN, "Toán Lớp 10"), error));
    CHECK(service.create(makeClass("LH02", "SV001", "GS002", TutoringClass::OPEN, "Anh Lớp 10", "T4", "200000"), error));
    checkMatched(true);
    CHECK(service.unmatchedSubjects(*s).empty());
    CHECK(s->getEnrolledClasses().size() == 2);
    CHECK(tutors[0]->getCurrentStudents() == 1 && tutors[1]->getCurrentStudents() == 1);
    CHECK(service.hasAssignedSubject("SV001", "anh"));

    Student expanded = *s;
    expanded.setNeedSubjects({"Toán học", "Vật lý", "Tiếng Anh", "Hóa học"});
    CHECK(service.updateStudent(*s, expanded, error));
    checkMatched(false);
    auto newlyNeeded = service.unmatchedSubjects(*s);
    CHECK(newlyNeeded.size() == 2 && newlyNeeded[0] == "Vật lý" && newlyNeeded[1] == "Hóa học");
    expanded.setNeedSubjects({"Toán", "Anh"});
    CHECK(service.updateStudent(*s, expanded, error));
    checkMatched(true);

    CHECK(service.lockClass("LH01", error));
    checkMatched(false);
    CHECK(s->getEnrolledClasses().size() == 1 && service.hasAssignedSubject("SV001", "Anh"));
    auto remaining = service.unmatchedSubjects(*s);
    CHECK(remaining.size() == 1 && remaining[0] == "Toán");
    CHECK(tutors[0]->getCurrentStudents() == 0 && tutors[1]->getCurrentStudents() == 1);
    CHECK(service.lockClass("LH02", error));
    checkMatched(false);
    CHECK(service.unmatchedSubjects(*s).size() == 2);
    CHECK(tutors[0]->getCurrentStudents() == 0 && tutors[1]->getCurrentStudents() == 0);
    CHECK(!service.hasAssignedSubject("SV001", "toan"));
    CHECK(classes.empty() && !service.canDeleteStudent("SV001"));
    CHECK(FileManager::lockedClasses().size() == 2);

    for (size_t i = 0; i < students.size(); ++i) delete students[i];
    for (size_t i = 0; i < tutors.size(); ++i) delete tutors[i];
    for (size_t i = 0; i < diagnosticTutors.size(); ++i) delete diagnosticTutors[i];
    for (size_t i = 0; i < multiSubjectTutors.size(); ++i) delete multiSubjectTutors[i];
    for (size_t i = 0; i < classes.size(); ++i) delete classes[i];
    fs::remove_all(dir);
}

static void testTutorReadiness() {
    section("Trạng thái nhận lớp theo hồ sơ, lịch bận và lựa chọn của quản trị viên");
    namespace fs = filesystem;
    auto dir = fs::temp_directory_path() / "tutorflow_tutor_readiness";
    fs::remove_all(dir);
    fs::create_directories(dir);
    FileManager::setDataDirectory(dir.string());

    auto early = makeStudent({"Toán"}, "", "T2 18:00-19:00", "200000");
    auto sameTime = early;
    sameTime.setPersonID("SV901");
    auto later = early;
    later.setPersonID("SV902");
    later.setAvailableSchedule("T2 19:00-20:00");
    auto incomplete = makeStudent({}, "", "T2", "0");
    incomplete.setPersonID("SV903");
    incomplete.setIsMatched(true);
    Vector<Student*> students{&early, &sameTime, &later, &incomplete};
    auto* tutor = makeTutor("GS1", "Nam", {"Toán"}, 3, "150000", "T2 18:00-20:00", {});
    Vector<Tutor*> tutors{tutor};
    Vector<TutoringClass*> classes;
    ClassService service(students, tutors, classes);
    service.synchronize();
    CHECK(!incomplete.getIsMatched() && service.unmatchedSubjects(incomplete).empty());
    CHECK(service.canReceiveStudents(*tutor) && service.tutorBlockReason(*tutor).empty());
    auto blocked = [&](Tutor profile) {
        CHECK(!service.canReceiveStudents(profile) && !service.tutorBlockReason(profile).empty());
        CHECK(!MatchingService::meetsRequirementsForSubject(early, profile, "Toán"));
    };
    Tutor draft = *tutor;
    draft.setTeachingGrades({}); blocked(draft);
    draft = *tutor; draft.setSubjects({}); blocked(draft);
    draft = *tutor; draft.setRatePerHour("0"); blocked(draft);
    draft = *tutor; draft.setAvailability(""); blocked(draft);
    draft = *tutor; draft.setIsAvailable(false); blocked(draft);

    string error;
    CHECK(service.create(makeClass("LH1", "SV900", "GS1", TutoringClass::OPEN, "Toán", "T2 18:00-19:00"), error));
    CHECK(service.canReceiveStudents(*tutor));
    CHECK(MatchingService::analyzeForSubjects(sameTime, tutors, {"Toán"}, &service).eligibleCandidates.empty());
    CHECK(MatchingService::analyzeForSubjects(later, tutors, {"Toán"}, &service).eligibleCandidates.size() == 1);
    CHECK(service.create(makeClass("LH2", "SV902", "GS1", TutoringClass::OPEN, "Toán", "T2 19:00-20:00"), error));
    CHECK(later.getIsMatched() && !service.canReceiveStudents(*tutor));
    CHECK(tutor->getIsAvailable() && !service.tutorBlockReason(*tutor).empty());
    auto checkStoredIntent = [&](bool open, int count) {
        auto saved = FileManager::loadTutors();
        CHECK(saved.size() == 1 && saved[0]->getIsAvailable() == open && saved[0]->getCurrentStudents() == count);
        for (auto* item : saved) delete item;
    };
    checkStoredIntent(true, 2);
    draft = *tutor;
    draft.setIsAvailable(false);
    CHECK(service.updateTutor(*tutor, draft, error));
    CHECK(service.lockClass("LH2", error));
    CHECK(!service.canReceiveStudents(*tutor) && !later.getIsMatched());
    checkStoredIntent(false, 1);
    draft.setIsAvailable(true);
    draft.setAvailability("T2");
    CHECK(service.updateTutor(*tutor, draft, error));
    CHECK(service.canReceiveStudents(*tutor));
    checkStoredIntent(true, 1);
    auto flexible = early;
    flexible.setAvailableSchedule("T2");
    CHECK(service.updateStudent(early, flexible, error));
    auto wholeDay = *classes[0];
    wholeDay.setSchedule("T2");
    CHECK(service.update("LH1", wholeDay, error));
    CHECK(!service.canReceiveStudents(*tutor));
    CHECK(service.lockClass("LH1", error));
    CHECK(service.canReceiveStudents(*tutor) && !early.getIsMatched());
    checkStoredIntent(true, 0);
    for (auto* item : classes) delete item;
    delete tutor;
    fs::remove_all(dir);
}

static void testClassStatusMigration() {
    section("Chuyển lớp hoàn thành sang danh sách khóa và lưu trữ yêu cầu tìm gia sư cũ");
    namespace fs = filesystem;
    auto dir = fs::temp_directory_path() / "tutorflow_two_class_statuses";
    fs::remove_all(dir);
    fs::create_directories(dir);
    FileManager::setDataDirectory(dir.string());
    auto student = makeStudent({"Toán", "Tiếng Anh"}, "", "T2,T4", "200000");
    Vector<Student*> students{&student};
    Vector<Tutor*> tutors{
        makeTutor("GS1", "Nam", {"Toán"}, 3, "150000", "T2,T4", {}),
        makeTutor("GS2", "Nữ", {"Anh"}, 3, "150000", "T4", {})
    };
    FileManager::saveStudents(students);
    FileManager::saveTutors(tutors);
    string request = "LH009|SV900||10 - Anh|T4|01/09/2026|Cần gia sư|150000|01/09/2026|01/09/2026|10||\r\n";
    string original =
        "LH001|SV900|GS1|10 - Toán||01/09/2026|Chờ xếp lịch|150000|01/09/2026|01/09/2026|10||\r\n"
        "LH002|SV900|GS2|10 - Anh|T4|01/09/2026|Hoàn thành|150000|01/09/2026|01/09/2026|10||\r\n" + request;
    auto path = dir / "class.txt";
    auto archive = dir / "archive" / "class_before_two_states.txt";
    auto contents = [](fs::path file) {
        ifstream in(file, ios::binary);
        return string((istreambuf_iterator<char>(in)), istreambuf_iterator<char>());
    };
    { ofstream out(path, ios::binary); out << original; }
    auto classes = FileManager::loadClasses();
    CHECK(FileManager::storageError().empty() && FileManager::skippedLineCount() == 0);
    CHECK(contents(path) == original && !fs::exists(archive));
    ClassService service(students, tutors, classes);
    service.synchronize();
    CHECK(classes.size() == 1 && service.countInvalidClasses() == 0);
    auto locked = FileManager::lockedClasses();
    CHECK(locked.size() == 1 && locked[0].getClassID() == "LH002" &&
          locked[0].getStatus() == TutoringClass::OPEN);
    CHECK(!student.getIsMatched() && service.unmatchedSubjects(student).size() == 1);
    CHECK(!service.hasAssignedSubject("SV900", "Anh"));
    CHECK(service.isAssignedTo("SV900", "GS1") && !service.isAssignedTo("SV900", "GS2"));
    CHECK(tutors[0]->getCurrentStudents() == 1 && tutors[1]->getCurrentStudents() == 0);
    CHECK(service.nextClassId() == "LH010");
    string error;
    auto english = makeClass("LH009", "SV900", "GS2", TutoringClass::OPEN, "Anh", "T4");
    CHECK(!service.create(english, error));
    if (classes.size() == 1) {
        CHECK(classes[0]->getStatus() == TutoringClass::OPEN && classes[0]->getSchedule().empty());
        auto revised = *classes[0];
        revised.setUpdatedAt("02/09/2026");
        // A failed archive must leave the class file and in-memory edit intact.
        { ofstream blocked(dir / "archive"); blocked << "blocked"; }
        CHECK(!service.update("LH001", revised, error));
        CHECK(!FileManager::storageError().empty() && contents(path) == original);
        CHECK(classes[0]->getStartDate() == "01/09/2026");
        fs::remove(dir / "archive");
        FileManager::setDataDirectory(dir.string());
        CHECK(service.update("LH001", revised, error));
        CHECK(contents(archive) == original);
        CHECK(contents(path).find("Cần gia sư") == string::npos);
        CHECK(contents(path).find("Chờ xếp lịch") == string::npos);
        CHECK(contents(path).find("Hoàn thành") == string::npos);
        CHECK(contents(path).find("LOCKED|LH002|") != string::npos);
        CHECK(contents(path).find(TutoringClass::OPEN) != string::npos);
        CHECK(service.nextClassId() == "LH010");
        revised.setSchedule("T2");
        CHECK(service.update("LH001", revised, error));
        revised.setSchedule("");
        CHECK(!service.update("LH001", revised, error));
        english.setClassID(service.nextClassId());
        CHECK(service.create(english, error));
        CHECK(student.getIsMatched() && service.unmatchedSubjects(student).empty());
        CHECK(contents(archive) == original);
    }
    auto saved = FileManager::loadClasses();
    CHECK(FileManager::storageError().empty() && saved.size() == 2);
    CHECK(FileManager::lockedClasses().size() == 1);
    for (auto* item : saved) delete item;

    // No orphan or contract reference may be silently discarded.
    auto checkBlocked = [&](string data) {
        FileManager::setDataDirectory(dir.string());
        { ofstream out(path, ios::binary); out << data; }
        auto rejected = FileManager::loadClasses();
        CHECK(rejected.empty() && !FileManager::storageError().empty());
        CHECK(!FileManager::saveAll(students, tutors, classes));
        FileManager::saveClasses(classes);
        CHECK(contents(path) == data);
        for (auto* item : rejected) delete item;
    };
    checkBlocked("LH011|SV900||10 - Anh|T4|01/09/2026|Đang mở|150000|01/09/2026|01/09/2026\n");
    checkBlocked("LH011|SV900||10 - Hóa|T4|01/09/2026|Cần gia sư|150000|01/09/2026|01/09/2026\n");
    CHECK(ScheduleUtils::valid("T8") && ScheduleUtils::canonical("T8") == "cn");
    checkBlocked("LH011|SV900||10 - Anh|T9|01/09/2026|Cần gia sư|150000|01/09/2026|01/09/2026\n");
    checkBlocked("LH011|SV999||10 - Anh|T4|01/09/2026|Cần gia sư|150000|01/09/2026|01/09/2026\n");
    { ofstream out(dir / "contracts.txt"); out << "C|CTC9|CLASS|LH009|01/09/2026|150000|0|0|\n"; }
    checkBlocked(request);
    for (auto* item : classes) delete item;
    for (auto* item : tutors) delete item;
    fs::remove_all(dir);
}

// Legacy 11-column class files remain importable, but new files have no end date.
static void testClassDataMigration() {
    section("FileManager: class schema v2 and v1 backward compatibility");
    namespace fs = filesystem;
    fs::path dir = fs::temp_directory_path() / "pbl2_test_class_migration";
    fs::remove_all(dir);
    fs::create_directories(dir);
    FileManager::setDataDirectory(dir.string());
    string legacy =
        "LH001|SV001|GS001|Toan Lop 10|T2,T4|01/09/2026|31/12/2026|Đang học|150000|01/09/2026|01/09/2026\n";
    {
        ofstream out(dir / "class.txt", ios::binary | ios::trunc);
        out << legacy;
    }
    Vector<TutoringClass*> classes = FileManager::loadClasses();
    CHECK(classes.size() == 1);
    if (classes.size() == 1) {
        CHECK(classes[0]->getStatus() == TutoringClass::OPEN);
        CHECK(classes[0]->getRatePerHour() == "150000");
        CHECK(classes[0]->getStartDate() == "01/09/2026");
    }
    FileManager::saveClasses(classes);
    string line;
    { ifstream in(dir / "class.txt"); getline(in, line); }
    CHECK(FileManager::splitString(line, '|').size() == 13);
    CHECK(line.find("31/12/2026") == string::npos);
    Vector<TutoringClass*> fresh = FileManager::loadClasses();
    CHECK(fresh.size() == 1);
    if (fresh.size() == 1) {
        CHECK(fresh[0]->getStatus() == TutoringClass::OPEN);
        CHECK(fresh[0]->getRatePerHour() == "150000");
    }
    for (size_t i = 0; i < classes.size(); ++i) delete classes[i];
    for (size_t i = 0; i < fresh.size(); ++i) delete fresh[i];
    fs::remove_all(dir);
}


static void testSubjectAndScheduleRules() {
    section("Môn chính xác + lịch rảnh + chống đặt trùng ngày");
    CHECK(SubjectUtils::equals("Tiếng Anh", "Anh"));
    CHECK(SubjectUtils::equals("Hóa học", "Hoa"));
    CHECK(!SubjectUtils::equals("Anh", "Anh nâng cao"));
    CHECK(SubjectUtils::parseClassSubjects("10 - Toán, Lý").size() == 2);
    CHECK(SubjectUtils::parseClassSubjects("Toán Lớp 10").size() == 1);
    CHECK(!SubjectUtils::contains(SubjectUtils::parseClassSubjects("Anh văn 2 Lớp 10"), "Anh"));
    CHECK(ScheduleUtils::valid("T2,T4,CN", false));
    CHECK(!ScheduleUtils::valid("T2,T9", false));
    CHECK(!ScheduleUtils::valid("T2,,T3", false));
    CHECK(!ScheduleUtils::valid("", false));
    CHECK(ScheduleUtils::intersects("T2,T4", "T4,T6"));
    CHECK(!ScheduleUtils::intersects("T2", "T3"));
    CHECK(ScheduleUtils::isSubset("T2,T4", "T2,T4,T5"));
    CHECK(!ScheduleUtils::isSubset("T2,T4", "T2,T5"));

    namespace fs = filesystem;
    fs::path dir = fs::temp_directory_path() / "tutorflow_conflict_rules";
    fs::remove_all(dir);
    fs::create_directories(dir);
    FileManager::setDataDirectory(dir.string());
    auto* a = new Student(makeStudent({"Toán", "Anh"}, "Hai Chau", "T2,T4,T6", "300000"));
    a->setPersonID("SV101");
    auto* b = new Student(makeStudent({"Toán"}, "Hai Chau", "T2,T4,T6", "300000"));
    b->setPersonID("SV102");
    Vector<Student*> students = {a, b};
    Vector<Tutor*> tutors = {
        makeTutor("GS101", "Nam", {"Toán", "Anh"}, 6, "150000", "T2,T4,T6", {"Hai Chau"}),
        makeTutor("GS102", "Nữ", {"Toán", "Anh"}, 6, "150000", "T2,T4,T6", {"Hai Chau"})
    };
    Vector<TutoringClass*> classes;
    ClassService service(students, tutors, classes);
    string error;
    CHECK(service.create(makeClass("LH101", "SV101", "GS101", TutoringClass::OPEN, "Toán Lớp 10", "T2"), error));
    auto tutorOverlap = makeClass("LH102", "SV102", "GS101", TutoringClass::OPEN, "Toán Lớp 10", "T2");
    CHECK(!service.create(tutorOverlap, error));
    CHECK(error.find("trùng ngày với lớp LH101 của gia sư") != string::npos);
    tutorOverlap.setTutorConsent("confirmed");
    CHECK(!service.create(tutorOverlap, error));
    auto studentOverlap = makeClass("LH103", "SV101", "GS102", TutoringClass::OPEN, "Anh Lớp 10", "T2");
    CHECK(!service.create(studentOverlap, error));
    CHECK(error.find("trùng ngày với lớp LH101 của học sinh") != string::npos);
    CHECK(classes.size() == 1);
    CHECK(!service.create(makeClass("LH104", "SV101", "GS102", TutoringClass::OPEN, "Toán Lớp 10", "T6"), error)); // same subject
    CHECK(!service.create(makeClass("LH105", "SV102", "GS102", TutoringClass::OPEN, "Toán Lớp 10", "T3"), error)); // outside availability
    CHECK(service.availableSlots(*a, *tutors[0]).size() == 2); // T4/T6 remain unreserved
    auto otherSubject = MatchingService::analyzeForSubjects(*a, tutors, {"Anh"}, &service);
    CHECK(otherSubject.rejectedByAssignment == 1 && otherSubject.eligibleCandidates.size() == 1 &&
          otherSubject.eligibleCandidates[0].tutor == tutors[1]);
    tutorOverlap.setSchedule("T4");
    CHECK(service.create(tutorOverlap, error));
    CHECK(classes[1]->getTutorConsent().empty());
    studentOverlap.setSchedule("T6");
    CHECK(service.create(studentOverlap, error));
    CHECK(!service.hasAssignedSubject("SV101", "Anh nâng cao"));
    CHECK(service.hasAssignedSubject("SV101", "Tiếng Anh"));

    Student alteredStudent = *a;
    alteredStudent.setNeedSubjects({"Toán"});
    CHECK(!service.updateStudent(*a, alteredStudent, error)); // cannot remove English with live class
    CHECK(a->getNeedSubjects().size() == 2);
    alteredStudent = *a;
    alteredStudent.setAvailableSchedule("T6");
    CHECK(!service.updateStudent(*a, alteredStudent, error)); // cannot drop scheduled days
    CHECK(a->getAvailableSchedule() == "T2,T4,T6");
    alteredStudent = *a;
    alteredStudent.setBudgetPerHour("100000");
    CHECK(!service.updateStudent(*a, alteredStudent, error)); // lower than class fee
    alteredStudent = *a;
    alteredStudent.setFullName("Học sinh đã chỉnh");
    CHECK(service.updateStudent(*a, alteredStudent, error));
    CHECK(a->getFullName() == "Học sinh đã chỉnh");

    Tutor alteredTutor = *tutors[0];
    alteredTutor.setSubjects({"Anh"});
    CHECK(!service.updateTutor(*tutors[0], alteredTutor, error));
    CHECK(SubjectUtils::contains(tutors[0]->getSubjects(), "Toán"));
    alteredTutor = *tutors[0];
    alteredTutor.setAvailability("T6");
    CHECK(!service.updateTutor(*tutors[0], alteredTutor, error));
    alteredTutor = *tutors[0];
    alteredTutor.setIsAvailable(false); // no NEW students, existing classes unaffected
    CHECK(service.updateTutor(*tutors[0], alteredTutor, error));
    CHECK(!tutors[0]->getIsAvailable());
    CHECK(service.countInvalidClasses() == 0);

    for (auto* item : classes) delete item;
    for (auto* item : tutors) delete item;
    for (auto* item : students) delete item;
    fs::remove_all(dir);
}

static void checkTransactionJournalRecovery(bool withContracts) {
    namespace fs = filesystem;
    fs::path dir = fs::temp_directory_path() /
                   (withContracts ? "tutorflow_txn_recovery_v2" : "tutorflow_txn_recovery");
    fs::remove_all(dir);
    fs::create_directories(dir);
    FileManager::setDataDirectory(dir.string());
    Vector<string> names{"student.txt", "tutor.txt", "class.txt"};
    if (withContracts) names.push_back("contracts.txt");
    const string flags = withContracts ? "v21111\n" : "v1111\n";
    for (auto& name : names) {
        ofstream out(dir / name);
        out << "old-" << name << "\n";
        ofstream backup(dir / (name + ".backup"));
        backup << "old-" << name << "\n";
    }
    // Giả lập dừng đột ngột trước khi xác nhận giao dịch.
    { ofstream out(dir / "student.txt"); out << "new-student\n"; }
    { ofstream out(dir / "tutor.txt"); out << "new-tutor\n"; }
    { ofstream journal(dir / ".tutorflow_pending"); journal << flags; }
    if (withContracts) {
        { ofstream out(dir / "class.txt"); out << "new-class\n"; }
        { ofstream out(dir / "contracts.txt"); out << "new-contracts\n"; }
        // Không được phục hồi dở dang nếu thiếu bản sao của tệp cuối cùng.
        fs::remove(dir / "contracts.txt.backup");
        CHECK(!FileManager::recoverIfNeeded());
        string line;
        { ifstream in(dir / "student.txt"); getline(in, line); }
        CHECK(line == "new-student");
        { ofstream backup(dir / "contracts.txt.backup"); backup << "old-contracts.txt\n"; }
    }
    CHECK(FileManager::recoverIfNeeded());
    for (auto& name : names) {
        string line;
        ifstream in(dir / name); getline(in, line);
        CHECK(line == string("old-") + name);
        CHECK(!fs::exists(dir / (name + ".backup")));
    }
    CHECK(!fs::exists(dir / ".tutorflow_pending"));

    // COMMITTED exists => do not undo the transaction, just remove backup.
    for (auto& name : names) {
        { ofstream out(dir / name); out << "new-" << name << "\n"; }
        { ofstream backup(dir / (name + ".backup")); backup << "old-" << name << "\n"; }
    }
    { ofstream journal(dir / ".tutorflow_pending"); journal << flags; }
    { ofstream journal(dir / ".tutorflow_committed"); journal << "committed\n"; }
    CHECK(FileManager::recoverIfNeeded());
    for (auto& name : names) {
        string line; ifstream in(dir / name); getline(in, line);
        CHECK(line == string("new-") + name);
        CHECK(!fs::exists(dir / (name + ".backup")));
    }
    CHECK(!fs::exists(dir / ".tutorflow_pending"));
    CHECK(!fs::exists(dir / ".tutorflow_committed"));

    // Broken journal/backups => refuse to overwrite or remove existing data.
    { ofstream journal(dir / ".tutorflow_pending"); journal << flags; }
    CHECK(!FileManager::recoverIfNeeded());
    CHECK(!FileManager::recoveryError().empty());
    CHECK(fs::exists(dir / "student.txt"));
    fs::remove_all(dir);
}

static void testTransactionJournalRecovery() {
    section("Khôi phục giao dịch ba tệp (v1) và bốn tệp có hợp đồng (v2)");
    checkTransactionJournalRecovery(false);
    checkTransactionJournalRecovery(true);
}

static void checkDemoBalance(Vector<Student*>& students, Vector<Tutor*>& tutors,
                             Vector<TutoringClass*>& classes, ClassService& service,
                             ContractService& ledger) {
    // Equal groups apply only to the reproducible demo. The live data may change.
    size_t matched = 0, ready = 0, active = 0;
    for (auto* student : students) {
        if (student->getIsMatched()) {
            ++matched;
        } else {
            auto pending = service.unmatchedSubjects(*student);
            auto matches = MatchingService::analyzeForSubjects(*student, tutors, pending, &service);
            CHECK(!matches.eligibleCandidates.empty());
        }
    }
    for (auto* tutor : tutors) ready += service.canReceiveStudents(*tutor);
    CHECK(matched > 0 && matched * 2 == students.size());
    CHECK(ready > 0 && ready * 2 == tutors.size());

    // Mỗi khối có số lớp mở và lớp khóa bằng nhau, kể cả khi đọc bộ mẫu cũ.
    auto locked = FileManager::lockedClasses();
    const auto total = classes.size() + locked.size();
    CHECK(classes.size() == 48 && locked.size() == 48);
    CHECK(ledger.contracts().size() == total && ledger.deletedContracts().empty());
    array<size_t, 13> starts{}, byGrade{}, openByGrade{};
    auto checkLesson = [&](TutoringClass& cls, bool open) {
        CHECK(cls.getStatus() == TutoringClass::OPEN);
        const auto* record = ledger.forClass(cls.getClassID());
        CHECK(record && record->id == "CTC" + to_string(stoi(cls.getClassID().substr(2))));
        CHECK(record && record->active == open);
        int grade = TextUtils::toInt(cls.getGrade());
        CHECK(grade >= 1 && grade <= 12);
        if (grade < 1 || grade > 12) return;
        ++byGrade[grade];
        if (open) ++openByGrade[grade];
        CHECK(cls.getStartDate().substr(6) == "2026");
        ++starts[stoi(cls.getStartDate().substr(3, 2))];
    };
    for (auto* cls : classes) {
        CHECK(ClassService::isAssigned(*cls));
        checkLesson(*cls, true);
    }
    for (auto& cls : locked) checkLesson(cls, false);
    for (int grade = 1; grade <= 12; ++grade) {
        CHECK(byGrade[grade] > 0 && byGrade[grade] * 12 == total);
        CHECK(openByGrade[grade] * 2 == byGrade[grade]);
    }

    // Phiếu của lớp đã khóa vẫn tính vào doanh thu, nhưng không còn số tiền phải thu.
    size_t canceled = 0, canceledWithPayments = 0;
    int64_t due = 0;
    array<size_t, 13> unpaid{}, partial{}, full{};
    for (auto& contract : ledger.contracts()) {
        auto paid = ledger.totalPaid(contract.id);
        CHECK(contract.issuedDate.substr(6) == "2026");
        CHECK(contract.hourlyRate > 0 && contract.commission == 2 * contract.hourlyRate);
        if (!contract.active) {
            ++canceled;
            CHECK(ledger.outstanding(contract.id) == 0);
            if (!paid) continue;
            ++canceledWithPayments;
        } else {
            ++active;
            CHECK(ledger.outstanding(contract.id) == contract.commission - paid);
            due += ledger.outstanding(contract.id);
        }
        int month = stoi(contract.issuedDate.substr(3, 2));
        if (!paid) ++unpaid[month];
        else if (paid < contract.commission) ++partial[month];
        else ++full[month];
    }
    CHECK(active == 48 && canceled == 48 && due == 12500000);
    CHECK(canceledWithPayments == 8);
    auto monthlyAverage = total / 12;
    int64_t revenue = 0;
    for (int month = 1; month <= 12; ++month) {
        CHECK(starts[month] > 0 && starts[month] + 1 >= monthlyAverage && starts[month] <= monthlyAverage + 1);
        CHECK(partial[month] == 1 && full[month] == 1);
        CHECK(month <= 4 ? unpaid[month] == 0 : unpaid[month] >= 1);
        auto collected = ledger.revenueByMonth(2026, month);
        CHECK(collected > 0);
        revenue += collected;
    }
    CHECK(revenue == ledger.totalRevenue());
    CHECK(ledger.payments().size() == 24 && revenue == 6040000);
}

static void testCleanSampleData() {
    namespace fs = filesystem;
    // Dữ liệu vận hành có thể đang được admin chỉnh sửa và có nhật ký cần khôi phục.
    // Chỉ kiểm tra dữ liệu mẫu ở đây. Dùng tools/check_data.py để đối chiếu tệp thực tế.
    section("Dữ liệu mô phỏng: trạng thái, lớp theo khối và doanh thu từng tháng");
    const auto data = fs::path(__FILE__).parent_path().parent_path() / "data" / "demo";
    CHECK(fs::exists(data / "class.txt"));
    FileManager::setDataDirectory(data.string());
    Vector<Student*> students = FileManager::loadStudents();
    Vector<Tutor*> tutors = FileManager::loadTutors();
    Vector<TutoringClass*> classes = FileManager::loadClasses();
    CHECK(FileManager::storageError().empty());  // bundled data must remain writable
    ClassService service(students, tutors, classes);
    Vector<int> savedCoverage, savedLoads;
    for (auto* student : students) savedCoverage.push_back(student->getIsMatched());
    for (auto* tutor : tutors) savedLoads.push_back(tutor->getCurrentStudents());
    service.synchronize();
    CHECK(!classes.empty());
    for (size_t i = 0; i < students.size(); ++i) {
        CHECK(savedCoverage[i] == students[i]->getIsMatched());
        CHECK(students[i]->getIsMatched() == (!students[i]->getIsLocked() &&
                                              !students[i]->getNeedSubjects().empty() &&
                                              service.unmatchedSubjects(*students[i]).empty()));
    }
    for (size_t i = 0; i < tutors.size(); ++i) {
        CHECK(savedLoads[i] == tutors[i]->getCurrentStudents());
        CHECK(savedLoads[i] <= MatchingService::kMaxStudentsPerTutor);
    }
    for (auto* cls : classes) {
        CHECK(!cls->getTutorID().empty());
        CHECK(cls->getStatus() == TutoringClass::OPEN);
    }
    CHECK(service.countDuplicateAssignments() == 0);
    CHECK(service.countBrokenReferences() == 0);
    CHECK(service.countInvalidClasses() == 0);
    CHECK(!service.hasBlockingConflicts());
    CHECK(service.classWarnings().empty());
    CHECK(fs::exists(data / "contracts.txt"));
    ContractService ledger(students, tutors, classes);
    string error;
    CHECK(ledger.reload(error));  // checks contract and payment links and amounts
    checkDemoBalance(students, tutors, classes, service, ledger);
    for (auto* student : students) delete student;
    for (auto* tutor : tutors) delete tutor;
    for (auto* cls : classes) delete cls;
}

static void testLegacyProfileColumnCompatibility() {
    section("Profile TXT compatibility: ignore legacy trailing columns");
    namespace fs = filesystem;
    fs::path dir = fs::temp_directory_path() / "tutorflow_profile_compatibility_20261110";
    fs::remove_all(dir);
    fs::create_directories(dir);
    FileManager::setDataDirectory(dir.string());

    Student student = makeStudent({"Toan"}, "Hai Chau", "T2", "200000");
    student.setPersonID("SV731");
    Tutor* tutor = makeTutor("GS731", "Nam", {"Toan"}, 4, "120000", "T2", {"Hai Chau"});
    string studentRecord = student.toString();
    string tutorRecord = tutor->toString();
    {
        ofstream out(dir / "student.txt", ios::binary);
        // Dữ liệu cũ ghi quận vào ô địa chỉ và có thể có thêm cột cuối không liên quan.
        auto old = student;
        old.setAddress("Hai Chau");
        auto oldRow = old.toString();
        out << oldRow.substr(0, oldRow.rfind("|area=")) << "|legacy-extra\n";
    }
    {
        ofstream out(dir / "tutor.txt", ios::binary);
        out << tutorRecord.substr(0, tutorRecord.rfind("|grades=")) << "|legacy-extra\n";
    }
    { ofstream out(dir / "class.txt"); }
    delete tutor;

    Vector<Student*> learners = FileManager::loadStudents();
    Vector<Tutor*> teachers = FileManager::loadTutors();
    Vector<TutoringClass*> classes = FileManager::loadClasses();
    CHECK(learners.size() == 1);
    CHECK(teachers.size() == 1);
    if (learners.size() == 1 && teachers.size() == 1) {
        CHECK(learners[0]->toString() == studentRecord);
        CHECK(teachers[0]->toString() == tutorRecord.substr(0, tutorRecord.rfind("|grades=")) + "|grades=");
        CHECK(FileManager::saveAll(learners, teachers, classes));
    }
    for (auto* p : learners) delete p;
    for (auto* p : teachers) delete p;
    learners = FileManager::loadStudents();
    teachers = FileManager::loadTutors();
    CHECK(learners.size() == 1);
    CHECK(teachers.size() == 1);
    if (learners.size() == 1 && teachers.size() == 1) {
        CHECK(learners[0]->toString() == studentRecord);
        CHECK(teachers[0]->toString() == tutorRecord.substr(0, tutorRecord.rfind("|grades=")) + "|grades=");
    }
    for (auto* p : learners) delete p;
    for (auto* p : teachers) delete p;
    fs::remove_all(dir);
}

static void testClassContractRules() {
    section("Hợp đồng lớp học: ngày lập, học phí và hủy sau khi thu một phần");
    namespace fs = filesystem;
    auto now = time(nullptr);
    auto dir = fs::temp_directory_path() / ("pbl2_class_contract_" + to_string(now));
    bool created = fs::create_directory(dir);
    CHECK(created);
    if (!created) return;
    FileManager::setDataDirectory(dir.string());

    auto localDate = [now](int offset) {
        auto day = *localtime(&now);
        day.tm_mday += offset;
        day.tm_hour = 12;
        day.tm_isdst = -1;
        mktime(&day);
        char text[11]{};
        strftime(text, sizeof text, "%d/%m/%Y", &day);
        return string(text);
    };

    Student student = makeStudent({"Toán"}, "Hải Châu", "T2", "200000");
    auto* tutor = makeTutor("GS720", "Nam", {"Toán"}, 4, "180000", "T2", {"Hải Châu"});
    TutoringClass lesson("LH720", student.getPersonID(), "GS720", "10 - Toán", "T2",
                         localDate(1), TutoringClass::OPEN, "150000", localDate(-2), localDate(-2));
    Vector<Student*> students{&student};
    Vector<Tutor*> tutors{tutor};
    Vector<TutoringClass*> classes{&lesson};
    ContractService ledger(students, tutors, classes);
    string error;
    ContractRecord contract{"CTC720", "CLASS", "LH720", localDate(-2), 150000, 0, true, ""};
    CHECK(ContractService::classContractId("LH001") == "CTC1");
    CHECK(ContractService::classContractId("LH094") == "CTC94");
    CHECK(ContractService::classContractId("LH1000") == "CTC1000");
    for (const string badId : {"", "LH", "LH000", "LH09A", "GS094", "LH-1"}) {
        CHECK(ContractService::classContractId(badId).empty());
    }
    CHECK(ledger.nextId("CLASS").empty());
    CHECK(ContractService::makeNextId(ledger.contracts(), "CLASS").empty());
    for (const string wrongId : {"CTC1", "CTC0720"}) {
        auto wrongCode = contract;
        wrongCode.id = wrongId;
        CHECK(!ledger.create(wrongCode, error));
        CHECK(ledger.contracts().empty());
    }

    lesson.setStudentID("SV404");
    CHECK(!ledger.create(contract, error));
    lesson.setStudentID(student.getPersonID());
    lesson.setTutorID("GS404");
    CHECK(!ledger.create(contract, error));
    lesson.setTutorID("GS720");

    // Kiểm tra giá đã chốt của lớp, dù giá trên hồ sơ gia sư đã đổi.
    auto invalid = contract;
    invalid.hourlyRate = 180000;
    CHECK(!ledger.create(invalid, error));
    invalid = contract;
    invalid.commission = 1000000000000000000LL;
    CHECK(!ledger.create(invalid, error));
    for (int offset : {-3, 1}) {
        invalid = contract;
        invalid.issuedDate = localDate(offset);
        CHECK(!ledger.create(invalid, error));
    }
    CHECK(ledger.contracts().empty());

    // Có thể lập từ ngày tạo lớp, kể cả khi buổi học đầu tiên là ngày mai.
    CHECK(ledger.create(contract, error));
    CHECK(ledger.outstanding(contract.id) == 300000);
    contract.commission = 300000;
    for (int fee : {0, 200000, 400000}) {
        invalid = contract;
        invalid.commission = fee;
        CHECK(!ledger.update(contract.id, invalid, error));
        CHECK(ledger.outstanding(contract.id) == 300000);
    }
    for (int offset : {-3, 1}) {
        invalid = contract;
        invalid.issuedDate = localDate(offset);
        CHECK(!ledger.update(contract.id, invalid, error));
    }
    invalid = contract;
    invalid.hourlyRate = 180000;
    CHECK(!ledger.update(contract.id, invalid, error));

    PaymentRecord receipt{"PAY1", contract.id, localDate(-1), 150000, "Chuyển khoản"};
    CHECK(ledger.addPayment(receipt, error));
    contract.issuedDate = localDate(0);
    CHECK(!ledger.update(contract.id, contract, error));
    contract.issuedDate = receipt.paidDate;
    CHECK(ledger.update(contract.id, contract, error));
    CHECK(ledger.outstanding(contract.id) == 150000);

    // Không cho phép hủy riêng hợp đồng khi lớp vẫn đang mở.
    CHECK(!ledger.cancel(contract.id, error) && !error.empty());
    contract.active = false;
    contract.notes = "Thử hủy qua cập nhật";
    CHECK(!ledger.update(contract.id, contract, error));
    CHECK(!ledger.remove(contract.id, error));
    CHECK(ledger.reload(error));
    CHECK(ledger.outstanding(contract.id) == 150000);
    CHECK(ledger.totalRevenue() == receipt.amount);
    auto* saved = ledger.find(contract.id);
    CHECK(saved && saved->active && !saved->canceledWithClass &&
          saved->notes.empty() && saved->issuedDate == receipt.paidDate);

    // Đổi mã hợp đồng vẫn không được tạo liên kết thứ hai với cùng lớp.
    {
        ofstream out(dir / "contracts.txt", ios::app);
        out << "C|CTC2|CLASS|LH720|" << localDate(0) << "|150000|200000|1|\n";
    }
    CHECK(!ledger.reload(error));
    CHECK(ledger.contracts().size() == 1 && ledger.totalRevenue() == receipt.amount);
    CHECK(ContractService::hasSavedReference("CLASS", "LH_OTHER"));

    delete tutor;
    fs::remove_all(dir);
}

static void testContractModule() {
    section("PBL integration: three contract types, payments, revenue, integrity");
    namespace fs = filesystem;
    fs::path dir = fs::temp_directory_path() / "tutorflow_contracts_test_20261110";
    fs::remove_all(dir);
    fs::create_directories(dir);
    FileManager::setDataDirectory(dir.string());

    Vector<Student*> students;
    auto* s = new Student(makeStudent({"Toan"}, "Hai Chau", "T2,T4", "200000"));
    s->setPersonID("SV710");
    students.push_back(s);
    auto* otherStudent = new Student(makeStudent({"Ly"}, "Hai Chau", "T3", "200000"));
    otherStudent->setPersonID("SV711");
    students.push_back(otherStudent);
    Vector<Tutor*> tutors;
    tutors.push_back(makeTutor("GS710", "Nam", {"Toan"}, 4, "200000", "T2,T4", {"Hai Chau"}));
    Vector<TutoringClass*> classes;
    classes.push_back(new TutoringClass("LH710", "SV710", "GS710", "Toan", "T2",
        "01/11/2026", TutoringClass::OPEN, "200000", "01/11/2026", "01/11/2026"));

    ContractService contracts(students, tutors, classes);
    CHECK(contracts.contracts().empty());
    CHECK(contracts.totalRevenue() == 0);
    ContractRecord item;
    item.type = "CLASS";
    item.referenceId = "LH710";
    item.issuedDate = "01/11/2026";
    item.hourlyRate = 200000;
    item.commission = 500000; // Khi lập hợp đồng lớp, đơn giá quyết định phí.
    item.notes = "Hop dong lop Toan";
    string error;
    CHECK(contracts.create(item, error));
    CHECK(contracts.contracts().size() == 1);
    string classContract = contracts.contracts()[0].id;
    CHECK(classContract == "CTC710");
    CHECK(contracts.outstanding(classContract) == 400000);
    CHECK(!contracts.create(item, error));  // one agreement per class
    CHECK(contracts.hasReference("CLASS", "LH710"));
    CHECK(ContractService::hasSavedReference("CLASS", "LH710"));
    CHECK(contracts.find(classContract) && contracts.find(classContract)->active);
    CHECK(classes.size() == 1);

    item.type="STUDENT"; item.referenceId="SV711"; item.hourlyRate=0;
    item.commission=50000; item.notes="Hop dong hoc vien";
    CHECK(contracts.create(item,error));
    CHECK(contracts.contracts().size()==2);
    CHECK(contracts.contracts()[1].id=="CTS1");
    CHECK(!ClassService(students,tutors,classes).canDeleteStudent("SV711"));
    CHECK(contracts.hasReference("STUDENT","SV711"));

    item.type="TUTOR"; item.referenceId="GS710"; item.commission=0;
    CHECK(contracts.create(item,error));
    CHECK(contracts.contracts().size()==3);
    CHECK(contracts.contracts()[2].id=="CTT1");
    CHECK(!ClassService(students,tutors,classes).canDeleteTutor("GS710"));

    ContractRecord invalid = item;
    invalid.referenceId="GS_missing";
    CHECK(!contracts.create(invalid,error));
    invalid.referenceId="GS710";
    invalid.issuedDate="31/02/2026";
    CHECK(!contracts.create(invalid,error));

    PaymentRecord payment;
    payment.contractId=classContract;
    payment.paidDate="02/11/2026";
    payment.amount=150000;
    payment.notes="Chuyen khoan";
    CHECK(contracts.addPayment(payment,error));
    CHECK(contracts.payments().size()==1);
    CHECK(contracts.totalPaid(classContract)==150000);
    CHECK(contracts.outstanding(classContract)==250000);
    CHECK(contracts.totalRevenue()==150000);
    CHECK(contracts.revenueByMonth(2026,11)==150000);
    CHECK(contracts.revenueByMonth(2026,10)==0);
    CHECK(!contracts.remove(classContract,error));  // ledger preserved

    payment.amount=300000;
    CHECK(!contracts.addPayment(payment,error));  // exceeds due
    payment.amount=250000;
    payment.paidDate="31/10/2026";
    CHECK(!contracts.addPayment(payment,error));  // before issuance
    payment.paidDate="03/11/2026";
    CHECK(contracts.addPayment(payment,error));
    CHECK(contracts.outstanding(classContract)==0);
    CHECK(contracts.totalRevenue()==400000);
    CHECK(contracts.revenueByMonth(2026,11)==400000);
    CHECK(!contracts.addPayment(payment,error)); // paid in full

    ContractRecord change=*contracts.find(classContract);
    change.commission=300000;
    CHECK(!contracts.update(classContract,change,error)); // may not reduce below paid
    change.commission=400000;
    change.referenceId="LH777";
    CHECK(!contracts.update(classContract,change,error)); // immutable link
    CHECK(!contracts.cancel(classContract, error));
    CHECK(contracts.find(classContract) && contracts.find(classContract)->active);
    change = *contracts.find(classContract);
    change.active = false;
    CHECK(!contracts.update(classContract, change, error));

    // Chỉ khóa lớp mới hủy hợp đồng. Hai khoản thu vẫn thuộc hợp đồng cũ.
    ClassService service(students, tutors, classes);
    service.synchronize();
    CHECK(FileManager::saveAll(students, tutors, classes));
    CHECK(service.lockClass("LH710", error));
    CHECK(classes.empty() && !s->getIsMatched() && tutors[0]->getCurrentStudents() == 0);
    CHECK(contracts.reload(error));
    CHECK(contracts.find(classContract) && !contracts.find(classContract)->active &&
          contracts.find(classContract)->canceledWithClass);
    CHECK(!contracts.addPayment(payment, error));
    change.active = true;
    CHECK(!contracts.update(classContract, change, error));
    CHECK(contracts.totalPaid(classContract) == 400000);
    CHECK(contracts.find("CTS1") && contracts.find("CTS1")->active);
    CHECK(contracts.find("CTT1") && contracts.find("CTT1")->active);

    ContractService reopened(students,tutors,classes);
    CHECK(reopened.contracts().size()==3);
    CHECK(reopened.payments().size()==2);
    CHECK(reopened.totalRevenue()==400000);
    CHECK(reopened.find(classContract) && !reopened.find(classContract)->active);
    CHECK(service.unlockClass("LH710", error));
    CHECK(reopened.reload(error));
    const auto* restored = reopened.find(classContract);
    CHECK(restored && restored->active && !restored->canceledWithClass && restored->referenceId == "LH710" &&
          restored->issuedDate == "01/11/2026" && restored->hourlyRate == 200000 &&
          restored->commission == 400000 && restored->notes == "Hop dong lop Toan");
    CHECK(reopened.contracts().size() == 3 && reopened.payments().size() == 2);
    CHECK(reopened.totalPaid(classContract) == 400000 && reopened.outstanding(classContract) == 0);
    CHECK(reopened.totalRevenue() == 400000);
    CHECK(reopened.remove("CTS1",error)); // no payment: can remove
    CHECK(!reopened.hasReference("STUDENT","SV711"));
    CHECK(ClassService(students,tutors,classes).canDeleteStudent("SV711"));

    // Limit new receipts to the local calendar day. Existing ledger entries
    // must still load even when the system clock moves back.
    auto now = time(nullptr);
    auto today = *localtime(&now);
    auto localDate = [today](int offset) {
        auto day = today;
        day.tm_mday += offset;
        day.tm_hour = 12;
        day.tm_isdst = -1;
        mktime(&day);
        char text[11]{};
        strftime(text, sizeof text, "%d/%m/%Y", &day);
        return string(text);
    };
    ContractRecord dated;
    dated.id = "CTS2";
    dated.type = "STUDENT";
    dated.referenceId = "SV711";
    dated.issuedDate = localDate(-1);
    dated.commission = 50000;
    CHECK(reopened.create(dated, error));
    PaymentRecord receipt;
    receipt.contractId = dated.id;
    receipt.amount = 10000;
    receipt.paidDate = localDate(1);
    CHECK(!reopened.addPayment(receipt, error));
    CHECK(reopened.totalPaid(dated.id) == 0 && reopened.payments().size() == 2);
    receipt.paidDate = localDate(-1);
    CHECK(reopened.addPayment(receipt, error));
    receipt.paidDate = localDate(0);
    CHECK(reopened.addPayment(receipt, error));
    { ofstream out(dir / "contracts.txt", ios::app);
      out << "P|PAY99|CTS2|" << localDate(1) << "|10000|\n"; }
    CHECK(reopened.reload(error));
    CHECK(reopened.totalPaid(dated.id) == 30000);

    // Bad legacy/corrupt data must not be silently overwritten.
    { ofstream f(dir / "contracts.txt",ios::trunc);f << "C|bad|record\n"; }
    ContractService corrupt(students,tutors,classes);
    CHECK(!corrupt.reload(error));
    CHECK(!corrupt.ensureClassContracts(error));
    CHECK(!corrupt.create(item,error));
    {
        ifstream f(dir / "contracts.txt");string raw;
        getline(f,raw);CHECK(raw=="C|bad|record");
    }

    for(size_t i=0;i<students.size();++i) delete students[i];
    for(size_t i=0;i<tutors.size();++i) delete tutors[i];
    for(size_t i=0;i<classes.size();++i) delete classes[i];
    fs::remove_all(dir);
    FileManager::setDataDirectory("");
}


// Regression: a corrupt line must never be dropped and replaced by partial data.
static void testFailClosedStorageAndOrdering() {
    section("Safety regression: corrupt TXT, duplicate IDs and rollback ordering");
    namespace fs = filesystem;
    fs::path dir = fs::temp_directory_path() / "tutorflow_fail_closed_regression";
    fs::remove_all(dir);
    fs::create_directories(dir);
    FileManager::setDataDirectory(dir.string());
    Vector<Student*> students;
    for (int i = 1; i <= 2; ++i) {
        auto* s = new Student(makeStudent({"Toan"}, "Hai Chau", "T2,T4", "300000"));
        s->setPersonID("SV" + to_string(i));
        students.push_back(s);
    }
    Vector<Tutor*> tutors;
    tutors.push_back(makeTutor("GS1", "Nam", {"Toan"}, 4, "150000", "T2,T4", {"Hai Chau"}));
    Vector<TutoringClass*> classes;
    ClassService service(students, tutors, classes);
    string error;
    CHECK(service.create(makeClass("LH1", "SV1", "GS1", TutoringClass::OPEN, "Toan", "T2"),error));
    CHECK(service.create(makeClass("LH2", "SV2", "GS1", TutoringClass::OPEN, "Toan", "T4"),error));

    auto contents = [](fs::path path) {
        ifstream in(path, ios::binary);
        return string((istreambuf_iterator<char>(in)), istreambuf_iterator<char>());
    };
    // Existing insertion order must remain unchanged after a failed transaction.
    FileManager::setDataDirectory((dir / "missing" / "nested").string());
    CHECK(!service.lockClass("LH1",error));
    CHECK(classes.size() == 2 && classes[0]->getClassID() == "LH1" &&
          classes[1]->getClassID() == "LH2");
    FileManager::setDataDirectory(dir.string());

    string originalStudents = contents(dir / "student.txt");
    string originalTutors = contents(dir / "tutor.txt");
    string originalClasses = contents(dir / "class.txt");
    { ofstream out(dir / "student.txt", ios::app); out << "INVALID|ROW\n"; }
    string corruptStudents = contents(dir / "student.txt");
    auto partiallyLoaded = FileManager::loadStudents();
    CHECK(partiallyLoaded.size() == 2);
    CHECK(!FileManager::storageError().empty());
    CHECK(!FileManager::saveAll(students, tutors, classes));
    FileManager::saveStudents(students);
    CHECK(contents(dir / "student.txt") == corruptStudents);
    for (auto* student : partiallyLoaded) delete student;

    // Same protection for a duplicate identifier rather than malformed columns.
    { ofstream out(dir / "student.txt", ios::binary|ios::trunc);
      out << originalStudents << students[0]->toString() << "\n"; }
    FileManager::setDataDirectory(dir.string());
    partiallyLoaded = FileManager::loadStudents();
    CHECK(partiallyLoaded.size() == 2);
    CHECK(!FileManager::storageError().empty());
    CHECK(!FileManager::saveAll(students, tutors, classes));
    for (auto* student : partiallyLoaded) delete student;

    // Không được bỏ qua mốc sai rồi coi là hồ sơ cũ và tính lại từ đầu.
    for (const auto* suffix : {"|gradeYear=20A6", "|locked=true|gradeYear=1899",
                              "|gradeYear=2026|gradeYear=2027"}) {
        const string bad = students[0]->toString() + suffix + "\n";
        { ofstream out(dir / "student.txt", ios::binary | ios::trunc); out << bad; }
        FileManager::setDataDirectory(dir.string());
        auto invalid = FileManager::loadStudents();
        // Hồ sơ vẫn xem được trong phiên chỉ đọc.
        CHECK(invalid.size() == 1 && invalid[0]->getGradeYear() == 0 && !FileManager::storageError().empty());
        CHECK(!FileManager::saveAll(students, tutors, classes) && contents(dir / "student.txt") == bad);
        for (auto* student : invalid) delete student;
    }

    // An invalid tutor row cannot disappear during a later save.
    { ofstream out(dir / "student.txt", ios::binary|ios::trunc); out << originalStudents; }
    { ofstream out(dir / "tutor.txt", ios::app); out << "GS999|BAD\n"; }
    string corruptTutors = contents(dir / "tutor.txt");
    FileManager::setDataDirectory(dir.string());
    auto partialTutors = FileManager::loadTutors();
    CHECK(partialTutors.size() == 1);
    CHECK(!FileManager::storageError().empty());
    CHECK(!FileManager::saveAll(students, tutors, classes));
    CHECK(contents(dir / "tutor.txt") == corruptTutors);
    for (auto* tutor : partialTutors) delete tutor;

    // An invalid class row cannot disappear during a later save.
    { ofstream out(dir / "tutor.txt", ios::binary|ios::trunc); out << originalTutors; }
    { ofstream out(dir / "class.txt", ios::app); out << "LH999|BAD\n"; }
    string corruptClasses = contents(dir / "class.txt");
    FileManager::setDataDirectory(dir.string());
    auto partialClasses = FileManager::loadClasses();
    CHECK(partialClasses.size() == 2);
    CHECK(!FileManager::storageError().empty());
    CHECK(!FileManager::saveAll(students, tutors, classes));
    CHECK(contents(dir / "class.txt") == corruptClasses);
    for (auto* cls : partialClasses) delete cls;

    // Restoring the source bytes and reopening clears the deliberate read-only lock.
    { ofstream out(dir / "class.txt", ios::binary|ios::trunc); out << originalClasses; }
    FileManager::setDataDirectory(dir.string());
    auto recovered = FileManager::loadClasses();
    CHECK(recovered.size() == 2 && FileManager::storageError().empty());
    CHECK(FileManager::saveAll(students, tutors, classes));
    for (auto* cls : recovered) delete cls;
    for (auto* cls : classes) delete cls;
    for (auto* tutor : tutors) delete tutor;
    for (auto* student : students) delete student;
    fs::remove_all(dir);
    FileManager::setDataDirectory("");
}

static void testContractFailureRollbackAndFailClosedReference() {
    section("Contracts regression: preserve order and block corrupt references");
    namespace fs = filesystem;
    fs::path dir = fs::temp_directory_path() / "tutorflow_contract_rollback_regression";
    fs::remove_all(dir);
    fs::create_directories(dir);
    FileManager::setDataDirectory(dir.string());
    Vector<Student*> students;
    auto* s = new Student(makeStudent({"Toan"}, "Hai Chau", "T2", "200000"));
    s->setPersonID("SV1");
    students.push_back(s);
    Vector<Tutor*> tutors;
    Vector<TutoringClass*> classes;
    ContractService contracts(students,tutors,classes);
    ContractRecord c;
    c.type="STUDENT"; c.referenceId="SV1"; c.issuedDate="01/11/2026";
    c.commission=100000;
    string error;
    CHECK(contracts.create(c,error));
    CHECK(contracts.create(c,error));
    CHECK(contracts.create(c,error));
    CHECK(contracts.contracts().size()==3);
    CHECK(contracts.contracts()[0].id=="CTS1" && contracts.contracts()[1].id=="CTS2" &&
          contracts.contracts()[2].id=="CTS3");
    FileManager::setDataDirectory((dir / "missing").string());
    CHECK(!contracts.remove("CTS1",error));
    CHECK(contracts.contracts().size()==3);
    CHECK(contracts.contracts()[0].id=="CTS1" && contracts.contracts()[1].id=="CTS2" &&
          contracts.contracts()[2].id=="CTS3");
    FileManager::setDataDirectory(dir.string());
    CHECK(ContractService::hasSavedReference("STUDENT","SV1"));

    // Khoản thu có thể nằm trước hợp đồng trong tệp.
    {
        ofstream out(dir / "contracts.txt");
        out << "P|PAY1|CTS1|02/11/2026|25000|\n"
            << "C|CTS1|STUDENT|SV1|01/11/2026|0|100000|1|\n";
    }
    CHECK(contracts.reload(error));
    CHECK(contracts.totalPaid("CTS1") == 25000);
    CHECK(!ContractService::hasSavedReference("STUDENT", "OTHER"));

    // Trùng mã khoản thu làm lần đọc thất bại. Dữ liệu cũ trong bộ nhớ vẫn còn.
    {
        ofstream out(dir / "contracts.txt", ios::app);
        out << "P|PAY1|CTS1|03/11/2026|10000|\n";
    }
    CHECK(!contracts.reload(error));
    CHECK(contracts.totalPaid("CTS1") == 25000);
    CHECK(ContractService::hasSavedReference("STUDENT", "OTHER"));

    // Dòng đủ cột nhưng sai mã hợp đồng cũng phải chặn thao tác xóa hồ sơ.
    { ofstream out(dir / "contracts.txt",ios::trunc);
      out << "# corrupt-but-nine-columns\n"
          << "C|BAD_ID|STUDENT|SV1|01/11/2026|0|100000|1|note\n"; }
    CHECK(ContractService::hasSavedReference("STUDENT","SV1"));
    CHECK(ContractService::hasSavedReference("STUDENT","OTHER")); // fail closed
    CHECK(!ClassService(students,tutors,classes).canDeleteStudent("SV1"));
    for (auto* student : students) delete student;
    fs::remove_all(dir);
    FileManager::setDataDirectory("");
}

static void testLockedClassReferences() {
    section("Phân biệt hồ sơ đã lưu trữ và hồ sơ bị thiếu khi lập hợp đồng cho lớp khóa");
    namespace fs = filesystem;
    auto dir = fs::temp_directory_path() / ("tutorflow_locked_refs_" + to_string(time(nullptr)));
    const bool created = fs::create_directory(dir);
    CHECK(created);
    if (!created) return;
    auto student = makeStudent({"Toán"}, "Hải Châu", "T3", "200000");
    unique_ptr<Tutor> tutor(makeTutor("GS900", "Nam", {"Toán"}, 4, "150000", "T3", {"Hải Châu"}));
    ofstream(dir / "student.txt") << "DELETED|" << student.toString() << '\n';
    ofstream(dir / "tutor.txt") << "DELETED|" << tutor->toString() << '\n';
    Vector<Student*> students;
    Vector<Tutor*> tutors;
    Vector<TutoringClass*> classes;
    ClassService service(students, tutors, classes);
    auto checkLocked = [&](string studentId, string tutorId, bool valid) {
        auto lesson = makeClass("LH900", studentId, tutorId, TutoringClass::OPEN, "10 - Toán", "T3");
        lesson.setGrade("10");
        ofstream(dir / "class.txt") << "LOCKED|" << lesson.toString() << '\n';
        FileManager::setDataDirectory(dir.string());
        CHECK(FileManager::lockedClasses().size() == 1 && FileManager::storageError().empty());
        CHECK(service.countBrokenReferences() == (valid ? 0 : 1));
        CHECK(FileManager::storageError().empty());
        ContractService ledger(students, tutors, classes);
        string error;
        CHECK(ledger.reload(error));
        CHECK(ledger.ensureClassContracts(error) == valid);
        if (!valid) CHECK(!ledger.forClass("LH900", true));
        CHECK(ledger.reload(error));
        const auto* contract = ledger.forClass("LH900", true);
        if (valid) {
            CHECK(contract && !contract->active && contract->canceledWithClass);
        } else {
            CHECK(!contract && ledger.contracts().empty());
        }
    };
    checkLocked("SV901", "GS900", false);
    checkLocked("SV900", "GS901", false);
    checkLocked("SV901", "GS901", false); // Mỗi lớp chỉ tính một lần.
    checkLocked("SV900", "GS900", true);
    // Mất hồ sơ sau khi có hợp đồng cũng phải chặn ghi vào sổ.
    ofstream(dir / "tutor.txt").close();
    FileManager::setDataDirectory(dir.string());
    ContractService orphaned(students, tutors, classes);
    string error;
    CHECK(!orphaned.reload(error) && !orphaned.ensureClassContracts(error));
    CHECK(!orphaned.writeBlockReason().empty());
    fs::remove_all(dir);
}

static void testSoftDeleteAndRestore() {
    section("Khóa và mở lại lớp, đồng bộ hợp đồng và phục hồi hồ sơ cũ");
    namespace fs = filesystem;
    auto dir = fs::temp_directory_path() / ("tutorflow_trash_" + to_string(time(nullptr)));
    bool created = fs::create_directory(dir);
    CHECK(created);
    if (!created) return;
    FileManager::setDataDirectory(dir.string());

    const string slot = "T2 18:00-19:00";
    Vector<Student*> students{new Student(makeStudent({"Toán"}, "Hải Châu", slot, "200000"))};
    Vector<Tutor*> tutors{makeTutor("GS900", "Nam", {"Toán"}, 4, "150000", slot, {"Hải Châu"})};
    Vector<TutoringClass*> classes;
    ClassService service(students, tutors, classes);
    ContractService ledger(students, tutors, classes);
    string error;
    auto clearLists = [&] {
        for (auto* item : classes) delete item;
        for (auto* item : tutors) delete item;
        for (auto* item : students) delete item;
        classes.clear();
        tutors.clear();
        students.clear();
    };
    auto reopen = [&] {
        clearLists();
        FileManager::setDataDirectory(dir.string());
        students = FileManager::loadStudents();
        tutors = FileManager::loadTutors();
        classes = FileManager::loadClasses();
        CHECK(FileManager::storageError().empty() && FileManager::skippedLineCount() == 0);
        CHECK(ledger.reload(error));
    };
    auto containsRow = [&](string name, string expected) {
        ifstream in(dir / name);
        string line;
        while (getline(in, line)) {
            if (line == expected) return true;
        }
        return false;
    };

    auto bytes = [&](string name) {
        ifstream input(dir / name, ios::binary);
        return string(istreambuf_iterator<char>(input), istreambuf_iterator<char>());
    };
    auto snapshot = [&] {
        return array<string, 4>{bytes("student.txt"), bytes("tutor.txt"),
                                bytes("class.txt"), bytes("contracts.txt")};
    };
    auto checkFailedWrite = [&](auto operation) {
        auto before = snapshot();
        { ofstream block(dir / "contracts.txt.stage"); block << "busy"; }
        CHECK(!operation());
        fs::remove(dir / "contracts.txt.stage");
        CHECK(snapshot() == before);
    };

    string studentRow = students[0]->toString(), tutorRow = tutors[0]->toString();
    auto lesson = makeClass("LH900", "SV900", "GS900", TutoringClass::OPEN, "10 - Toán", slot);
    lesson.setGrade("10");
    lesson.setStartDate("08/09/2026"); // Phân biệt ngày tạo lớp với ngày bắt đầu học.
    CHECK(FileManager::saveAll(students, tutors, classes));
    checkFailedWrite([&] { return service.create(lesson, error); });
    CHECK(classes.empty() && !students[0]->getIsMatched() && tutors[0]->getCurrentStudents() == 0);
    CHECK(!fs::exists(dir / "contracts.txt"));
    reopen();
    CHECK(classes.empty() && ledger.contracts().empty());
    CHECK(service.create(lesson, error));
    CHECK(!service.removeStudent("SV900", error));
    CHECK(!service.removeTutor("GS900", error));
    CHECK(ledger.reload(error));
    const auto* generated = ledger.find("CTC900");
    CHECK(ledger.contracts().size() == 1 && generated && generated->type == "CLASS" &&
          generated->active && generated->referenceId == "LH900" &&
          generated->issuedDate == lesson.getCreatedAt() && generated->hourlyRate == 150000 &&
          generated->commission == 300000 && ledger.outstanding(generated->id) == 300000);
    CHECK(containsRow("contracts.txt", "C|CTC900|CLASS|LH900|01/09/2026|150000|300000|1|"));
    CHECK(!ledger.remove("CTC900", error));
    ContractRecord contract{"CTC900", "CLASS", "LH900", "02/09/2026", 150000, 300000, true, "Đợt 1"};
    CHECK(ledger.update("CTC900", contract, error));

    // Khóa lớp giải phóng lịch, sĩ số và hủy hiệu lực hợp đồng chưa có khoản thu.
    CHECK(service.lockClass("LH900", error));
    CHECK(ledger.reload(error));
    CHECK(ledger.find("CTC900") && !ledger.find("CTC900")->active);
    CHECK(ledger.outstanding("CTC900") == 0 && ledger.payments().empty());
    CHECK(!ledger.remove("CTC900", error));
    CHECK(ContractService::hasSavedReference("CLASS", "LH900"));
    CHECK(classes.empty() && !service.isAssignedTo("SV900", "GS900"));
    CHECK(students.size() == 1 && !students[0]->getIsMatched());
    CHECK(tutors.size() == 1 && tutors[0]->getCurrentStudents() == 0 && service.canReceiveStudents(*tutors[0]));
    CHECK(!service.canDeleteStudent("SV900") && !service.canDeleteTutor("GS900"));
    CHECK(!service.removeStudent("SV900", error));
    CHECK(!service.removeTutor("GS900", error));
    // Giả lập dữ liệu cũ có hồ sơ đã bị xóa dù vẫn còn lớp khóa để kiểm tra luồng khôi phục.
    {
        ofstream sOut(dir / "student.txt", ios::binary | ios::trunc);
        sOut << "DELETED|" << studentRow << "\n";
        ofstream tOut(dir / "tutor.txt", ios::binary | ios::trunc);
        tOut << "DELETED|" << tutorRow << "\n";
    }
    reopen();
    CHECK(students.empty() && tutors.empty());

    // Cả hai đường ghi phải giữ nguyên bản ghi trong thùng rác, kể cả các cột trống.
    FileManager::saveStudents(students);
    FileManager::saveTutors(tutors);
    FileManager::saveClasses(classes);
    CHECK(FileManager::saveAll(students, tutors, classes));
    CHECK(containsRow("student.txt", "DELETED|" + studentRow));
    CHECK(containsRow("tutor.txt", "DELETED|" + tutorRow));
    CHECK(containsRow("class.txt", "LOCKED|" + lesson.toString()));
    CHECK(containsRow("contracts.txt", "C|CTC900|CLASS|LH900|02/09/2026|150000|300000|0|Đợt 1|CLASS"));
    reopen();
    CHECK(students.empty() && tutors.empty() && classes.empty() && ledger.contracts().size() == 1);
    auto deletedStudents = FileManager::deletedStudents();
    auto deletedTutors = FileManager::deletedTutors();
    auto lockedClasses = FileManager::lockedClasses();
    CHECK(deletedStudents.size() == 1 && deletedStudents[0].toString() == studentRow);
    CHECK(deletedTutors.size() == 1 && deletedTutors[0].toString() == tutorRow);
    CHECK(lockedClasses.size() == 1 && lockedClasses[0].toString() == lesson.toString());
    CHECK(ledger.deletedContracts().empty() && ledger.find("CTC900") && !ledger.find("CTC900")->active);
    CHECK(service.nextStudentId() == "SV901" && service.nextTutorId() == "GS901");
    CHECK(service.nextClassId() == "LH901");

    // Thiếu hồ sơ hoặc lớp liên quan thì giữ bản ghi trong thùng rác.
    CHECK(!ledger.restore("CTC900", error));
    CHECK(!service.unlockClass("LH900", error));
    // Mô phỏng lỗi ghi đồng bộ khi khôi phục hồ sơ.
    { ofstream block(dir / "student.txt.stage"); block << "busy"; }
    CHECK(!service.restoreStudent("SV900", error));
    CHECK(students.empty() && FileManager::deletedStudents().size() == 1);
    fs::remove(dir / "student.txt.stage");
    CHECK(service.restoreStudent("SV900", error));
    CHECK(!service.restoreStudent("SV900", error));
    CHECK(!service.unlockClass("LH900", error));
    CHECK(service.restoreTutor("GS900", error));
    CHECK(!service.restoreTutor("GS900", error));
    CHECK(!service.create(lesson, error));  // Không dùng lại mã lớp đã khóa.
    reopen();
    const int today = Validator::localToday();
    const int restoredYear = GradeUtils::schoolYear(today / 10000, today / 100 % 100);
    CHECK(students.size() == 1 && students[0]->toString() == studentRow + "|gradeYear=" + to_string(restoredYear));
    CHECK(tutors.size() == 1 && tutors[0]->toString() == tutorRow);
    CHECK(FileManager::deletedStudents().empty() && FileManager::deletedTutors().empty());

    // Trong lúc LH900 bị khóa, một học sinh khác đã đặt đúng giờ của gia sư => chặn mở khóa trùng giờ.
    auto* other = new Student(makeStudent({"Toán"}, "Hải Châu", slot, "200000"));
    other->setPersonID("SV901");
    students.push_back(other);
    CHECK(service.create(makeClass("LH901", "SV901", "GS900", TutoringClass::OPEN, "Toán", slot), error));
    CHECK(!service.unlockClass("LH900", error));
    CHECK(classes.size() == 1 && service.isAssignedTo("SV901", "GS900") && !service.isAssignedTo("SV900", "GS900"));
    CHECK(service.lockClass("LH901", error));
    CHECK(service.unlockClass("LH900", error));
    CHECK(!service.unlockClass("LH900", error)); // Cùng mã chỉ có một lớp đang mở.
    CHECK(classes.size() == 1 && classes[0]->getSchedule() == slot && service.isAssignedTo("SV900", "GS900"));
    CHECK(ledger.reload(error) && ledger.contracts().size() == 2);
    CHECK(ledger.find("CTC900") && ledger.find("CTC900")->active && ledger.outstanding("CTC900") == 300000);
    CHECK(ledger.find("CTC901") && !ledger.find("CTC901")->active && ledger.find("CTC901")->referenceId == "LH901");
    reopen();
    CHECK(classes.size() == 1 && classes[0]->toString() == lesson.toString());
    CHECK(service.isAssignedTo("SV900", "GS900") && service.countInvalidClasses() == 0);
    CHECK(tutors.size() == 1 && tutors[0]->getCurrentStudents() == 1);
    CHECK(students.size() == 2 && students[0]->getIsMatched() && !students[1]->getIsMatched());
    lockedClasses = FileManager::lockedClasses();
    CHECK(lockedClasses.size() == 1 && lockedClasses[0].getClassID() == "LH901");

    // Khôi phục đúng hợp đồng cũ. Lớp bị khóa sau đó vẫn giữ hợp đồng đã hủy.
    CHECK(ledger.contracts().size() == 2 && ledger.deletedContracts().empty());
    CHECK(ledger.find("CTC900") && ledger.find("CTC900")->active && ledger.outstanding("CTC900") == 300000);
    CHECK(ledger.find("CTC901") && !ledger.find("CTC901")->active);
    CHECK(!ledger.remove("CTC901", error));
    auto replacement = contract;
    replacement.id.clear();
    CHECK(!ledger.create(replacement, error));
    CHECK(!ledger.restore("CTC900", error));
    CHECK(ledger.addPayment({"PAY1", "CTC900", "02/09/2026", 100000, ""}, error));
    CHECK(!ledger.remove("CTC900", error));

    // Lỗi ghi tệp hợp đồng phải giữ nguyên cả bốn tệp và các liên kết trong bộ nhớ.
    const string activeLedger = bytes("contracts.txt");
    checkFailedWrite([&] { return service.lockClass("LH900", error); });
    CHECK(service.isAssignedTo("SV900", "GS900"));
    CHECK(students.size() == 2 && students[0]->getIsMatched());
    CHECK(tutors.size() == 1 && tutors[0]->getCurrentStudents() == 1);
    reopen();
    CHECK(ledger.find("CTC900") && ledger.find("CTC900")->active);
    CHECK(ledger.totalPaid("CTC900") == 100000 && ledger.outstanding("CTC900") == 200000);

    // Đã thu một phần: giữ phí, biên nhận và doanh thu, không thu phần còn lại.
    CHECK(service.lockClass("LH900", error));
    reopen();
    CHECK(classes.empty() && !service.isAssignedTo("SV900", "GS900"));
    CHECK(students.size() == 2 && !students[0]->getIsMatched());
    CHECK(tutors.size() == 1 && tutors[0]->getCurrentStudents() == 0);
    CHECK(containsRow("class.txt", "LOCKED|" + lesson.toString()));
    CHECK(ledger.contracts().size() == 2 && ledger.find("CTC900") && ledger.find("CTC900")->notes == contract.notes);
    auto* canceled = ledger.find("CTC900");
    CHECK(canceled && !canceled->active && canceled->referenceId == "LH900" &&
          canceled->hourlyRate == 150000 && canceled->commission == 300000);
    CHECK(ledger.deletedContracts().empty() && ledger.find("CTC901") && !ledger.find("CTC901")->active);
    CHECK(ledger.payments().size() == 1 && ledger.payments()[0].id == "PAY1");
    CHECK(ledger.totalPaid("CTC900") == 100000 && ledger.outstanding("CTC900") == 0);
    CHECK(ledger.totalRevenue() == 100000 && ledger.revenueByMonth(2026, 9) == 100000);
    CHECK(!ledger.addPayment({"PAY2", "CTC900", "03/09/2026", 50000, ""}, error));
    CHECK(!ledger.remove("CTC900", error));

    // Tệp cũ còn để hợp đồng có hiệu lực dù lớp đã khóa. Dừng thu ngay khi đọc.
    string validLedger = bytes("contracts.txt");
    { ofstream out(dir / "contracts.txt", ios::binary); out << activeLedger; }
    CHECK(ledger.reload(error));
    CHECK(ledger.find("CTC900") && !ledger.find("CTC900")->active && ledger.find("CTC900")->canceledWithClass);
    CHECK(ledger.outstanding("CTC900") == 0 && ledger.totalRevenue() == 100000);
    CHECK(ledger.ensureClassContracts(error));
    CHECK(bytes("contracts.txt") == validLedger);
    CHECK(ledger.reload(error));
    checkFailedWrite([&] { return service.unlockClass("LH900", error); });
    CHECK(classes.empty() && !students[0]->getIsMatched() && tutors[0]->getCurrentStudents() == 0);
    reopen();
    CHECK(classes.empty() && ledger.find("CTC900") && !ledger.find("CTC900")->active);
    CHECK(service.unlockClass("LH900", error));
    reopen();
    CHECK(service.isAssignedTo("SV900", "GS900"));
    auto* restored = ledger.find("CTC900");
    CHECK(restored && restored->active && restored->referenceId == contract.referenceId &&
          restored->issuedDate == contract.issuedDate && restored->hourlyRate == contract.hourlyRate &&
          restored->commission == contract.commission && restored->notes == contract.notes);
    CHECK(ledger.contracts().size() == 2 && ledger.find("CTC901") && !ledger.find("CTC901")->active);
    CHECK(ledger.payments().size() == 1 && ledger.payments()[0].id == "PAY1");
    CHECK(ledger.totalPaid("CTC900") == 100000 && ledger.outstanding("CTC900") == 200000);
    CHECK(ledger.totalRevenue() == 100000);
    CHECK(ledger.addPayment({"PAY2", "CTC900", "03/09/2026", 50000, ""}, error));
    CHECK(ledger.outstanding("CTC900") == 150000 && ledger.totalRevenue() == 150000);

    // Không còn lớp nào tham chiếu hai hồ sơ này, chỉ còn hợp đồng trực tiếp.
    tutors.push_back(makeTutor("GS901", "Nữ", {"Toán"}, 3, "150000", slot, {"Hải Châu"}));
    CHECK(FileManager::saveAll(students, tutors, classes));
    CHECK(ledger.create({"CTS1", "STUDENT", "SV901", "01/09/2026", 0, 50000, true, ""}, error));
    CHECK(ledger.create({"CTT1", "TUTOR", "GS901", "01/09/2026", 0, 50000, true, ""}, error));
    CHECK(!service.removeStudent("SV901", error));
    CHECK(!service.removeTutor("GS901", error));
    CHECK(ledger.cancel("CTT1", error));
    CHECK(ledger.remove("CTT1", error));
    CHECK(service.removeTutor("GS901", error));
    CHECK(ledger.reload(error));
    CHECK(!ledger.restore("CTT1", error));
    CHECK(service.restoreTutor("GS901", error));
    CHECK(ledger.reload(error));
    CHECK(fs::create_directory(dir / "contracts.txt.tmp"));
    CHECK(!ledger.restore("CTT1", error));
    CHECK(!ledger.find("CTT1") && ledger.deletedContracts().size() == 1);
    fs::remove(dir / "contracts.txt.tmp");
    reopen();
    CHECK(ledger.restore("CTT1", error));
    reopen();
    CHECK(ledger.find("CTT1") && !ledger.find("CTT1")->active);
    clearLists();
    FileManager::setDataDirectory("");
    fs::remove_all(dir);
}


static void testCompletedClassContractMigration() {
    section("Chuyển lớp hoàn thành sang lớp khóa, mở lại và đối chiếu phiếu thu");
    namespace fs = filesystem;
    auto dir = fs::temp_directory_path() / ("tutorflow_completed_class_" + to_string(time(nullptr)));
    const bool created = fs::create_directory(dir);
    CHECK(created);
    if (!created) return;
    FileManager::setDataDirectory(dir.string());
    auto student = makeStudent({"Toán"}, "Hải Châu", "T2", "200000");
    Vector<Student*> students{&student};
    Vector<Tutor*> tutors{makeTutor("GS900", "Nam", {"Toán"}, 4, "150000", "T2", {"Hải Châu"})};
    const string oldRows =
        "LH007|SV900|GS900|10 - Toán|T2|07/09/2026|Hoàn thành|150000|01/09/2026|01/10/2026|10||confirmed\n"
        "LH008|SV900|GS900|10 - Toán|T2|05/10/2026|Đã khóa|150000|01/10/2026|01/11/2026|10||\n";
    { ofstream out(dir / "class.txt", ios::binary); out << oldRows; }
    {
        ofstream out(dir / "contracts.txt");
        out << "C|CTC7|CLASS|LH007|01/09/2026|150000|300000|1|Giữ nguyên phí\n"
            << "P|PAY19|CTC7|08/09/2026|125000|Đợt một\n"
            << "C|CTC8|CLASS|LH008|01/10/2026|150000|200000|0|Hủy riêng|MANUAL\n";
    }
    auto bytes = [&](string name) {
        ifstream in(dir / name, ios::binary);
        return string(istreambuf_iterator<char>(in), istreambuf_iterator<char>());
    };
    const string oldLedger = bytes("contracts.txt");
    auto classes = FileManager::loadClasses();
    ClassService service(students, tutors, classes);
    service.synchronize();
    CHECK(classes.empty() && FileManager::lockedClasses().size() == 2);
    CHECK(service.nextClassId() == "LH009" && !student.getIsMatched() && tutors[0]->getCurrentStudents() == 0);
    ContractService ledger(students, tutors, classes);
    string error;
    auto checkHistory = [&](bool open, bool secondOpen = false) {
        const auto* first = ledger.forClass("LH007");
        CHECK(first && first->id == "CTC7" && first->active == open && first->canceledWithClass == !open);
        CHECK(first && first->commission == 300000 && first->notes == "Giữ nguyên phí");
        const auto* second = ledger.forClass("LH008");
        CHECK(second && second->id == "CTC8" && second->active == secondOpen &&
              second->canceledWithClass == !secondOpen && second->commission == 300000 &&
              second->notes == "Hủy riêng");
        CHECK(ledger.outstanding("CTC8") == (secondOpen ? 300000 : 0));
        CHECK(ledger.contracts().size() == 2 && ledger.payments().size() == 1);
        CHECK(!ledger.payments().empty() && ledger.payments()[0].id == "PAY19" &&
              ledger.payments()[0].contractId == "CTC7" && ledger.payments()[0].amount == 125000);
        CHECK(ledger.totalRevenue() == 125000 && ledger.totalPaid("CTC7") == 125000);
        CHECK(ledger.outstanding("CTC7") == (open ? 175000 : 0));
    };
    CHECK(ledger.reload(error));
    checkHistory(false);
    CHECK(bytes("class.txt") == oldRows && bytes("contracts.txt") == oldLedger);
    CHECK(!ledger.addPayment({"PAY20", "CTC7", "09/09/2026", 50000, ""}, error));
    CHECK(ledger.ensureClassContracts(error));
    CHECK(bytes("contracts.txt").find("|0|Giữ nguyên phí|CLASS") != string::npos);
    CHECK(bytes("contracts.txt").find("|0|Hủy riêng|CLASS") != string::npos);
    CHECK(FileManager::saveAll(students, tutors, classes));
    const string saved = bytes("class.txt");
    CHECK(saved.find("LOCKED|LH007|") != string::npos && saved.find("LOCKED|LH008|") != string::npos);
    CHECK(saved.find("Hoàn thành") == string::npos && saved.find("Đã khóa") == string::npos);

    // Không cho mở lại lớp khi lịch lớp không còn nằm trong giờ rảnh của học sinh.
    auto changed = student;
    changed.setAvailableSchedule("T3");
    CHECK(service.updateStudent(student, changed, error));
    CHECK(!service.unlockClass("LH007", error));
    CHECK(classes.empty() && !student.getIsMatched());
    // Mở rộng lại lịch rảnh bao phủ T2 để mở khóa lớp LH007.
    changed.setAvailableSchedule("T2,T3");
    CHECK(service.updateStudent(student, changed, error));
    CHECK(service.unlockClass("LH007", error));
    CHECK(student.getAvailableSchedule() == "T2,T3");
    for (auto* item : classes) delete item;
    classes = FileManager::loadClasses();
    service.synchronize();
    CHECK(classes.size() == 1 && classes[0]->getClassID() == "LH007" &&
          classes[0]->getStatus() == TutoringClass::OPEN && classes[0]->getSchedule() == "T2" &&
          classes[0]->getTutorConsent() == "confirmed");
    CHECK(student.getIsMatched() && tutors[0]->getCurrentStudents() == 1);
    CHECK(ledger.reload(error) && ledger.ensureClassContracts(error));
    checkHistory(true);

    // Chặn mở lại lớp thứ hai trùng học sinh, gia sư, môn và lịch với lớp đang mở.
    CHECK(!service.unlockClass("LH008", error));
    CHECK(classes.size() == 1 && student.getEnrolledClasses().size() == 1);
    CHECK(service.lockClass("LH007", error));
    CHECK(service.unlockClass("LH008", error));
    CHECK(classes.size() == 1 && classes[0]->getClassID() == "LH008");
    CHECK(ledger.reload(error) && ledger.ensureClassContracts(error));
    checkHistory(false, true);
    for (auto* item : classes) delete item;
    delete tutors[0];
    FileManager::setDataDirectory("");
    fs::remove_all(dir);
}

static void testUnlockAfterProfileChanges() {
    section("Mở lại đúng lớp, hợp đồng và phiếu thu khi hai hồ sơ đã thay đổi");
    namespace fs = filesystem;
    auto dir = fs::temp_directory_path() / ("tutorflow_unlock_profiles_" + to_string(time(nullptr)));
    const bool created = fs::create_directory(dir);
    CHECK(created);
    if (!created) return;
    FileManager::setDataDirectory(dir.string());
    auto student = makeStudent({"Tiếng Anh", "Toán"}, "Hải Châu", "T2,T3", "200000");
    auto* tutor = makeTutor("GS900", "Nam", {"Anh", "Toán"}, 4, "180000", "T3 18:00-22:00", {"Hải Châu"});
    Vector<Student*> students{&student};
    Vector<Tutor*> tutors{tutor};
    {
        ofstream out(dir / "class.txt");
        out << "LOCKED|LH041|SV900|GS900|10 - Tiếng Anh|T2 18:00-19:30|07/09/2026|Đang mở|150000|01/09/2026|01/10/2026|10||\n"
            << "LOCKED|LH042|SV900|GS900|Toán, Tiếng Anh lớp 10|T3 19:30-21:00|08/09/2026|Đang mở|150000|01/09/2026|01/10/2026|10||\n";
    }
    {
        ofstream out(dir / "contracts.txt");
        out << "C|CTC41|CLASS|LH041|01/09/2026|150000|300000|0|Phí cũ|CLASS\n"
            << "P|PAY18|CTC41|08/09/2026|100000|Đợt đầu\n"
            << "C|CTC42|CLASS|LH042|01/09/2026|150000|200000|0|Hủy riêng|MANUAL\n";
    }
    auto classes = FileManager::loadClasses();
    ClassService service(students, tutors, classes);
    ContractService ledger(students, tutors, classes);
    string error;
    CHECK(classes.empty() && FileManager::lockedClasses().size() == 2 && ledger.reload(error));
    // Khi lớp bị khóa, học sinh lên khối, bỏ môn Anh và giảm ngân sách; giờ rảnh vẫn không bao phủ T2.
    auto changed = student;
    changed.setGrade("11");
    changed.setNeedSubjects({"Ngữ văn", "Toán"});
    changed.setAvailableSchedule("T3 17:00-21:00");
    changed.setBudgetPerHour("100000");
    changed.setIsLocked(true);
    CHECK(service.updateStudent(student, changed, error));
    auto profile = *tutor;
    profile.setSubjects({"Anh"});
    profile.setIsAvailable(false);
    // Gia sư đang khóa có thể xóa sạch giờ rảnh khi không còn lớp mở,
    // nhưng sau đó sẽ bị chặn nếu cố mở khóa lớp cũ cần giờ đó.
    profile.setAvailability("");
    CHECK(service.updateTutor(*tutor, profile, error));
    CHECK(!service.unlockClass("LH041", error));
    CHECK(classes.empty());
    // Cập nhật lại giờ rảnh bao phủ cả T2 và T3; vẫn giữ trạng thái khóa của HS và GS.
    changed.setAvailableSchedule("T2 18:00-20:00,T3 17:00-21:00");
    CHECK(service.updateStudent(student, changed, error));
    profile.setAvailability("T2 18:00-20:00,T3 18:00-22:00");
    CHECK(service.updateTutor(*tutor, profile, error));
    CHECK(student.getIsLocked() && !tutor->getIsAvailable() && !tutor->teachesGrade("11"));

    auto snapshot = [&] {
        auto bytes = [&](string name) {
            ifstream in(dir / name, ios::binary);
            return string(istreambuf_iterator<char>(in), istreambuf_iterator<char>());
        };
        return array<string, 4>{bytes("student.txt"), bytes("tutor.txt"), bytes("class.txt"), bytes("contracts.txt")};
    };
    const auto before = snapshot();
    const string studentRow = student.toString();
    const string tutorRow = tutor->toString();
    // Lỗi ghi hợp đồng phải giữ nguyên cả lớp, hai hồ sơ và khoản đã thu.
    { ofstream block(dir / "contracts.txt.stage"); block << "busy"; }
    CHECK(!service.unlockClass("LH041", error));
    CHECK(fs::remove(dir / "contracts.txt.stage"));
    CHECK(classes.empty() && !student.getIsMatched() && student.getEnrolledClasses().empty());
    CHECK(student.toString() == studentRow && tutor->toString() == tutorRow);
    CHECK(tutor->getCurrentStudents() == 0 && tutor->getTeachingClasses().empty());
    CHECK(snapshot() == before);
    CHECK(ledger.reload(error));
    const auto* contract = ledger.forClass("LH041");
    CHECK(contract && !contract->active && contract->canceledWithClass);
    CHECK(ledger.totalPaid("CTC41") == 100000 && ledger.outstanding("CTC41") == 0);

    CHECK(service.unlockClass("LH041", error));
    CHECK(!tutor->getIsAvailable() && tutor->getCurrentStudents() == 1 && !tutor->teachesGrade("11"));
    CHECK(tutor->getAvailability() == "T2 18:00-20:00,T3 18:00-22:00" && tutor->getRatePerHour() == "180000");
    CHECK(student.toString() == studentRow && student.getEnrolledClasses().size() == 1);
    auto savedTutors = FileManager::loadTutors();
    CHECK(savedTutors.size() == 1 && savedTutors[0]->toString() == tutor->toString());
    for (auto* item : savedTutors) delete item;
    for (auto* item : classes) delete item;
    classes = FileManager::loadClasses();
    service.synchronize();
    // Gia sư chưa dạy khối 11 nên lớp giữ khối cũ 10 và gắn cờ previousGrade.
    CHECK(classes.size() == 1 && classes[0]->getClassID() == "LH041" &&
          classes[0]->getGrade() == "10" && classes[0]->getSubject() == "10 - Tiếng Anh" &&
          classes[0]->hasPreviousGrade() &&
          classes[0]->getSchedule() == "T2 18:00-19:30" && classes[0]->getRatePerHour() == "150000");
    CHECK(service.countInvalidClasses() == 0 && service.hasAssignedSubject("SV900", "Anh"));
    CHECK(ledger.reload(error));
    const auto* restored = ledger.forClass("LH041");
    CHECK(restored && restored->id == "CTC41" && restored->active && !restored->canceledWithClass &&
          restored->hourlyRate == 150000 && restored->commission == 300000 && restored->notes == "Phí cũ");
    CHECK(ledger.payments().size() == 1 && ledger.payments()[0].id == "PAY18" &&
          ledger.payments()[0].contractId == "CTC41" && ledger.outstanding("CTC41") == 200000);

    // Chỉnh thông tin liên lạc và khóa hồ sơ độc lập với hợp đồng của lớp cũ.
    auto contact = student;
    contact.setFullName("Trần Hà An");
    contact.setPhone("0905123456");
    CHECK(service.updateStudent(student, contact, error));
    CHECK(student.getFullName() == contact.getFullName() && student.getPhone() == contact.getPhone());
    auto teacherContact = *tutor;
    teacherContact.setFullName("Nguyễn Minh Quân");
    teacherContact.setPhone("0905654321");
    CHECK(service.updateTutor(*tutor, teacherContact, error));
    CHECK(tutor->getFullName() == teacherContact.getFullName() && tutor->getPhone() == teacherContact.getPhone());
    for (bool locked : {false, true, false}) {
        contact.setIsLocked(locked);
        teacherContact.setIsAvailable(!locked);
        CHECK(service.updateStudent(student, contact, error) && student.getIsLocked() == locked);
        CHECK(service.updateTutor(*tutor, teacherContact, error) && tutor->getIsAvailable() == !locked);
        CHECK(ledger.reload(error) && ledger.find("CTC41") && ledger.find("CTC41")->active);
        CHECK(service.isAssignedTo("SV900", "GS900") && !student.getIsMatched());
        CHECK(!SubjectUtils::contains(student.getNeedSubjects(), "Anh"));
    }

    // Mỗi lượt khóa và mở đều dùng lại hợp đồng và phiếu thu ban đầu.
    for (int round = 0; round < 2; ++round) {
        CHECK(service.lockClass("LH041", error) && ledger.reload(error));
        CHECK(ledger.find("CTC41") && !ledger.find("CTC41")->active && ledger.outstanding("CTC41") == 0);
        CHECK(ledger.totalPaid("CTC41") == 100000 && classes.empty());
        CHECK(service.unlockClass("LH041", error) && ledger.reload(error));
        const auto* reopened = ledger.forClass("LH041");
        CHECK(reopened && reopened->active && reopened->id == "CTC41" &&
              reopened->commission == 300000 && reopened->hourlyRate == 150000);
        CHECK(ledger.payments().size() == 1 && ledger.payments()[0].id == "PAY18" &&
              ledger.payments()[0].contractId == "CTC41" && ledger.outstanding("CTC41") == 200000);
        CHECK(ledger.contracts().size() == 2 && classes.size() == 1 && FileManager::lockedClasses().size() == 1);
    }

    // Giữ kiểu tên có hậu tố, thứ tự môn và lịch cũ trong lớp nhiều môn.
    CHECK(service.lockClass("LH041", error));
    const auto locked = snapshot();
    { ofstream block(dir / "contracts.txt.stage"); block << "busy"; }
    CHECK(!service.unlockClass("LH042", error));
    CHECK(fs::remove(dir / "contracts.txt.stage"));
    CHECK(classes.empty() && snapshot() == locked && ledger.reload(error));
    CHECK(ledger.find("CTC42") && !ledger.find("CTC42")->active && ledger.outstanding("CTC42") == 0);
    CHECK(service.unlockClass("LH042", error));
    CHECK(classes.size() == 1 && classes[0]->getGrade() == "10" && classes[0]->hasPreviousGrade() &&
          classes[0]->getSubject() == "Toán, Tiếng Anh lớp 10" && classes[0]->getSchedule() == "T3 19:30-21:00");
    CHECK(student.getGrade() == "11" && student.getAvailableSchedule() == "T2 18:00-20:00,T3 17:00-21:00");
    CHECK(!student.getIsMatched() && service.countInvalidClasses() == 0);
    CHECK(!SubjectUtils::contains(tutor->getSubjects(), "Toán") && student.getBudgetPerHour() == "100000");
    CHECK(ledger.reload(error) && ledger.contracts().size() == 2 && ledger.totalRevenue() == 100000);
    const auto* other = ledger.forClass("LH042");
    CHECK(other && other->id == "CTC42" && other->active && !other->canceledWithClass &&
          other->notes == "Hủy riêng" && other->hourlyRate == 150000 && other->commission == 300000);
    CHECK(!ledger.cancel("CTC42", error));
    CHECK(ledger.outstanding("CTC42") == 300000 && ledger.totalRevenue() == 100000);
    // Hồ sơ đã khác với lớp cũ ở một số điểm. Vẫn ngăn thay đổi làm mất thêm môn hoặc lịch.
    auto loseMath = student;
    loseMath.setNeedSubjects({"Ngữ văn"});
    CHECK(!service.updateStudent(student, loseMath, error));
    auto loseEnglish = *tutor;
    loseEnglish.setSubjects({"Ngữ văn"});
    CHECK(!service.updateTutor(*tutor, loseEnglish, error));
    auto loseStudentSlot = student;
    loseStudentSlot.setAvailableSchedule("T4 17:00-21:00");
    CHECK(!service.updateStudent(student, loseStudentSlot, error));
    auto loseTutorSlot = *tutor;
    loseTutorSlot.setAvailability("T4 18:00-22:00");
    CHECK(!service.updateTutor(*tutor, loseTutorSlot, error));
    CHECK(SubjectUtils::contains(student.getNeedSubjects(), "Toán") && SubjectUtils::contains(tutor->getSubjects(), "Anh"));
    CHECK(student.getAvailableSchedule() == "T2 18:00-20:00,T3 17:00-21:00" &&
          tutor->getAvailability() == "T2 18:00-20:00,T3 18:00-22:00");
    CHECK(service.lockClass("LH042", error) && ledger.reload(error) && ledger.find("CTC42") && !ledger.find("CTC42")->active);
    CHECK(service.unlockClass("LH042", error) && ledger.reload(error) && ledger.find("CTC42") && ledger.find("CTC42")->active);
    for (auto* item : classes) delete item;
    delete tutor;
    FileManager::setDataDirectory("");
    fs::remove_all(dir);
}

static void testTutorGradeCatchupAndAvailability() {
    section("Đối chiếu sĩ số, thay đổi khối dạy và mở lại lớp thiếu lịch");
    namespace fs = filesystem;
    const auto dir = fs::temp_directory_path() / ("tutorflow_grade_catchup_" + to_string(time(nullptr)));
    const bool created = fs::create_directory(dir);
    CHECK(created);
    if (!created) return;
    FileManager::setDataDirectory(dir.string());
    const string hours = "T2 18:00-20:00";
    CHECK(!ScheduleUtils::isSubset("T2", hours));
    CHECK(ScheduleUtils::isSubset("T2 19:00-20:00", "T2 15:00-16:00,T2 19:00-21:00"));
    CHECK(!ScheduleUtils::isSubset("T2 15:30-19:30", "T2 15:00-16:00,T2 19:00-21:00"));

    auto student = makeStudent({"Tiếng Anh"}, "Hải Châu", hours, "200000");
    student.setGradeYear(2025);
    auto other = student;
    other.setPersonID("SV901");
    Vector<Student*> students{&student, &other};
    auto* tutor = makeTutor("GS900", "Nam", {"Anh"}, 4, "150000", hours, {"Hải Châu"});
    Vector<Tutor*> tutors{tutor};
    Vector<TutoringClass*> classes;
    ClassService service(students, tutors, classes);
    string error;

    // Sĩ số ghi trong hồ sơ có thể cũ theo cả hai chiều.
    tutor->setCurrentStudents(MatchingService::kMaxStudentsPerTutor);
    CHECK(service.canReceiveStudents(*tutor));
    auto matches = MatchingService::analyzeForSubjects(student, tutors, {"Anh"}, &service);
    CHECK(matches.eligibleCandidates.size() == 1 && matches.eligibleCandidates[0].adjustment == 0);
    CHECK(service.create(makeClass("LH041", "SV900", "GS900", TutoringClass::OPEN,
                                   "10 - Tiếng Anh", "T2 18:00-19:00"), error));
    tutor->setCurrentStudents(0);
    matches = MatchingService::analyzeForSubjects(other, tutors, {"Anh"}, &service);
    CHECK(matches.eligibleCandidates.size() == 1 && matches.eligibleCandidates[0].adjustment == -1);
    service.synchronize();
    ContractService ledger(students, tutors, classes);
    CHECK(service.advanceSchoolYear(2026, error));
    CHECK(classes.size() == 1 && classes[0]->hasPreviousGrade() && classes[0]->getGrade() == "10");
    CHECK(student.getGrade() == "11" && student.getIsMatched());
    CHECK(service.classWarnings().empty()); // Thỏa thuận cũ vẫn khớp khối và môn đã lưu.
    auto invalid = student;
    invalid.registerSubject("Tiếng Việt");
    CHECK(!service.updateStudent(student, invalid, error));
    auto revised = *tutor;
    revised.setTeachingGrades({"11"});
    { ofstream block(dir / "class.txt.stage"); block << "busy"; }
    CHECK(!service.updateTutor(*tutor, revised, error));
    CHECK(fs::remove(dir / "class.txt.stage"));
    CHECK(tutor->teachesGrade("10") && !tutor->teachesGrade("11"));
    CHECK(classes.size() == 1 && classes[0]->hasPreviousGrade() && classes[0]->getSubject() == "10 - Tiếng Anh");
    CHECK(service.updateTutor(*tutor, revised, error));
    CHECK(classes.size() == 1 && !classes[0]->hasPreviousGrade() && classes[0]->getGrade() == "11" &&
          classes[0]->getSubject() == "11 - Tiếng Anh" && classes[0]->getSchedule() == "T2 18:00-19:00");
    CHECK(service.countInvalidClasses() == 0 && student.getIsMatched());
    CHECK(ledger.reload(error) && ledger.contracts().size() == 1 &&
          ledger.find("CTC41") && ledger.find("CTC41")->active);
    auto saved = FileManager::loadClasses();
    CHECK(saved.size() == 1 && saved[0]->getGrade() == "11" && !saved[0]->hasPreviousGrade());
    for (auto* item : saved) delete item;

    // Lớp mở lại sau khi gia sư đã bỏ môn, đến khi bổ sung môn thì tự bắt kịp khối.
    CHECK(service.lockClass("LH041", error));
    revised.setTeachingGrades({"11", "12"});
    revised.setSubjects({"Toán"});
    CHECK(service.updateTutor(*tutor, revised, error));
    CHECK(service.advanceSchoolYear(2027, error));
    CHECK(service.unlockClass("LH041", error));
    CHECK(classes.size() == 1 && classes[0]->hasPreviousGrade() && classes[0]->getGrade() == "11");
    CHECK(service.classWarnings().count("LH041") && !service.hasBlockingConflicts());
    revised.setSubjects({"Toán", "Tiếng Anh"});
    CHECK(service.updateTutor(*tutor, revised, error));
    CHECK(classes.size() == 1 && !classes[0]->hasPreviousGrade() && classes[0]->getGrade() == "12" &&
          classes[0]->getSubject() == "12 - Tiếng Anh");
    CHECK(service.classWarnings().empty());

    CHECK(service.lockClass("LH041", error));
    auto locked = FileManager::lockedClasses();
    CHECK(locked.size() == 1);
    if (locked.size() == 1) {
        locked[0].setSchedule("");
        { ofstream out(dir / "class.txt"); out << "LOCKED|" << locked[0].toString() << '\n'; }
        CHECK(ledger.reload(error) && ledger.find("CTC41") && !ledger.find("CTC41")->active);
        CHECK(service.unlockClass("LH041", error));
        CHECK(classes.size() == 1 && classes[0]->getSchedule().empty());
        CHECK(ledger.reload(error) && ledger.find("CTC41") && ledger.find("CTC41")->active);
    }
    for (auto* item : classes) delete item;
    delete tutor;
    FileManager::setDataDirectory("");
    fs::remove_all(dir);
}

static void testOpenClassWithLegacyCancellation() {
    section("Lớp đang mở phải khôi phục hợp đồng đã hủy riêng, giữ mã, phí và phiếu thu");
    namespace fs = filesystem;
    const auto dir = fs::temp_directory_path() / ("tutorflow_open_legacy_" + to_string(time(nullptr)));
    const bool created = fs::create_directory(dir);
    CHECK(created);
    if (!created) return;
    FileManager::setDataDirectory(dir.string());
    auto student = makeStudent({"Toán"}, "Hải Châu", "T2", "200000");
    auto other = makeStudent({"Toán"}, "Hải Châu", "T3", "200000");
    other.setPersonID("SV901");
    auto* tutor = makeTutor("GS900", "Nam", {"Toán"}, 4, "140000", "T2,T3", {"Hải Châu"});
    Vector<Student*> students{&student, &other};
    Vector<Tutor*> tutors{tutor};
    Vector<TutoringClass*> classes;
    {
        ofstream out(dir / "class.txt");
        out << "LH001|SV900|GS900|10 - Toán|T2|07/09/2026|Đang mở|140000|01/09/2026|01/09/2026|10||\n"
            << "LH091|SV901|GS900|10 - Toán|T3|08/09/2026|Đang mở|140000|01/09/2026|01/09/2026|10||\n";
    }
    classes = FileManager::loadClasses();
    const string legacy =
        "C|CTC1|CLASS|LH001|01/09/2026|140000|400000|0|Hủy phí lớp học thử|MANUAL\n"
        "C|CTC91|CLASS|LH091|01/09/2026|140000|300000|0||MANUAL\n"
        "P|PAY25|CTC91|08/09/2026|300000|Chuyển khoản\n";
    { ofstream out(dir / "contracts.txt", ios::binary); out << legacy; }
    auto contents = [&] {
        ifstream in(dir / "contracts.txt", ios::binary);
        return string(istreambuf_iterator<char>(in), istreambuf_iterator<char>());
    };
    string error;
    ClassService service(students, tutors, classes);
    service.synchronize();
    ContractService ledger(students, tutors, classes);
    auto checkOpen = [&] {
        const auto* first = ledger.forClass("LH001");
        const auto* paid = ledger.forClass("LH091");
        CHECK(first && first->active && !first->canceledWithClass && first->id == "CTC1" &&
              first->notes == "Hủy phí lớp học thử" && first->commission == 280000);
        CHECK(paid && paid->active && !paid->canceledWithClass && paid->id == "CTC91" &&
              paid->hourlyRate == 140000 && paid->commission == 300000);
        CHECK(ledger.contracts().size() == 2 && ledger.payments().size() == 1 &&
              ledger.payments()[0].id == "PAY25" && ledger.payments()[0].contractId == "CTC91");
        CHECK(ledger.totalRevenue() == 300000 && ledger.outstanding("CTC1") == 280000 &&
              ledger.outstanding("CTC91") == 0 && ledger.totalPaid("CTC91") == 300000);
    };
    CHECK(ledger.reload(error) && contents() == legacy);
    checkOpen();
    // Ép lỗi ghi lúc đồng bộ. Không thay tệp gốc và vẫn có thể thử lại.
    CHECK(fs::create_directory(dir / "contracts.txt.tmp"));
    CHECK(!ledger.ensureClassContracts(error) && contents() == legacy);
    CHECK(fs::remove(dir / "contracts.txt.tmp"));
    CHECK(ledger.ensureClassContracts(error));
    const string saved = contents();
    CHECK(saved.find("|MANUAL") == string::npos);
    CHECK(saved.find("C|CTC1|CLASS|LH001|01/09/2026|140000|280000|1|Hủy phí lớp học thử") != string::npos);
    CHECK(saved.find("C|CTC91|CLASS|LH091|01/09/2026|140000|300000|1|") != string::npos);
    CHECK(ledger.reload(error) && ledger.ensureClassContracts(error) && saved == contents());
    checkOpen();
    CHECK(service.lockClass("LH001", error) && ledger.reload(error));
    CHECK(ledger.find("CTC1") && !ledger.find("CTC1")->active && ledger.outstanding("CTC1") == 0);
    CHECK(ledger.find("CTC91") && ledger.find("CTC91")->active && ledger.totalRevenue() == 300000);
    CHECK(service.unlockClass("LH001", error) && ledger.reload(error));
    checkOpen();
    for (auto* lesson : classes) delete lesson;
    delete tutor;
    FileManager::setDataDirectory("");
    fs::remove_all(dir);
}

static void testContractReloadConsistency() {
    section("Sổ hợp đồng UTF-8, đối chiếu học phí lớp mở và lớp khóa trước khi thu");
    namespace fs = filesystem;
    const auto dir = fs::temp_directory_path() / ("tutorflow_ledger_rate_" + to_string(time(nullptr)));
    const bool created = fs::create_directory(dir);
    CHECK(created);
    if (!created) return;
    FileManager::setDataDirectory(dir.string());
    auto student = makeStudent({"Toán"}, "Hải Châu", "T2", "200000");
    auto* tutor = makeTutor("GS900", "Nam", {"Toán"}, 4, "180000", "T2", {"Hải Châu"});
    auto lesson = makeClass("LH001", student.getPersonID(), "GS900", TutoringClass::OPEN,
                            "10 - Toán", "T2", "150000");
    Vector<Student*> students{&student};
    Vector<Tutor*> tutors{tutor};
    Vector<TutoringClass*> classes{&lesson};
    const string original = "\xEF\xBB\xBF" "C|CTC1|CLASS|LH001|01/09/2026|150000|300000|1|\r\n"
                            "P|PAY1|CTC1|02/09/2026|100000|Đợt đầu\r\n";
    { ofstream out(dir / "contracts.txt", ios::binary); out << original; }
    auto content = [&] {
        ifstream in(dir / "contracts.txt", ios::binary);
        return string(istreambuf_iterator<char>(in), istreambuf_iterator<char>());
    };
    string error;
    ContractService ledger(students, tutors, classes);
    CHECK(ledger.reload(error) && ledger.ensureClassContracts(error));
    CHECK(ledger.totalPaid("CTC1") == 100000 && ledger.outstanding("CTC1") == 200000);
    CHECK(content() == original && !ContractService::hasSavedReference("CLASS", "LH002"));
    PaymentRecord second{"PAY2", "CTC1", "03/09/2026", 50000, ""};
    // Giữ nguyên chứng từ cũ nếu lớp bị thay đổi hoặc hồ sơ biến mất.
    students.clear();
    CHECK(!ledger.addPayment(second, error));
    students.push_back(&student);
    CHECK(content() == original && ledger.payments().size() == 1);
    lesson.setRatePerHour("160000");
    CHECK(!ledger.reload(error) && !ledger.ensureClassContracts(error));
    CHECK(!ledger.addPayment(second, error) && ledger.totalRevenue() == 100000);
    CHECK(content() == original);
    classes.clear();
    auto saveLocked = [&] {
        ofstream out(dir / "class.txt", ios::binary);
        out << "LOCKED|" << lesson.toString() << '\n';
    };
    saveLocked();
    CHECK(!ledger.reload(error) && !ledger.addPayment(second, error));
    CHECK(content() == original && ledger.payments().size() == 1);
    lesson.setRatePerHour("150000");
    saveLocked();
    CHECK(ledger.reload(error) && ledger.ensureClassContracts(error));
    CHECK(ledger.reload(error) && ledger.find("CTC1") && ledger.find("CTC1")->canceledWithClass);
    CHECK(ledger.totalPaid("CTC1") == 100000 && ledger.outstanding("CTC1") == 0);
    CHECK(!ledger.addPayment(second, error) && ledger.payments().size() == 1);
    delete tutor;
    FileManager::setDataDirectory("");
    fs::remove_all(dir);
}

static void testReferencedIdsStayReserved() {
    section("Không cấp lại mã hồ sơ còn gắn với lớp hoặc hợp đồng cũ");
    namespace fs = filesystem;
    auto dir = fs::temp_directory_path() / ("tutorflow_reserved_ids_" + to_string(time(nullptr)));
    const bool created = fs::create_directory(dir);
    CHECK(created);
    if (!created) return;
    FileManager::setDataDirectory(dir.string());
    Vector<Student*> students;
    Vector<Tutor*> tutors;
    auto open = makeClass("LH003", "SV006", "GS007", TutoringClass::OPEN, "10 - Toán", "T2");
    Vector<TutoringClass*> classes{&open};
    ClassService service(students, tutors, classes);
    CHECK(service.nextStudentId() == "SV007" && service.nextTutorId() == "GS008");
    {
        ofstream out(dir / "class.txt");
        out << "LOCKED|" << makeClass("LH004", "SV008", "GS009", TutoringClass::OPEN, "10 - Toán", "T3").toString() << "\n";
    }
    CHECK(service.nextStudentId() == "SV009" && service.nextTutorId() == "GS010");
    {
        ofstream out(dir / "contracts.txt");
        out << "C|CTS1|STUDENT|SV085|07/09/2026|0|50000|0|Học sinh\n"
            << "C|CTT1|TUTOR|GS020|07/09/2026|0|50000|0|Gia sư\n"
            << "C|CTC15|CLASS|LH015|07/09/2026|150000|50000|0|Lớp học\n";
    }
    CHECK(service.nextStudentId() == "SV086" && service.nextTutorId() == "GS021");
    CHECK(service.nextClassId() == "LH016");
    FileManager::setDataDirectory("");
    fs::remove_all(dir);
}

static void testSchoolYearPromotion() {
    section("Lên khối theo năm học, giữ thỏa thuận cũ và cập nhật lớp khi mở khóa");
    CHECK(GradeUtils::schoolYear(2026, 8) == 2025);
    CHECK(GradeUtils::schoolYear(2026, 9) == 2026);
    CHECK(GradeUtils::schoolYear(2027, 1) == 2026);
    const int today = Validator::localToday();
    const int year = GradeUtils::schoolYear(today / 10000, today / 100 % 100);
    namespace fs = filesystem;
    auto dir = fs::temp_directory_path() / ("tutorflow_school_year_" + to_string(time(nullptr)));
    const bool created = fs::create_directory(dir);
    CHECK(created);
    if (!created) return;
    FileManager::setDataDirectory(dir.string());

    Vector<Student*> students;
    Vector<Tutor*> tutors;
    Vector<TutoringClass*> classes;
    ClassService service(students, tutors, classes);
    string error;
    auto addStudent = [&](string id, string grade, Vector<string> subjects) {
        auto* student = new Student(makeStudent(subjects, "Hải Châu", "T2,T3,T4,T5", "200000"));
        student->setPersonID(id);
        student->setGrade(grade);
        students.push_back(student);
    };
    addStudent("SV900", "5", {"Toán", "Anh", "Tiếng Việt", "Tin học"});
    addStudent("SV901", "3", {"Toán"});
    students[1]->setIsLocked(true);
    addStudent("SV902", "11", {"Toán"});
    students[2]->setGradeYear(year - 3);
    auto addLesson = [&](string number, string subject, string day, Vector<string> grades) {
        const string slot = day + " 18:00-19:30";
        auto* tutor = makeTutor("GS" + number, "Nam", {subject}, 4, "150000", slot, {"Hải Châu"});
        tutor->setTeachingGrades(grades);
        tutors.push_back(tutor);
        CHECK(service.create(makeClass("LH" + number, "SV900", tutor->getPersonID(),
                                       TutoringClass::OPEN, "5 - " + subject, slot), error));
    };
    addLesson("001", "Toán", "T2", {"5", "7", "8", "9"});
    addLesson("002", "Anh", "T3", {"5"});
    addLesson("003", "Tiếng Việt", "T4", {"5", "7"});
    addLesson("004", "Tin học", "T5", {"5", "7", "8", "9"});
    CHECK(service.lockClass("LH004", error));

    auto clearLists = [&] {
        for (auto* item : classes) delete item;
        for (auto* item : tutors) delete item;
        for (auto* item : students) delete item;
        classes.clear();
        tutors.clear();
        students.clear();
    };
    auto reopen = [&] {
        clearLists();
        FileManager::setDataDirectory(dir.string());
        students = FileManager::loadStudents();
        tutors = FileManager::loadTutors();
        classes = FileManager::loadClasses();
        service.synchronize();
        CHECK(FileManager::storageError().empty() && FileManager::skippedLineCount() == 0);
        CHECK(students.size() == 3 && tutors.size() == 4 && classes.size() == 3);
        CHECK(service.countInvalidClasses() == 0);
    };
    // Hồ sơ cũ chỉ ghi mốc ở lần đầu, không suy khối từ ngày sinh.
    reopen();
    CHECK(students.size() == 3 && students[0]->getGradeYear() == 0 && students[1]->getGradeYear() == 0);
    CHECK(service.advanceSchoolYear(year - 3, error));
    reopen();
    CHECK(students.size() == 3 && students[0]->getGrade() == "5" && students[0]->getGradeYear() == year - 3 &&
          students[1]->getGrade() == "3" && students[1]->getGradeYear() == year - 3);

    { ofstream block(dir / "class.txt.stage"); block << "busy"; }
    CHECK(!service.advanceSchoolYear(year - 1, error));
    CHECK(fs::remove(dir / "class.txt.stage"));
    CHECK(students.size() == 3 && students[0]->getGrade() == "5" && students[1]->getGradeYear() == year - 3);
    CHECK(classes.size() == 3 && classes[0]->getSubject() == "5 - Toán" && !classes[1]->hasPreviousGrade());
    reopen();
    CHECK(students.size() == 3 && students[1]->getGrade() == "3" && students[2]->getGrade() == "11");
    CHECK(service.advanceSchoolYear(year - 1, error));
    reopen();
    CHECK(students.size() == 3 && students[1]->getGrade() == "5" && students[1]->getGradeYear() == year - 1);
    CHECK(classes.size() == 3 && classes[0]->getGrade() == "7" && classes[1]->hasPreviousGrade());
    CHECK(service.advanceSchoolYear(year - 1, error));
    CHECK(service.advanceSchoolYear(year - 2, error));
    CHECK(students.size() == 3 && students[0]->getGrade() == "7" && students[1]->getIsLocked() &&
          students[1]->getGrade() == "5" && students[1]->getGradeYear() == year - 1 &&
          students[2]->getGrade() == "12" && students[2]->getGradeYear() == year - 1);
    // Gia sư Anh chỉ dạy khối 5, còn môn Tiếng Việt không phù hợp với khối 7.
    CHECK(classes.size() == 3 && classes[0]->getGrade() == "7" && classes[0]->getSubject() == "7 - Toán" &&
          !classes[0]->hasPreviousGrade());
    CHECK(classes.size() == 3 && classes[1]->getGrade() == "5" && classes[1]->getSubject() == "5 - Anh" &&
          classes[1]->hasPreviousGrade());
    CHECK(classes.size() == 3 && classes[2]->getGrade() == "5" && classes[2]->getSubject() == "5 - Tiếng Việt" &&
          classes[2]->hasPreviousGrade());
    auto locked = FileManager::lockedClasses();
    CHECK(locked.size() == 1 && locked[0].getGrade() == "5" && locked[0].getSubject() == "5 - Tin học");
    CHECK(service.unlockClass("LH004", error));
    CHECK(classes.size() == 4 && classes[3]->getGrade() == "7" && classes[3]->getSubject() == "7 - Tin học" &&
          !classes[3]->hasPreviousGrade() && service.countInvalidClasses() == 0);

    // Sửa khối trong năm hiện tại phải đặt lại mốc trước lần tự động lên khối kế tiếp.
    if (students.size() == 3) {
        auto corrected = *students[1];
        corrected.setGrade("4");
        CHECK(service.updateStudent(*students[1], corrected, error));
        CHECK(students[1]->getGradeYear() == year);
        CHECK(service.advanceSchoolYear(year, error) && students[1]->getGrade() == "4");
        CHECK(service.advanceSchoolYear(year + 1, error) && students[1]->getGrade() == "5");
        CHECK(students[2]->getGrade() == "12" && service.countInvalidClasses() == 0);
    }

    // Khi mở lại lớp, gia sư chỉ dạy khối 5 nên giữ khối cũ và gắn cờ previousGrade.
    CHECK(service.lockClass("LH002", error));
    reopen();
    CHECK(service.unlockClass("LH002", error));
    CHECK(tutors.size() == 4 && tutors[1]->teachesGrade("5") && !tutors[1]->teachesGrade("9"));
    CHECK(classes.size() == 4 && classes[3]->hasPreviousGrade() && classes[3]->getGrade() == "5" &&
          classes[3]->getSubject() == "5 - Anh");
    CHECK(service.countInvalidClasses() == 0);
    clearLists();
    FileManager::setDataDirectory("");
    fs::remove_all(dir);
}

static void testEnsureClassContracts() {
    section("Đồng bộ hợp đồng và mở khóa lớp từ dữ liệu cũ");
    namespace fs = filesystem;
    auto dir = fs::temp_directory_path() / ("tutorflow_legacy_contracts_" + to_string(time(nullptr)));
    bool created = fs::create_directory(dir);
    CHECK(created);
    if (!created) return;
    FileManager::setDataDirectory(dir.string());

    Vector<Student*> students;
    Vector<Tutor*> tutors;
    // Các lớp cũ vẫn giữ học phí lúc ghép, dù giá hiện tại của gia sư đã đổi.
    {
        ofstream out(dir / "class.txt");
        for (int i = 1; i <= 6; ++i) {
            const auto suffix = to_string(900 + i);
            auto* student = new Student(makeStudent({"Toán"}, "Hải Châu", "T2", "200000"));
            student->setPersonID("SV" + suffix);
            students.push_back(student);
            tutors.push_back(makeTutor("GS" + suffix, "Nam", {"Toán"}, 4, "180000", "T2", {"Hải Châu"}));
            auto lesson = makeClass("LH00" + to_string(i), "SV" + suffix, "GS" + suffix,
                                    TutoringClass::OPEN, "10 - Toán", "T2", "150000");
            lesson.setGrade("10");
            lesson.setStartDate("08/09/2026");
            if (i >= 5) out << "DELETED|";
            out << lesson.toString() << '\n';
        }
    }
    {
        ofstream out(dir / "contracts.txt");
        out << "C|CTC4|CLASS|LH001|03/09/2026|150000|200000|1|Đã thu một phần\n"
            << "P|PAY7|CTC4|04/09/2026|50000|Chuyển khoản\n"
            << "C|CTC5|CLASS|LH002|04/09/2026|150000|250000|0|Hủy thủ công\n"
            << "DELETED|C|CTC8|CLASS|LH003|05/09/2026|150000|0|1|Lớp cũ\n"
            << "DELETED|C|CTC9|CLASS|LH005|06/09/2026|150000|350000|0|Đã xóa cùng lớp\n";
    }
    auto classes = FileManager::loadClasses();
    CHECK(classes.size() == 4 && FileManager::lockedClasses().size() == 2);
    ClassService service(students, tutors, classes);
    service.synchronize();
    CHECK(FileManager::saveAll(students, tutors, classes));
    ContractService ledger(students, tutors, classes);
    string error;
    CHECK(ledger.reload(error));
    CHECK(ledger.contracts().size() == 2 && ledger.deletedContracts().size() == 2);
    CHECK(ledger.find("CTC4") && ledger.find("CTC4")->referenceId == "LH001");
    CHECK(ledger.totalPaid("CTC4") == 50000);
    CHECK(!ledger.create({"", "CLASS", "LH003", "01/09/2026", 150000, 0, true, ""}, error));
    auto contents = [&] {
        ifstream in(dir / "contracts.txt", ios::binary);
        return string(istreambuf_iterator<char>(in), istreambuf_iterator<char>());
    };

    // Phải hoàn tác cả việc đổi mã, lấy lại hợp đồng LH003 và bổ sung hợp đồng LH004.
    const string original = contents();
    CHECK(fs::create_directory(dir / "contracts.txt.tmp"));
    CHECK(!ledger.ensureClassContracts(error));
    CHECK(ledger.contracts().size() == 2 && ledger.deletedContracts().size() == 2);
    CHECK(ledger.find("CTC4") && ledger.find("CTC4")->referenceId == "LH001");
    CHECK(ledger.totalPaid("CTC4") == 50000 && !ledger.find("CTC1") && !ledger.find("CTC3"));
    CHECK(ledger.forClass("LH005", true) && ledger.forClass("LH005", true)->id == "CTC9");
    CHECK(contents() == original);
    fs::remove(dir / "contracts.txt.tmp");
    CHECK(ledger.reload(error));
    CHECK(ledger.ensureClassContracts(error));
    CHECK(ledger.contracts().size() == 6 && ledger.deletedContracts().empty());
    CHECK(ledger.totalPaid("CTC1") == 50000 && ledger.totalPaid("CTC4") == 0);
    CHECK(ledger.reload(error));
    const string synced = contents();
    CHECK(fs::create_directory(dir / "contracts.txt.tmp"));
    CHECK(ledger.ensureClassContracts(error));
    CHECK(contents() == synced && ledger.contracts().size() == 6);
    fs::remove(dir / "contracts.txt.tmp");
    const auto* paid = ledger.find("CTC1");
    CHECK(paid && paid->active && paid->referenceId == "LH001" && paid->issuedDate == "03/09/2026" &&
          paid->commission == 200000 && paid->notes == "Đã thu một phần");
    CHECK(ledger.payments().size() == 1 && ledger.payments()[0].id == "PAY7" &&
          ledger.payments()[0].contractId == "CTC1" && ledger.payments()[0].notes == "Chuyển khoản");
    CHECK(ledger.totalRevenue() == 50000 && ledger.outstanding("CTC1") == 150000);
    const auto* second = ledger.find("CTC2");
    CHECK(second && second->active && !second->canceledWithClass && second->referenceId == "LH002" &&
          second->commission == 300000 && second->notes == "Hủy thủ công");
    CHECK(ledger.outstanding("CTC2") == 300000);
    CHECK(!ledger.remove("CTC2", error));
    const auto* recovered = ledger.find("CTC3");
    CHECK(recovered && recovered->active && recovered->referenceId == "LH003" &&
          recovered->issuedDate == "05/09/2026" && recovered->commission == 300000 &&
          recovered->notes == "Lớp cũ");
    const auto* generated = ledger.find("CTC4");
    CHECK(generated && generated->active && generated->type == "CLASS" &&
          generated->referenceId == "LH004" && generated->issuedDate == "01/09/2026" &&
          generated->hourlyRate == 150000 && generated->commission == 300000);
    const auto* locked = ledger.forClass("LH005");
    CHECK(locked && !locked->active && locked->canceledWithClass && locked->id == "CTC5" &&
          locked->commission == 300000 && ledger.outstanding(locked->id) == 0);
    const auto* missing = ledger.forClass("LH006");
    CHECK(missing && !missing->active && missing->canceledWithClass && missing->id == "CTC6" &&
          missing->commission == 300000 && ledger.outstanding(missing->id) == 0);

    // Mở lại lớp phải cập nhật lịch dạy và số học sinh của đúng gia sư.
    CHECK(tutors[4]->getCurrentStudents() == 0 && tutors[5]->getCurrentStudents() == 0);
    CHECK(service.unlockClass("LH005", error));
    CHECK(ledger.reload(error));
    const auto* restored = ledger.find("CTC5");
    CHECK(restored && restored->active && restored->referenceId == "LH005" &&
          restored->issuedDate == "06/09/2026" && restored->hourlyRate == 150000 &&
          restored->commission == 300000 && restored->notes == "Đã xóa cùng lớp");
    CHECK(ledger.deletedContracts().empty());
    CHECK(service.unlockClass("LH006", error));
    CHECK(ledger.reload(error));
    const auto* added = ledger.find("CTC6");
    CHECK(added && added->active && added->referenceId == "LH006" &&
          added->issuedDate == "01/09/2026" && added->hourlyRate == 150000 && added->commission == 300000);
    CHECK(ledger.outstanding("CTC6") == 300000);
    CHECK(classes.size() == 6 && ledger.contracts().size() == 6 && ledger.totalRevenue() == 50000);
    CHECK(service.isAssignedTo("SV905", "GS905") && service.isAssignedTo("SV906", "GS906"));
    CHECK(tutors[4]->getCurrentStudents() == 1 && tutors[5]->getCurrentStudents() == 1);
    CHECK(service.countInvalidClasses() == 0 && ledger.outstanding("CTC5") == 300000);
    CHECK(FileManager::lockedClasses().empty() && ledger.deletedContracts().empty());
    CHECK(ledger.find("CTC2") && ledger.find("CTC2")->active);
    for (auto* item : classes) delete item;
    for (auto* item : tutors) delete item;
    for (auto* item : students) delete item;
    FileManager::setDataDirectory("");
    fs::remove_all(dir);
}

static void testFirstLessonAfterPayment() {
    section("Lớp chưa bắt đầu phải giữ buổi đầu khi đã từng thu tiền");
    CHECK(ScheduleUtils::includesDate("T5", "29/02/2024"));
    CHECK(!ScheduleUtils::includesDate("T2,T3,T4,T5,T6,T7,CN", "29/02/2100"));
    CHECK(ScheduleUtils::includesDate("CN 08:00-10:00", "01/03/2026"));
    CHECK(ScheduleUtils::includesDate("T2,T4", "31/01/2095"));
    CHECK(!ScheduleUtils::includesDate("T3", "31/01/2095"));
    namespace fs = filesystem;
    auto dir = fs::temp_directory_path() / ("tutorflow_first_lesson_" + to_string(time(nullptr)));
    const bool created = fs::create_directory(dir);
    CHECK(created);
    if (!created) return;
    FileManager::setDataDirectory(dir.string());
    auto student = makeStudent({"Toán"}, "Hải Châu", "T2,T3", "200000");
    auto* tutor = makeTutor("GS001", "Nam", {"Toán"}, 4, "150000", "T2,T3", {"Hải Châu"});
    Vector<Student*> students{&student};
    Vector<Tutor*> tutors{tutor};
    Vector<TutoringClass*> classes;
    ClassService service(students, tutors, classes);
    string error;
    auto draft = makeClass("LH001", "SV900", "GS001", TutoringClass::OPEN, "10 - Toán", "T3 08:00-09:00");
    draft.setGrade("10");
    draft.setStartDate("31/01/2095"); // Thứ Hai, buổi thứ Ba sẽ thuộc tháng sau.
    CHECK(!service.create(draft, error));
    draft.setSchedule("T2 08:00-09:00");
    CHECK(service.create(draft, error));
    auto tuesday = draft;
    tuesday.setSchedule("T3 08:00-09:00");
    tuesday.setStartDate("01/02/2095");
    CHECK(service.update("LH001", tuesday, error)); // Chưa có phiếu nên đổi cả lịch và ngày được.
    CHECK(service.update("LH001", draft, error));
    ContractService ledger(students, tutors, classes);
    auto* old = ledger.forClass("LH001");
    CHECK(old);
    if (old) {
        CHECK(old->commission == 300000);
        CHECK(ledger.addPayment({"", "CTC1", "02/09/2026", 100000, ""}, error));
        CHECK(!service.update("LH001", tuesday, error));
        tuesday.setStartDate("31/01/2095");
        CHECK(!service.update("LH001", tuesday, error) && error.find("ngày bắt đầu") != string::npos);
        CHECK(ledger.voidPayment("PAY1", "Đã ghi nhầm", error));
        CHECK(!service.update("LH001", tuesday, error));
        draft.setSchedule("T2 10:00-11:00,T3 08:00-09:00");
        CHECK(service.update("LH001", draft, error)); // Vẫn giữ đúng thứ của ngày đầu tiên.
        auto saved = FileManager::loadClasses();
        CHECK(saved.size() == 1 && saved[0]->getStartDate() == "31/01/2095" &&
              saved[0]->getSchedule() == draft.getSchedule());
        for (auto* item : saved) delete item;
    }
    for (auto* item : classes) delete item;
    delete tutor;
    FileManager::setDataDirectory("");
    fs::remove_all(dir);
}

static void testClassChangesAndReceipts() {
    section("Khóa ghép lớp, bổ sung môn, dời ngày học và hủy phiếu thu");
    namespace fs = filesystem;
    auto dir = fs::temp_directory_path() / ("tutorflow_changes_" + to_string(time(nullptr)));
    bool created = fs::create_directory(dir);
    CHECK(created);
    if (!created) return;
    FileManager::setDataDirectory(dir.string());
    const string hours = "T2 14:00-21:00";
    auto student = makeStudent({"Toán", "Anh"}, "Hải Châu", hours, "200000");
    Vector<Student*> students{&student};
    Vector<Tutor*> tutors{makeTutor("GS900", "Nam", {"Toán", "Anh"}, 3, "150000", hours, {"Hải Châu"})};
    Vector<TutoringClass*> classes;
    ClassService service(students, tutors, classes);
    string error;
    auto lock = [&](bool locked) {
        Student proposed = student;
        proposed.setIsLocked(locked);
        CHECK(service.updateStudent(student, proposed, error));
        auto saved = FileManager::loadStudents();
        CHECK(saved.size() == 1 && saved[0]->getIsLocked() == locked);
        for (auto* item : saved) delete item;
    };
    auto lesson = makeClass("LH040", "SV900", "GS900", TutoringClass::OPEN, "10 - Toán", "T2 15:00-16:00");
    lesson.setGrade(student.getGrade());
    lesson.setStartDate("20/12/2094");
    lock(true);
    CHECK(service.unmatchedSubjects(student).empty());
    CHECK(!MatchingService::meetsRequirementsForSubject(student, *tutors[0], "Toán"));
    CHECK(MatchingService::matchForSubject(student, tutors, "Toán").empty());
    CHECK(!service.create(lesson, error));
    lock(false);
    CHECK(service.unmatchedSubjects(student).size() == 2);
    CHECK(service.create(lesson, error));
    auto windows = service.availableSlots(student, *tutors[0]);
    CHECK(windows.size() == 2 && windows[0] == "T2 14:00-15:00" && windows[1] == "T2 16:00-21:00");
    auto ranges = ScheduleUtils::parseWindows("T2 14:00-15:00,T2 16:00-21:00");
    CHECK(ranges.size() == 2);
    CHECK(ScheduleUtils::isSubset("T2 16:00-17:30", ranges));
    CHECK(!ScheduleUtils::isSubset("T2 14:30-16:30", ranges));
    CHECK(!ScheduleUtils::valid("T2 14:00-15:00,T2 16:00-21:00"));
    CHECK(!ScheduleUtils::validLessonDurations("T2 14:00-14:59"));
    CHECK(ScheduleUtils::validLessonDurations("T2 14:00-14:59,T3 15:00-16:00", "T2 14:00-14:59"));
    CHECK(!ScheduleUtils::validLessonDurations("T2 15:00-15:59", "T2 14:00-14:59"));
    auto revised = lesson;
    revised.setStartDate("27/12/2094");
    CHECK(service.canChangeStartDate(lesson));
    CHECK(service.update("LH040", revised, error));
    auto invalid = revised;
    invalid.setStartDate("02/09/2026");
    CHECK(!service.update("LH040", invalid, error));
    invalid = revised;
    invalid.setSubject("10 - Toán, Lý");
    CHECK(!service.update("LH040", invalid, error));
    invalid.setSubject("10 - Toán, Anh, Tiếng Anh");
    CHECK(!service.update("LH040", invalid, error));
    invalid.setSubject("10 - Toán,,Anh");
    CHECK(!service.update("LH040", invalid, error));
    revised.setSubject("10 - Toán, Anh");
    lock(true);
    CHECK(!service.update("LH040", revised, error));
    CHECK(student.getEnrolledClasses().size() == 1 && tutors[0]->getCurrentStudents() == 1);
    lock(false);
    CHECK(service.update("LH040", revised, error));
    CHECK(student.getIsMatched() && service.unmatchedSubjects(student).empty());
    CHECK(!service.update("LH040", lesson, error));
    CHECK(!service.create(makeClass("LH041", "SV900", "GS900", TutoringClass::OPEN,
                                    "10 - Anh", "T2 16:00-17:00"), error));
    lock(true);
    CHECK(!student.getIsMatched() && student.getEnrolledClasses().size() == 1);
    lock(false);
    CHECK(student.getIsMatched());

    ContractService ledger(students, tutors, classes);
    auto* original = ledger.forClass("LH040");
    CHECK(ledger.contracts().size() == 1 && original && original->id == "CTC40" && original->commission == 300000);
    if (original) {
        PaymentRecord receipt{"", "CTC40", "03/09/2026", 150000, "Đợt đầu"};
        CHECK(ledger.addPayment(receipt, error));
        CHECK(ledger.totalRevenue() == 150000 && ledger.outstanding("CTC40") == 150000);
        CHECK(!service.canChangeStartDate(revised));
        auto moved = revised;
        moved.setStartDate("03/01/2095");
        CHECK(!service.update("LH040", moved, error));
        CHECK(!ledger.voidPayment("PAY2", "Sai mã", error));
        CHECK(!ledger.voidPayment("PAY1", "   ", error));
        CHECK(fs::create_directory(dir / "contracts.txt.tmp"));
        CHECK(!ledger.voidPayment("PAY1", "Ghi nhầm", error));
        CHECK(ledger.totalRevenue() == 150000);
        fs::remove(dir / "contracts.txt.tmp");
        CHECK(ledger.voidPayment("PAY1", "Ghi nhầm", error));
        CHECK(!ledger.voidPayment("PAY1", "Hủy lại", error));
        CHECK(ledger.reload(error));
        CHECK(ledger.payments().size() == 1 && ledger.payments()[0].isVoided() &&
              ledger.payments()[0].voidReason == "Ghi nhầm" && ledger.payments()[0].amount == 150000);
        CHECK(ledger.totalRevenue() == 0 && ledger.revenueByMonth(2026, 9) == 0);
        CHECK(ledger.hasPaymentHistory("CTC40") && ledger.totalPaid("CTC40") == 0);
        CHECK(ledger.outstanding("CTC40") == 300000 && !service.canChangeStartDate(revised));
        CHECK(ledger.addPayment(receipt, error));
        CHECK(ledger.payments().size() == 2 && ledger.payments()[1].id == "PAY2");
        CHECK(!ledger.cancel("CTC40", error));
        CHECK(service.lockClass("LH040", error));
        CHECK(ledger.reload(error) && ledger.find("CTC40") && !ledger.find("CTC40")->active);
        CHECK(ledger.outstanding("CTC40") == 0 && ledger.totalPaid("CTC40") == 150000);
        lock(true);
        CHECK(service.unlockClass("LH040", error));
        CHECK(student.getIsLocked() && !student.getIsMatched() && student.getEnrolledClasses().size() == 1);
        lock(false);
        CHECK(student.getIsMatched());
        CHECK(ledger.reload(error));
        const auto* restored = ledger.forClass("LH040");
        CHECK(restored && restored->active && !restored->canceledWithClass && restored->id == "CTC40");
        CHECK(ledger.totalPaid("CTC40") == 150000 && ledger.outstanding("CTC40") == 150000);
        CHECK(ledger.payments().size() == 2 && ledger.payments()[0].isVoided() && !ledger.payments()[1].isVoided());
    }
    for (auto* item : classes) delete item;
    for (auto* item : tutors) delete item;
    FileManager::setDataDirectory("");
    fs::remove_all(dir);
}

static void testClassContractRenumbering() {
    section("Đổi chéo mã hợp đồng lớp và giữ đúng từng khoản thu");
    namespace fs = filesystem;
    auto dir = fs::temp_directory_path() / ("tutorflow_contract_ids_" + to_string(time(nullptr)));
    bool created = fs::create_directory(dir);
    CHECK(created);
    if (!created) return;
    FileManager::setDataDirectory(dir.string());
    auto student = makeStudent({"Toán"}, "Hải Châu", "T2", "200000");
    auto other = makeStudent({"Toán"}, "Hải Châu", "T3", "200000");
    other.setPersonID("SV901");
    auto* tutor = makeTutor("GS900", "Nam", {"Toán"}, 4, "150000", "T2,T3", {"Hải Châu"});
    auto first = makeClass("LH001", "SV901", "GS900", TutoringClass::OPEN, "10 - Toán", "T3");
    auto second = makeClass("LH094", "SV900", "GS900", TutoringClass::OPEN, "10 - Toán", "T2");
    Vector<Student*> students{&student, &other};
    Vector<Tutor*> tutors{tutor};
    Vector<TutoringClass*> classes{&first, &second};

    // Không thiếu hợp đồng nào. Hai mã CTC cần đổi chỗ, các mã cùng số khác loại vẫn giữ nguyên.
    {
        ofstream out(dir / "contracts.txt");
        out << "C|CTC94|CLASS|LH001|02/09/2026|150000|200000|0|Hủy sau hai đợt thu\n"
            << "C|CTC1|CLASS|LH094|03/09/2026|150000|350000|1|Tham chiếu CTC1 cũ\n"
            << "C|CTS1|STUDENT|SV900|01/09/2026|0|50000|1|Học sinh\n"
            << "C|CTT94|TUTOR|GS900|01/09/2026|0|60000|1|Gia sư\n"
            << "P|PAY1|CTC94|04/09/2026|50000|Đợt một\n"
            << "P|PAY94|CTC1|05/09/2026|100000|Chuyển khoản\n"
            << "P|PAY2|CTC94|06/09/2026|25000|Đợt hai\n"
            << "P|PAY3|CTS1|07/09/2026|20000|Thu học sinh\n"
            << "P|PAY4|CTT94|08/09/2026|30000|Thu gia sư\n";
    }
    auto contents = [&] {
        ifstream in(dir / "contracts.txt", ios::binary);
        return string(istreambuf_iterator<char>(in), istreambuf_iterator<char>());
    };
    const string original = contents();
    ContractService ledger(students, tutors, classes);
    string error;
    auto checkOriginal = [&] {
        CHECK(contents() == original);
        CHECK(ledger.find("CTC94") && ledger.find("CTC94")->referenceId == "LH001");
        CHECK(ledger.find("CTC1") && ledger.find("CTC1")->referenceId == "LH094");
        CHECK(ledger.totalPaid("CTC94") == 75000 && ledger.totalPaid("CTC1") == 100000);
        CHECK(ledger.totalRevenue() == 225000);
    };
    CHECK(ledger.reload(error));
    checkOriginal();
    CHECK(fs::create_directory(dir / "contracts.txt.tmp"));
    CHECK(!ledger.ensureClassContracts(error));
    checkOriginal();
    fs::remove(dir / "contracts.txt.tmp");

    auto checkRenumbered = [&] {
        CHECK(ledger.contracts().size() == 4 && ledger.payments().size() == 5);
        const auto* a = ledger.find("CTC1");
        const auto* b = ledger.find("CTC94");
        CHECK(a && a->referenceId == "LH001" && a->active && a->issuedDate == "02/09/2026" &&
              a->commission == 200000 && a->notes == "Hủy sau hai đợt thu");
        CHECK(b && b->referenceId == "LH094" && b->active && b->issuedDate == "03/09/2026" &&
              b->commission == 350000 && b->notes == "Tham chiếu CTC1 cũ");
        CHECK(ledger.find("CTS1") && ledger.find("CTS1")->referenceId == "SV900");
        CHECK(ledger.find("CTT94") && ledger.find("CTT94")->referenceId == "GS900");
        CHECK(ledger.nextId("STUDENT") == "CTS2" && ledger.nextId("TUTOR") == "CTT95");
        CHECK(ContractService::makeNextPaymentId(ledger.payments()) == "PAY95");
        CHECK(ledger.totalPaid("CTC1") == 75000 && ledger.outstanding("CTC1") == 125000);
        CHECK(ledger.totalPaid("CTC94") == 100000 && ledger.outstanding("CTC94") == 250000);
        CHECK(ledger.totalRevenue() == 225000);
        auto checkPayment = [&](PaymentRecord expected) {
            for (const auto& payment : ledger.payments()) {
                if (payment.id != expected.id) continue;
                CHECK(payment.contractId == expected.contractId && payment.paidDate == expected.paidDate &&
                      payment.amount == expected.amount && payment.notes == expected.notes);
                return;
            }
            CHECK(false);
        };
        checkPayment({"PAY1", "CTC1", "04/09/2026", 50000, "Đợt một"});
        checkPayment({"PAY94", "CTC94", "05/09/2026", 100000, "Chuyển khoản"});
        checkPayment({"PAY2", "CTC1", "06/09/2026", 25000, "Đợt hai"});
        checkPayment({"PAY3", "CTS1", "07/09/2026", 20000, "Thu học sinh"});
        checkPayment({"PAY4", "CTT94", "08/09/2026", 30000, "Thu gia sư"});
    };
    CHECK(ledger.ensureClassContracts(error));
    checkRenumbered();
    CHECK(ledger.reload(error));
    const string synced = contents();
    CHECK(ledger.ensureClassContracts(error));
    CHECK(contents() == synced && synced != original);
    checkRenumbered();

    // Hai hợp đồng của LH001 cùng cần mã CTC1. Dừng đồng bộ và giữ nguyên bằng chứng để xử lý.
    {
        ofstream out(dir / "contracts.txt", ios::binary);
        out << original << "DELETED|C|CTC97|CLASS|LH001|03/09/2026|150000|400000|1|Lưu trữ\n";
    }
    const string ambiguous = contents();
    CHECK(ledger.reload(error));
    CHECK(!ledger.ensureClassContracts(error) && !error.empty());
    CHECK(contents() == ambiguous);
    CHECK(ledger.deletedContracts().size() == 1 && ledger.deletedContracts()[0].id == "CTC97");
    CHECK(ledger.totalPaid("CTC94") == 75000 && ledger.totalPaid("CTC1") == 100000);
    delete tutor;
    FileManager::setDataDirectory("");
    fs::remove_all(dir);
}

static void testImplicitDirectoryNeverMixesDatasets() {
    section("Storage regression: implicit data directory is consistent");
    namespace fs = filesystem;
    auto originalWorking = fs::current_path();
    auto root = fs::temp_directory_path() / "tutorflow_directory_consistency";
    fs::remove_all(root);
    fs::create_directories(root / "data");
    fs::create_directories(root / "nested" / "data");
    { ofstream out(root / "data" / "tutor.txt"); out << "other-dataset"; }
    { ofstream out(root / "nested" / "data" / "student.txt"); out << "local-dataset"; }
    FileManager::setDataDirectory("");
    fs::current_path(root / "nested");
    CHECK(fs::path(FileManager::dataPath("student.txt")).parent_path() ==
          fs::path(FileManager::dataPath("tutor.txt")).parent_path());
    CHECK(fs::path(FileManager::dataPath("tutor.txt")).parent_path() ==
          fs::path(FileManager::dataPath("class.txt")).parent_path());
    CHECK(fs::path(FileManager::dataPath("tutor.txt")).parent_path() == fs::path("data"));
    fs::current_path(originalWorking);
    FileManager::setDataDirectory("");
    fs::remove_all(root);
}

static void testStrictGradeMatching() {
    section("Ghép đúng khối, học phí, lịch và giữ dữ liệu lớp cũ");
    namespace fs = filesystem;
    fs::path dir = fs::temp_directory_path() / "tutorflow_grade_matching";
    fs::remove_all(dir); fs::create_directories(dir);
    FileManager::setDataDirectory(dir.string());
    auto* student = new Student(makeStudent({"Toan", "Ly"}, "Hai Chau", "T2,T4", "200000"));
    student->setGrade("11");
    auto* correct = makeTutor("GS901", "Nam", {"Toan", "Ly"}, 4, "150000", "T2,T4", {"Hai Chau"});
    auto* outside = makeTutor("GS902", "Nam", {"Toan", "Ly"}, 9, "150000", "T2,T4", {"Hai Chau"});
    auto* wrongBoth = makeTutor("GS903", "Nam", {"Anh"}, 5, "150000", "T2,T4", {"Hai Chau"});
    auto* unknown = makeTutor("GS904", "Nam", {"Toan"}, 6, "150000", "T2,T4", {"Hai Chau"});
    auto* expensive = makeTutor("GS905", "Nam", {"Toan"}, 6, "250000", "T2,T4", {"Hai Chau"});
    auto* secondStudent = new Student(makeStudent({"Toan"}, "Hai Chau", "T2,T4", "200000"));
    secondStudent->setPersonID("SV902");
    secondStudent->setGrade("11");
    correct->setTeachingGrades({"12", "11", "11"}); unknown->setTeachingGrades({});
    CHECK(correct->getTeachingGrades().size() == 2);
    CHECK(correct->teachesGrade("11") && !correct->teachesGrade("1"));
    bool threw = false; try { correct->setTeachingGrades({"13"}); } catch (const invalid_argument&) { threw = true; }
    CHECK(threw && correct->teachesGrade("11"));
    Vector<Student*> students{student, secondStudent};
    Vector<Tutor*> tutors{correct, outside, wrongBoth, unknown, expensive};
    Vector<TutoringClass*> classes;
    ClassService service(students, tutors, classes);
    auto analysis = MatchingService::analyzeForSubject(*student, tutors, "Toan");
    CHECK(analysis.eligibleCandidates.size() == 1 && analysis.eligibleCandidates[0].tutor == correct);
    CHECK(analysis.rejectedByGrade == 4);
    CHECK(!MatchingService::meetsRequirementsForSubject(*student, *outside, "Toan"));
    CHECK(!MatchingService::meetsRequirementsForSubjects(*student, *outside, {"Toan", "Ly"}));
    CHECK(!MatchingService::meetsRequirementsForSubjects(*student, *wrongBoth, {"Toan"}));
    CHECK(!MatchingService::meetsRequirementsForSubjects(*student, *unknown, {"Toan"}));
    expensive->setTeachingGrades({"11"});
    CHECK(!MatchingService::meetsRequirementsForSubjects(*student, *expensive, {"Toan"}));

    string error;
    auto candidate = makeClass("LH901", student->getPersonID(), outside->getPersonID(), TutoringClass::OPEN, "Toan", "T2");
    candidate.setGradeException("confirmed");
    candidate.setTutorConsent("confirmed");
    CHECK(!service.create(candidate, error));
    candidate.setGradeException("legacy");
    CHECK(!service.create(candidate, error));
    CHECK(classes.empty() && outside->getCurrentStudents() == 0);
    candidate.setTutorID(correct->getPersonID());
    auto wrongTitle = candidate; wrongTitle.setSubject("Toan Lớp 10");
    CHECK(!service.create(wrongTitle, error));
    auto wrongSubject = candidate; wrongSubject.setSubject("Toan, Anh");
    CHECK(!service.create(wrongSubject, error));
    auto wrongGrade = candidate; wrongGrade.setGrade("10");
    CHECK(!service.create(wrongGrade, error));
    auto wrongPrice = candidate; wrongPrice.setRatePerHour("120000");
    CHECK(!service.create(wrongPrice, error));
    wrongPrice.setTutorID(expensive->getPersonID());
    wrongPrice.setRatePerHour("250000");
    CHECK(!service.create(wrongPrice, error));
    correct->setIsAvailable(false);
    CHECK(!service.create(candidate, error));
    correct->setIsAvailable(true);
    auto badHours = candidate; badHours.setSchedule("T6");
    CHECK(!service.create(badHours, error));
    CHECK(service.create(candidate, error));
    CHECK(classes.size() == 1 && classes[0]->getGrade() == "11");
    CHECK(classes[0]->getSubject() == "11 - Toan" && classes[0]->getGradeException().empty());
    CHECK(classes[0]->getTutorConsent().empty());
    CHECK(correct->getCurrentStudents() == 1);
    auto edit = *classes[0]; edit.setSchedule("T4");
    CHECK(service.update("LH901", edit, error));
    edit = *classes[0]; edit.setTutorID(unknown->getPersonID());
    CHECK(!service.update("LH901", edit, error));
    CHECK(classes[0]->getTutorID() == correct->getPersonID());
    edit = *classes[0]; edit.setTutorConsent("confirmed");
    CHECK(!service.update("LH901", edit, error));
    auto proposed = *student; proposed.setGrade("12");
    CHECK(!service.updateStudent(*student, proposed, error));
    CHECK(student->getGrade() == "11");
    Tutor changed = *correct; changed.setTeachingGrades({"12"});
    CHECK(!service.updateTutor(*correct, changed, error));
    CHECK(correct->teachesGrade("11"));

    // Previously stored assignments retain their history but cannot confer
    // permission to move a class to incompatible hours or reduce its budget.
    auto* old = new TutoringClass("LH902", secondStudent->getPersonID(), outside->getPersonID(),
                                   "11 - Toan", "T3", "01/09/2026", TutoringClass::OPEN, "150000",
                                   "01/09/2026", "01/09/2026", "11", "confirmed", "confirmed");
    classes.push_back(old);
    service.synchronize();
    CHECK(service.countInvalidClasses() == 0);
    auto changeHistory = *old;
    changeHistory.setStartDate("02/09/2026");
    CHECK(!service.update("LH902", changeHistory, error));
    changeHistory = *old;
    changeHistory.setSchedule("T6");
    CHECK(!service.update("LH902", changeHistory, error));
    CHECK(old->getSchedule() == "T3");
    changeHistory.setSchedule("T2");
    CHECK(service.update("LH902", changeHistory, error));
    auto restrictHours = *outside; restrictHours.setAvailability("T4");
    CHECK(!service.updateTutor(*outside, restrictHours, error));
    auto lowerBudget = *secondStudent; lowerBudget.setBudgetPerHour("100000");
    CHECK(!service.updateStudent(*secondStudent, lowerBudget, error));
    auto loadedTutors = FileManager::loadTutors();
    auto loadedClasses = FileManager::loadClasses();
    CHECK(loadedTutors.size() == tutors.size() && loadedTutors[0]->teachesGrade("11"));
    CHECK(loadedTutors[3]->getTeachingGrades().empty());
    CHECK(loadedClasses.size() == 2 && loadedClasses[0]->getGrade() == "11" &&
          loadedClasses[0]->getGradeException().empty() && loadedClasses[0]->getTutorConsent().empty());
    CHECK(loadedClasses[1]->getGradeException() == "confirmed" && loadedClasses[1]->getTutorConsent() == "confirmed");
    for (auto* p : loadedTutors) delete p;
    for (auto* p : loadedClasses) delete p;
    CHECK(service.countInvalidClasses() == 0);
    for (auto* p : classes) delete p;
    for (auto* p : tutors) delete p;
    delete student; delete secondStudent; fs::remove_all(dir);
}

static void testUnlockConflictAndGradeGuards() {
    section("Mở khóa lớp: chặn trùng môn, trùng cặp HS-GS, sai khối và giữ trạng thái khóa hồ sơ");
    namespace fs = filesystem;
    auto dir = fs::temp_directory_path() / ("tutorflow_unlock_guards_" + to_string(time(nullptr)));
    const bool created = fs::create_directory(dir);
    CHECK(created);
    if (!created) return;
    FileManager::setDataDirectory(dir.string());

    auto student = makeStudent({"Toán", "Anh"}, "Hải Châu", "T2,T3,T4", "200000");
    auto* tutorA = makeTutor("GS901", "Nam", {"Toán", "Anh"}, 4, "150000", "T2,T3,T4", {"Hải Châu"});
    auto* tutorB = makeTutor("GS902", "Nữ", {"Toán", "Anh"}, 4, "150000", "T2,T3,T4", {"Hải Châu"});
    Vector<Student*> students{&student};
    Vector<Tutor*> tutors{tutorA, tutorB};
    Vector<TutoringClass*> classes;
    ClassService service(students, tutors, classes);
    string error;

    CHECK(service.create(makeClass("LH901", "SV900", "GS901", TutoringClass::OPEN, "10 - Toán", "T2"), error));
    CHECK(service.lockClass("LH901", error));

    // 1. Trùng môn với lớp đang mở khác của học sinh (khác gia sư, khác lịch).
    CHECK(service.create(makeClass("LH902", "SV900", "GS902", TutoringClass::OPEN, "10 - Toán", "T3"), error));
    CHECK(!service.unlockClass("LH901", error));
    CHECK(classes.size() == 1 && classes[0]->getClassID() == "LH902");
    CHECK(service.lockClass("LH902", error));

    // 2. Trùng cặp HS-GS với lớp đang mở khác (khác môn, khác lịch).
    CHECK(service.create(makeClass("LH903", "SV900", "GS901", TutoringClass::OPEN, "10 - Anh", "T4"), error));
    CHECK(!service.unlockClass("LH901", error));
    CHECK(classes.size() == 1 && classes[0]->getClassID() == "LH903");
    CHECK(service.lockClass("LH903", error));

    // 3. Học sinh và gia sư đều đang khóa vẫn mở lại được nếu không xung đột.
    student.setIsLocked(true);
    tutorA->setIsAvailable(false);
    CHECK(FileManager::saveAll(students, tutors, classes));
    CHECK(service.unlockClass("LH901", error));
    CHECK(classes.size() == 1 && student.getIsLocked() && !tutorA->getIsAvailable());
    CHECK(service.lockClass("LH901", error));

    // 4. Học sinh lên khối mà chưa có mốc gradeYear và gia sư không dạy khối mới => chặn mở khóa.
    student.setGrade("11");
    student.setGradeYear(0);
    CHECK(FileManager::saveAll(students, tutors, classes));
    CHECK(!service.unlockClass("LH901", error));
    CHECK(classes.empty());

    // 5. FileManager::saveAll trực tiếp chặn xóa mềm hồ sơ còn được lớp khóa tham chiếu.
    Trash::Change removeStudent{Trash::Kind::Student, "SV900", student.toString()};
    Trash::Change removeTutor{Trash::Kind::Tutor, "GS901", tutorA->toString()};
    CHECK(!FileManager::saveAll(students, tutors, classes, &removeStudent));
    CHECK(!FileManager::saveAll(students, tutors, classes, &removeTutor));

    for (auto* item : classes) delete item;
    for (auto* item : tutors) delete item;
    FileManager::setDataDirectory("");
    fs::remove_all(dir);
}

int main() {
    cout << "=== Backend tests ===" << endl;
    testVector();
    testHashMap();
    testMergeSort();
    testTextUtils();
    testEntityRows();
    testValidator();
    testIdGenerator();
    testSha256();
    testMatching();
    testAreaAndHourMatching();
    testStudentAvailabilityMinimums();
    testClassAudit();
    testIncompleteClassEnrollment();
    testTimedBookings();
    testStrictGradeMatching();
    testRankedCandidateChoice();
    testClassBusinessLogic();
    testClassCapacityAndRollback();
    testSubjectRegistrationAndMatching();
    testTutorReadiness();
    testClassStatusMigration();
    testFileRoundTrip();
    testAdminLogin();
    testClassDataMigration();
    testClassContractRules();
    testContractModule();
    testLegacyProfileColumnCompatibility();
    testCleanSampleData();
    testSubjectAndScheduleRules();
    testTransactionJournalRecovery();
    testFailClosedStorageAndOrdering();
    testContractFailureRollbackAndFailClosedReference();
    testLockedClassReferences();
    testSoftDeleteAndRestore();
    testCompletedClassContractMigration();
    testUnlockAfterProfileChanges();
    testUnlockConflictAndGradeGuards();
    testReferencedIdsStayReserved();
    testSchoolYearPromotion();
    testTutorGradeCatchupAndAvailability();
    testOpenClassWithLegacyCancellation();
    testContractReloadConsistency();
    testEnsureClassContracts();
    testClassChangesAndReceipts();
    testFirstLessonAfterPayment();
    testClassContractRenumbering();
    testImplicitDirectoryNeverMixesDatasets();

    cout << "\n" << (g_total - g_failed) << "/" << g_total << " kiem tra dat" << endl;
    if (g_failed > 0) {
        cerr << g_failed << " KIEM TRA THAT BAI" << endl;
        return 1;
    }
    cout << "TAT CA DEU DAT" << endl;
    return 0;
}
