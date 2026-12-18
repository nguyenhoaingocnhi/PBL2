// Bộ kiểm thử backend: chạy bằng `ctest` hoặc trực tiếp `backend_tests`.
// Trả về mã khác 0 nếu có bất kỳ kiểm tra nào thất bại.

#include "Algorithms.h"
#include "AreaUtils.h"
#include "FileManager.h"
#include "ClassService.h"
#include "ContractService.h"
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
    CHECK(service.create(makeClass("LH002", "SV901", "GS002", TutoringClass::OPEN, "Anh", "T2 20:30-21:00"), error));
    auto windows = service.availableSlots(b, *tutors[0]);
    CHECK(windows.size() == 1 && windows[0] == "T2 19:00-20:30");
    auto partial = MatchingService::analyzeForSubjects(b, tutors, {"Toán"}, &service);
    CHECK(partial.eligibleCandidates.size() == 1 &&
          partial.eligibleCandidates[0].freeSchedule == "T2 19:00-20:30" &&
          partial.eligibleCandidates[0].scheduleScore == 3.8);
    auto assignment = makeClass("LH003", "SV901", "GS001", TutoringClass::OPEN, "Toán", "T2 18:30-19:30");
    CHECK(!service.create(assignment, error) && error.find("trùng giờ") != string::npos);
    assignment.setSchedule("T2 19:00-20:30");
    CHECK(service.create(assignment, error));
    CHECK(service.availableSlots(b, *tutors[0]).empty());
    auto full = MatchingService::analyzeForSubjects(b, tutors, {"Toán"}, &service);
    CHECK(full.eligibleCandidates.empty());
    auto ownHours = service.availableSlots(b, *tutors[0], "LH003");
    CHECK(ownHours.size() == 1 && ownHours[0] == "T2 19:00-20:30");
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
    CHECK(!service.create(makeClass("LH001", "SV001", "GS001", TutoringClass::COMPLETED), error));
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
    auto originalClass = *classes[0];
    auto future = originalClass;
    future.setStartDate("31/12/2100");
    CHECK(service.update("LH001", future, error));
    future.setStatus(TutoringClass::COMPLETED);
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
    // A finished class no longer consumes capacity or marks the student matched.
    reassigned.setStatus(TutoringClass::COMPLETED);
    reassigned.setSchedule("T2"); // cannot introduce a clash while completing a class
    CHECK(!service.update("LH002", reassigned, error));
    reassigned.setSchedule("T4");
    CHECK(service.update("LH002", reassigned, error));
    CHECK(tutors[0]->getCurrentStudents() == 1 && !second->getIsMatched());
    reassigned.setStartDate("02/09/2026");
    CHECK(!service.update("LH002", reassigned, error));
    reassigned = *classes[1];
    reassigned.setSchedule("T4 18:00-19:00");
    CHECK(!service.update("LH002", reassigned, error));
    CHECK(classes[1]->getStartDate() == "01/09/2026" && classes[1]->getSchedule() == "T4");
    reassigned = *classes[1];
    reassigned.setStatus(TutoringClass::OPEN);
    CHECK(!service.update("LH002", reassigned, error));
    CHECK(!service.canDeleteTutor("GS001")); // historical class still references tutor

    // Deletion of the remaining assigned class unmatches the student.
    CHECK(service.remove("LH001", error));
    CHECK(!first->getIsMatched());
    CHECK(tutors[0]->getCurrentStudents() == 0);
    CHECK(service.canDeleteStudent("SV001") && service.canDeleteTutor("GS002"));
    CHECK(!service.canDeleteTutor("GS001"));
    CHECK(!service.remove("LH001", error));

    // Files agree with derived state after a successful transaction.
    auto loadedStudents = FileManager::loadStudents();
    auto loadedTutors = FileManager::loadTutors();
    auto loadedClasses = FileManager::loadClasses();
    CHECK(loadedStudents.size() == 2 && loadedTutors.size() == 2 && loadedClasses.size() == 1);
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
    CHECK(service.remove("LH1", error));
    CHECK(service.canReceiveStudents(*tutors[0]));
    CHECK(service.create(extra, error));
    CHECK(!service.canReceiveStudents(*tutors[0]));
    CHECK(service.remove("LH2", error));
    CHECK(service.create(makeClass("LH98", "SV1", "GS001", TutoringClass::OPEN, "Toán Lớp 10", "T2 10:00-11:00"), error));

    // Simulate an unwritable/missing destination and verify no in-memory class
    // or workload is changed after the failed transaction.
    size_t beforeCount = classes.size();
    int beforeStudents = tutors[0]->getCurrentStudents();
    FileManager::setDataDirectory((dir / "missing" / "subdir").string());
    CHECK(!service.remove("LH99", error));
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
    section("Đăng ký môn -> ghép theo môn -> nhiều lớp -> hoàn thành");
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

    TutoringClass mathClass = *classes[0];
    mathClass.setStatus(TutoringClass::COMPLETED);
    CHECK(service.update("LH01", mathClass, error));
    checkMatched(false);
    CHECK(s->getEnrolledClasses().size() == 1 && service.hasAssignedSubject("SV001", "Anh"));
    auto remaining = service.unmatchedSubjects(*s);
    CHECK(remaining.size() == 1 && remaining[0] == "Toán");
    CHECK(tutors[0]->getCurrentStudents() == 0 && tutors[1]->getCurrentStudents() == 1);
    TutoringClass englishClass = *classes[1];
    englishClass.setStatus(TutoringClass::COMPLETED);
    CHECK(service.update("LH02", englishClass, error));
    checkMatched(false);
    CHECK(service.unmatchedSubjects(*s).size() == 2);
    CHECK(tutors[0]->getCurrentStudents() == 0 && tutors[1]->getCurrentStudents() == 0);
    CHECK(!service.hasAssignedSubject("SV001", "toan"));
    CHECK(!service.canDeleteStudent("SV001")); // historical class still retained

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
    CHECK(service.remove("LH2", error));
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
    wholeDay.setStatus(TutoringClass::COMPLETED);
    CHECK(service.update("LH1", wholeDay, error));
    CHECK(service.canReceiveStudents(*tutor) && !early.getIsMatched());
    checkStoredIntent(true, 0);
    for (auto* item : classes) delete item;
    delete tutor;
    fs::remove_all(dir);
}

static void testClassStatusMigration() {
    section("Hai trạng thái lớp và chuyển đổi yêu cầu tìm gia sư cũ");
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
    CHECK(classes.size() == 2 && service.countInvalidClasses() == 0);
    CHECK(!student.getIsMatched() && service.unmatchedSubjects(student).size() == 1);
    CHECK(!service.hasAssignedSubject("SV900", "Anh"));
    CHECK(service.isAssignedTo("SV900", "GS1") && !service.isAssignedTo("SV900", "GS2"));
    CHECK(tutors[0]->getCurrentStudents() == 1 && tutors[1]->getCurrentStudents() == 0);
    CHECK(service.nextClassId() == "LH010");
    string error;
    auto english = makeClass("LH009", "SV900", "GS2", TutoringClass::OPEN, "Anh", "T4");
    CHECK(!service.create(english, error));
    if (classes.size() == 2) {
        CHECK(classes[0]->getStatus() == TutoringClass::OPEN && classes[0]->getSchedule().empty());
        CHECK(classes[1]->getStatus() == TutoringClass::COMPLETED);
        auto revised = *classes[0];
        revised.setStartDate("02/09/2026");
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
    CHECK(FileManager::storageError().empty() && saved.size() == 3);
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
    { ofstream out(dir / "contracts.txt"); out << "C|CTC1|CLASS|LH009|01/09/2026|150000|0|0|\n"; }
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

static void testTransactionJournalRecovery() {
    section("Giao dịch nhiều file + khôi phục sau khi bị ngắt");
    namespace fs = filesystem;
    fs::path dir = fs::temp_directory_path() / "tutorflow_txn_recovery";
    fs::remove_all(dir);
    fs::create_directories(dir);
    FileManager::setDataDirectory(dir.string());
    string names[] = {"student.txt", "tutor.txt", "class.txt"};
    for (auto& name : names) {
        ofstream out(dir / name);
        out << "old-" << name << "\n";
        ofstream backup(dir / (name + ".backup"));
        backup << "old-" << name << "\n";
    }
    // Emulate a failure after replacing the first two files but BEFORE COMMITTED.
    { ofstream out(dir / "student.txt"); out << "new-student\n"; }
    { ofstream out(dir / "tutor.txt"); out << "new-tutor\n"; }
    { ofstream journal(dir / ".tutorflow_pending"); journal << "v1111\n"; }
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
    { ofstream journal(dir / ".tutorflow_pending"); journal << "v1111\n"; }
    { ofstream journal(dir / ".tutorflow_committed"); journal << "committed\n"; }
    CHECK(FileManager::recoverIfNeeded());
    for (auto& name : names) {
        string line; ifstream in(dir / name); getline(in, line);
        CHECK(line == string("new-") + name);
    }
    CHECK(!fs::exists(dir / ".tutorflow_pending"));

    // Broken journal/backups => refuse to overwrite or remove existing data.
    { ofstream journal(dir / ".tutorflow_pending"); journal << "v1111\n"; }
    CHECK(!FileManager::recoverIfNeeded());
    CHECK(!FileManager::recoveryError().empty());
    CHECK(fs::exists(dir / "student.txt"));
    fs::remove_all(dir);
}

static void checkDemoBalance(Vector<Student*>& students, Vector<Tutor*>& tutors,
                             Vector<TutoringClass*>& classes, ClassService& service,
                             ContractService& ledger) {
    // Equal groups apply only to the reproducible demo. The live data may change.
    size_t matched = 0, ready = 0, opened = 0, active = 0;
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

    // All 12 grades have equal numbers of open and completed classes.
    array<size_t, 13> starts{}, byGrade{}, openByGrade{};
    for (auto* cls : classes) {
        int grade = TextUtils::toInt(cls->getGrade());
        CHECK(grade >= 1 && grade <= 12);
        if (grade < 1 || grade > 12) continue;
        ++byGrade[grade];
        if (ClassService::isAssigned(*cls)) {
            ++opened;
            ++openByGrade[grade];
        }
        CHECK(cls->getStartDate().substr(6) == "2026");
        ++starts[stoi(cls->getStartDate().substr(3, 2))];
    }
    CHECK(opened > 0 && opened * 2 == classes.size());
    for (int grade = 1; grade <= 12; ++grade) {
        CHECK(byGrade[grade] > 0 && byGrade[grade] * 12 == classes.size());
        CHECK(openByGrade[grade] * 2 == byGrade[grade]);
    }

    // Each month demonstrates all three payment states of active contracts.
    array<size_t, 13> unpaid{}, partial{}, full{};
    for (auto& contract : ledger.contracts()) {
        auto paid = ledger.totalPaid(contract.id);
        if (!contract.active) {
            CHECK(paid == 0);
            continue;
        }
        ++active;
        CHECK(contract.issuedDate.substr(6) == "2026");
        int month = stoi(contract.issuedDate.substr(3, 2));
        if (!paid) ++unpaid[month];
        else if (ledger.outstanding(contract.id) > 0) ++partial[month];
        else ++full[month];
    }
    CHECK(active > 0 && active * 2 == ledger.contracts().size());
    auto monthlyAverage = classes.size() / 12;
    int64_t revenue = 0;
    for (int month = 1; month <= 12; ++month) {
        CHECK(starts[month] > 0 && starts[month] + 1 >= monthlyAverage && starts[month] <= monthlyAverage + 1);
        CHECK(unpaid[month] > 0 && unpaid[month] == partial[month] && partial[month] == full[month]);
        auto collected = ledger.revenueByMonth(2026, month);
        CHECK(collected > 0);
        revenue += collected;
    }
    CHECK(revenue == ledger.totalRevenue());
}

static void checkSampleData(filesystem::path data, bool demo) {
    namespace fs = filesystem;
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
        CHECK(students[i]->getIsMatched() == (!students[i]->getNeedSubjects().empty() &&
                                              service.unmatchedSubjects(*students[i]).empty()));
    }
    for (size_t i = 0; i < tutors.size(); ++i) {
        CHECK(savedLoads[i] == tutors[i]->getCurrentStudents());
        CHECK(savedLoads[i] <= MatchingService::kMaxStudentsPerTutor);
    }
    for (auto* cls : classes) {
        CHECK(!cls->getTutorID().empty());
        CHECK(cls->getStatus() == TutoringClass::OPEN || cls->getStatus() == TutoringClass::COMPLETED);
    }
    CHECK(service.countDuplicateAssignments() == 0);
    CHECK(service.countBrokenReferences() == 0);
    CHECK(service.countInvalidClasses() == 0);
    CHECK(fs::exists(data / "contracts.txt"));
    ContractService ledger(students, tutors, classes);
    string error;
    CHECK(ledger.reload(error));  // checks contract and payment links and amounts
    if (demo) checkDemoBalance(students, tutors, classes, service, ledger);
    for (auto* student : students) delete student;
    for (auto* tutor : tutors) delete tutor;
    for (auto* cls : classes) delete cls;
}

static void testCleanSampleData() {
    auto data = filesystem::path(__FILE__).parent_path().parent_path() / "data";
    section("Dữ liệu hiện có: hồ sơ, lớp, hợp đồng và khoản thu");
    checkSampleData(data, false);
    section("Dữ liệu mô phỏng: trạng thái, lớp theo khối và doanh thu từng tháng");
    checkSampleData(data / "demo", true);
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
    ContractRecord contract{"CTC1", "CLASS", "LH720", localDate(-2), 150000, 400000, true, ""};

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
    CHECK(ledger.outstanding(contract.id) == 250000);

    CHECK(ledger.cancel(contract.id, error));
    CHECK(!ledger.cancel(contract.id, error));
    contract.active = false;
    contract.notes = "Sửa sau khi hủy";
    CHECK(!ledger.update(contract.id, contract, error));
    CHECK(!ledger.remove(contract.id, error));
    CHECK(ledger.reload(error));
    CHECK(ledger.outstanding(contract.id) == 0);
    CHECK(ledger.totalRevenue() == receipt.amount);
    auto* saved = ledger.find(contract.id);
    CHECK(saved && !saved->active && saved->notes.empty() && saved->issuedDate == receipt.paidDate);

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
    tutors.push_back(makeTutor("GS710", "Nam", {"Toan"}, 4, "150000", "T2,T4", {"Hai Chau"}));
    Vector<TutoringClass*> classes;
    classes.push_back(new TutoringClass("LH710", "SV710", "GS710", "Toan", "T2",
        "01/11/2026", TutoringClass::OPEN, "150000", "01/11/2026", "01/11/2026"));

    ContractService contracts(students, tutors, classes);
    CHECK(contracts.contracts().empty());
    CHECK(contracts.totalRevenue() == 0);
    ContractRecord item;
    item.type = "CLASS";
    item.referenceId = "LH710";
    item.issuedDate = "01/11/2026";
    item.hourlyRate = 150000;
    item.commission = 400000;
    item.notes = "Hop dong lop Toan";
    string error;
    CHECK(contracts.create(item, error));
    CHECK(contracts.contracts().size() == 1);
    string classContract = contracts.contracts()[0].id;
    CHECK(classContract == "CTC1");
    CHECK(contracts.outstanding(classContract) == 400000);
    CHECK(!contracts.create(item, error));  // one agreement per class
    CHECK(contracts.hasReference("CLASS", "LH710"));
    CHECK(ContractService::hasSavedReference("CLASS", "LH710"));
    CHECK(!ClassService(students, tutors, classes).remove("LH710", error));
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
    CHECK(contracts.cancel(classContract,error));
    CHECK(!contracts.find(classContract)->active);
    CHECK(!contracts.addPayment(payment,error)); // cancelled
    change=*contracts.find(classContract);
    change.active=true;
    CHECK(!contracts.update(classContract,change,error));

    ContractService reopened(students,tutors,classes);
    CHECK(reopened.contracts().size()==3);
    CHECK(reopened.payments().size()==2);
    CHECK(reopened.totalRevenue()==400000);
    CHECK(reopened.find(classContract) && !reopened.find(classContract)->active);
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
    CHECK(!service.remove("LH1",error));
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
    CHECK(service.update("LH902", changeHistory, error));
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
    testImplicitDirectoryNeverMixesDatasets();

    cout << "\n" << (g_total - g_failed) << "/" << g_total << " kiem tra dat" << endl;
    if (g_failed > 0) {
        cerr << g_failed << " KIEM TRA THAT BAI" << endl;
        return 1;
    }
    cout << "TAT CA DEU DAT" << endl;
    return 0;
}
