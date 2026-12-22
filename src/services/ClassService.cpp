#include "ClassService.h"

#include "ContractService.h"
#include "FileManager.h"
#include "GradeUtils.h"
#include "IdGenerator.h"
#include "MatchingService.h"
#include "ScheduleUtils.h"
#include "SubjectUtils.h"
#include "TextUtils.h"
#include "Validator.h"

#include <algorithm>
#include <ctime>
#include <set>
#include <string>
#include <utility>

using namespace std;

namespace {

int currentSchoolYear() {
    const int date = Validator::localToday();
    return GradeUtils::schoolYear(date / 10000, date / 100 % 100);
}

// Khối do người dùng chọn là mốc thực tế, kể cả học sớm, học muộn hoặc lưu ban.
void advanceGrade(Student& student, int year) {
    const int previousYear = student.getGradeYear();
    if (year <= previousYear) return;
    if (previousYear != 0) {
        const int grade = TextUtils::toInt(student.getGrade());
        student.setGrade(to_string(min(12, grade + year - previousYear)));
    }
    student.setGradeYear(year);
}

void setClassGrade(TutoringClass& lesson, const string& grade) {
    lesson.setGrade(grade);
    lesson.setSubject(GradeUtils::withGrade(lesson.getSubject(), grade));
    lesson.setPreviousGrade(false);
}

bool canTeachAtGrade(Tutor& tutor, TutoringClass& lesson, const string& grade) {
    if (!tutor.teachesGrade(grade)) return false;
    const auto subjects = SubjectUtils::parseClassSubjects(lesson.getSubject());
    return !subjects.empty() && SubjectUtils::containsAll(tutor.getSubjects(), subjects) &&
           SubjectUtils::allFitGrade(subjects, grade);
}

Vector<ScheduleUtils::Slot> bookedSlots(Vector<TutoringClass*>& classes, string studentId,
                                        string tutorId, string excludingClassId) {
    Vector<ScheduleUtils::Slot> busy;
    for (TutoringClass* item : classes) {
        if (item->getClassID() == excludingClassId || !ClassService::isAssigned(*item)) {
            continue;
        }

        // Để trống mã học sinh khi chỉ cần xem lịch bận của gia sư.
        bool sameStudent = !studentId.empty() && item->getStudentID() == studentId;
        bool sameTutor = item->getTutorID() == tutorId;
        if (sameStudent || sameTutor) {
            for (auto& slot : ScheduleUtils::parseSlots(item->getSchedule())) {
                busy.push_back(slot);
            }
        }
    }
    return busy;
}

} // namespace

ClassService::ClassService(Vector<Student*>& students, Vector<Tutor*>& tutors,
                           Vector<TutoringClass*>& classes)
    : students_(students), tutors_(tutors), classes_(classes) {}

Student* ClassService::studentById(string id) {
    for (Student* student : students_) {
        if (student->getPersonID() == id) {
            return student;
        }
    }
    return nullptr;
}

Tutor* ClassService::tutorById(string id) {
    for (Tutor* tutor : tutors_) {
        if (tutor->getPersonID() == id) {
            return tutor;
        }
    }
    return nullptr;
}

TutoringClass* ClassService::classById(string id) {
    for (TutoringClass* item : classes_) {
        if (item->getClassID() == id) {
            return item;
        }
    }
    return nullptr;
}

bool ClassService::isAssigned(TutoringClass& item) {
    return !item.getTutorID().empty() && item.getStatus() == TutoringClass::OPEN;
}

int ClassService::studentCountForTutor(const string& tutorId) const {
    set<string> enrolled;
    for (auto* item : classes_) {
        if (item->getTutorID() == tutorId && isAssigned(*item)) enrolled.insert(item->getStudentID());
    }
    return static_cast<int>(enrolled.size());
}

bool ClassService::canReceiveStudents(Tutor& tutor) {
    return tutorBlockReason(tutor).empty();
}

string ClassService::tutorBlockReason(Tutor& tutor) {
    string reason = MatchingService::tutorProfileBlockReason(tutor, this);
    if (!reason.empty()) {
        return reason;
    }

    if (ScheduleUtils::parseSlots(tutor.getAvailability()).empty()) {
        return "Cần chọn ngày và giờ rảnh.";
    }

    if (tutorFreeSlots(tutor).empty()) {
        return "Đã kín lịch dạy.";
    }
    return {};
}

Vector<string> ClassService::availableSlots(Student& student, Tutor& tutor, string excludingClassId) {
    auto common = ScheduleUtils::commonSlots(student.getAvailableSchedule(), tutor.getAvailability());
    if (common.empty()) {
        return {};
    }

    return ScheduleUtils::freeSlots(
        common, bookedSlots(classes_, student.getPersonID(), tutor.getPersonID(), excludingClassId));
}

ClassService::StudentState ClassService::studentState(Student& student) {
    if (student.getIsLocked()) return StudentState::Locked;
    if (student.getIsMatched()) return StudentState::Matched;
    if (!unmatchedSubjects(student).empty() && studentFreeSlots(student).empty())
        return StudentState::NoSchedule;
    return StudentState::NeedsTutor;
}

Vector<string> ClassService::unmatchedSubjects(Student& student) {
    if (student.getIsLocked()) return {};
    string studentId = student.getPersonID();
    set<string> covered;
    for (TutoringClass* item : classes_) {
        if (item->getStudentID() != studentId || !isAssigned(*item)) {
            continue;
        }
        if (!tutorById(item->getTutorID())) {
            continue;
        }
        for (auto& subject : SubjectUtils::parseClassSubjects(item->getSubject())) {
            covered.insert(subject);
        }
    }

    // So sánh tên đã chuẩn hóa, nhưng hiển thị theo cách viết và thứ tự học sinh đăng ký.
    Vector<string> remaining;
    for (auto& subject : student.getNeedSubjects()) {
        string key = SubjectUtils::canonical(subject);
        if (key.empty() || covered.count(key) > 0) {
            continue;
        }
        remaining.push_back(TextUtils::trim(subject));
        covered.insert(key);
    }
    return remaining;
}

Vector<string> ClassService::studentFreeSlots(Student& student) {
    return ScheduleUtils::freeSlots(
        ScheduleUtils::parseWindows(student.getAvailableSchedule()),
        bookedSlots(classes_, student.getPersonID(), {}, {}));
}

Vector<string> ClassService::tutorFreeSlots(Tutor& tutor) {
    return ScheduleUtils::freeSlots(
        ScheduleUtils::parseSlots(tutor.getAvailability()),
        bookedSlots(classes_, {}, tutor.getPersonID(), {}));
}

void ClassService::synchronize() {
    for (Student* student : students_) {
        student->setEnrolledClasses({});
    }
    for (Tutor* tutor : tutors_) {
        tutor->setCurrentStudents(0);
        tutor->setTeachingClasses({});
    }

    // Cùng một gia sư dạy nhiều môn cho một học sinh thì vẫn chỉ tính một học sinh.
    set<pair<string, string>> counted;
    for (TutoringClass* item : classes_) {
        Student* student = studentById(item->getStudentID());
        if (student && item->getGrade().empty() && GradeUtils::valid(student->getGrade())) {
            item->setGrade(student->getGrade());
        }
        if (!isAssigned(*item)) {
            continue;
        }
        // Lịch vẫn bị giữ khi thiếu một hồ sơ. Hiển thị lớp ở phía còn lại để đối chiếu.
        if (student) student->addEnrolledClass(item->getClassID());
        Tutor* tutor = tutorById(item->getTutorID());
        if (!tutor) continue;
        tutor->addTeachingClass(item->getClassID());
        if (counted.emplace(item->getTutorID(), item->getStudentID()).second) {
            tutor->setCurrentStudents(tutor->getCurrentStudents() + 1);
        }
    }

    for (Student* student : students_) {
        bool hasClasses = !student->getEnrolledClasses().empty();
        bool hasSubjects = !student->getNeedSubjects().empty();
        student->setIsMatched(!student->getIsLocked() && hasClasses && hasSubjects && unmatchedSubjects(*student).empty());
    }
}

bool ClassService::advanceSchoolYear(int year, string& error) {
    if (year < 1900 || year > 9999) {
        error = "Năm học không hợp lệ.";
        return false;
    }

    Vector<pair<Student*, Student>> originals;
    for (auto* student : students_) {
        if (student->getGradeYear() >= year) continue;
        if (!GradeUtils::valid(student->getGrade())) {
            error = "Cần kiểm tra khối của học sinh " + student->getPersonID() + ".";
            return false;
        }
        originals.push_back({student, *student});
    }
    if (originals.empty()) return true;

    set<string> promoted;
    for (auto& [student, original] : originals) {
        advanceGrade(*student, year);
        if (student->getGrade() != original.getGrade()) promoted.insert(student->getPersonID());
    }

    // Lớp khóa nằm trong kho lưu trữ và chỉ đổi khối khi mở lại thành công.
    Vector<pair<TutoringClass*, TutoringClass>> oldClasses;
    for (auto* lesson : classes_) {
        if (!promoted.count(lesson->getStudentID())) continue;
        auto* tutor = tutorById(lesson->getTutorID());
        const auto grade = studentById(lesson->getStudentID())->getGrade();
        oldClasses.push_back({lesson, *lesson});
        if (tutor && canTeachAtGrade(*tutor, *lesson, grade)) {
            setClassGrade(*lesson, grade);
        } else {
            // Giữ thỏa thuận cũ khi chuyển cấp, không tự gán thêm khối dạy cho gia sư.
            lesson->setPreviousGrade(true);
        }
    }

    // Lên khối không tạo xung đột lịch, sĩ số hay môn. Xung đột đã có vẫn hiện để đối chiếu.
    if (countInvalidClasses(false)) {
        error = "Hãy kiểm tra các lớp đang mở trước khi cập nhật năm học.";
    } else if (synchronizeAndSave(error)) {
        return true;
    }
    for (auto& [lesson, original] : oldClasses) *lesson = original;
    for (auto& [student, original] : originals) *student = original;
    synchronize();
    return false;
}

namespace {

constexpr char kTutorUnavailable[] = "Gia sư không còn đủ điều kiện nhận lớp. Hãy tìm lại gia sư.";

bool sameAssignment(TutoringClass& candidate, TutoringClass& previous) {
    return candidate.getClassID() == previous.getClassID() &&
           candidate.getStudentID() == previous.getStudentID() &&
           candidate.getTutorID() == previous.getTutorID() &&
           candidate.getGrade() == previous.getGrade() &&
           candidate.getRatePerHour() == previous.getRatePerHour();
}

bool validateClassDetails(TutoringClass& candidate, TutoringClass* previous, bool scheduleChanged,
                          string& error) {
    if (!Validator::validClassDates(candidate.getCreatedAt(), candidate.getUpdatedAt())) {
        error = "Ngày tạo và ngày cập nhật lớp phải hợp lệ. Ngày cập nhật không được trước ngày tạo.";
        return false;
    }
    if (!Validator::isValidDate(candidate.getStartDate())) {
        error = "Ngày bắt đầu không hợp lệ (dd/MM/yyyy).";
        return false;
    }
    int start = Validator::dateNumber(candidate.getStartDate());
    int created = Validator::dateNumber(candidate.getCreatedAt());
    if ((!previous || previous->getStartDate() != candidate.getStartDate()) && start < created) {
        error = "Ngày bắt đầu không thể trước ngày tạo lớp.";
        return false;
    }
    if (!Validator::isNonNegativeNumber(candidate.getRatePerHour())) {
        error = "Học phí phải là số không âm.";
        return false;
    }

    // Chỉ cho phép lịch trống nếu giữ nguyên lịch của lớp cũ.
    if (!ScheduleUtils::valid(candidate.getSchedule(), !scheduleChanged)) {
        error = "Lớp cần có lịch hợp lệ, mỗi ngày chỉ có một buổi và giờ kết thúc sau giờ bắt đầu.";
        return false;
    }
    // Ngày bắt đầu là ngày của buổi đầu tiên. Chỉ giữ ngày lịch sử khi lớp đã bắt đầu.
    const bool dateChanged = !previous || previous->getStartDate() != candidate.getStartDate();
    const int today = Validator::localToday();
    if (((dateChanged && start >= today) || (scheduleChanged && start > today)) &&
        !ScheduleUtils::includesDate(candidate.getSchedule(), candidate.getStartDate())) {
        error = "Lịch mới không có buổi vào ngày bắt đầu " + candidate.getStartDate() +
                ". Hãy giữ thứ của buổi đầu hoặc chọn lại ngày nếu lớp chưa có phiếu thu.";
        return false;
    }
    return true;
}

bool validateGrade(TutoringClass& candidate, Student& student, string& error) {
    string grade = candidate.getGrade();
    string titleGrade = GradeUtils::fromTitle(candidate.getSubject());
    const bool correctGrade = candidate.hasPreviousGrade()
        ? student.getGradeYear() > 0 && TextUtils::toInt(grade) < TextUtils::toInt(student.getGrade())
        : grade == student.getGrade();
    if (!GradeUtils::valid(grade) || !GradeUtils::valid(student.getGrade()) || !correctGrade ||
        (!titleGrade.empty() && titleGrade != grade)) {
        error = "Khối của lớp phải trùng với khối học sinh.";
        return false;
    }
    return true;
}

// Một lớp đã lưu có thể dạy môn không còn đăng ký. Chỉ chặn việc bỏ thêm môn đang học.
bool losesSubject(const Vector<string>& taught, const Vector<string>& before,
                  const Vector<string>& after) {
    for (const auto& subject : taught) {
        if (SubjectUtils::contains(before, subject) && !SubjectUtils::contains(after, subject)) return true;
    }
    return false;
}

bool validTutorProfile(Tutor& proposed, string& error) {
    if (!GradeUtils::validList(proposed.getTeachingGrades()) || proposed.getSubjects().empty() ||
        !ScheduleUtils::valid(proposed.getAvailability()) ||
        !Validator::isValidDate(proposed.getDateOfBirth()) ||
        !Validator::isValidPhone(proposed.getPhone()) ||
        !Validator::isNonNegativeNumber(proposed.getRatePerHour()) ||
        proposed.getYearsOfExperience() < 0) {
        error = "Hồ sơ gia sư chứa môn, lịch, ngày sinh, số điện thoại hoặc học phí không hợp lệ.";
        return false;
    }
    return true;
}

bool fitsSchedule(string schedule, Student& student, Tutor& tutor, bool requireExactHours) {
    auto common = ScheduleUtils::commonSlots(student.getAvailableSchedule(), tutor.getAvailability());
    return ScheduleUtils::isSubset(schedule, common, !requireExactHours);
}

bool sharesSubject(TutoringClass& other, const Vector<string>& subjects) {
    auto enrolled = SubjectUtils::parseClassSubjects(other.getSubject());
    for (auto& subject : subjects) {
        if (SubjectUtils::contains(enrolled, subject)) {
            return true;
        }
    }
    return false;
}

} // namespace

bool ClassService::checkOtherClasses(TutoringClass& candidate, TutoringClass* previous,
                                     Vector<string>& subjects, string& error) {
    const bool matching = !previous || candidate.getSubject() != previous->getSubject();
    const bool rescheduling = !previous || candidate.getSchedule() != previous->getSchedule();
    set<string> assignedStudents;

    for (TutoringClass* other : classes_) {
        if (other == previous || !isAssigned(*other)) {
            continue;
        }

        bool sameStudent = other->getStudentID() == candidate.getStudentID();
        bool sameTutor = other->getTutorID() == candidate.getTutorID();
        if (!sameStudent && !sameTutor) {
            continue;
        }
        if (matching && sameStudent && sameTutor) {
            error = "Học sinh đã có lớp đang hiệu lực với gia sư này.";
            return false;
        }
        if (matching && sameStudent && sharesSubject(*other, subjects)) {
            error = "Môn này đã được ghép ở một lớp khác.";
            return false;
        }
        if (sameTutor) {
            assignedStudents.insert(other->getStudentID());
        }

        if (rescheduling && ScheduleUtils::intersects(candidate.getSchedule(), other->getSchedule())) {
            bool timed = candidate.getSchedule().find(':') != string::npos &&
                         other->getSchedule().find(':') != string::npos;
            error = string("Lịch học ") + (timed ? "trùng giờ" : "trùng ngày") + " với lớp " +
                    other->getClassID() + (sameStudent ? " của học sinh." : " của gia sư.");
            return false;
        }
    }

    // Đếm trực tiếp từ lớp đang mở vì số học sinh trên hồ sơ có thể chưa cập nhật.
    if (!previous && assignedStudents.size() >= MatchingService::kMaxStudentsPerTutor) {
        error = kTutorUnavailable;
        return false;
    }
    return true;
}

bool ClassService::validate(TutoringClass& candidate, TutoringClass* previous, string& error,
                            Student* oldStudent, Tutor* oldTutor) {
    if (candidate.getClassID().empty()) {
        error = "Mã lớp không hợp lệ.";
        return false;
    }
    if (previous && !sameAssignment(candidate, *previous)) {
        error = "Không thể đổi mã lớp, học sinh, gia sư, khối hoặc học phí sau khi ghép.";
        return false;
    }

    Student* student = studentById(candidate.getStudentID());
    if (!student) {
        error = "Học sinh không tồn tại.";
        return false;
    }
    if (!TutoringClass::validStatus(candidate.getStatus()) ||
        (previous && !TutoringClass::validStatus(previous->getStatus()))) {
        error = "Chỉ được tạo hoặc sửa lớp đang mở. Hãy dùng chức năng khóa hoặc mở khóa lớp.";
        return false;
    }
    Tutor* tutor = tutorById(candidate.getTutorID());
    if (candidate.getTutorID().empty() || !tutor) {
        error = "Gia sư không tồn tại.";
        return false;
    }

    bool scheduleChanged = !previous || previous->getSchedule() != candidate.getSchedule();
    if (!validateClassDetails(candidate, previous, scheduleChanged, error)) {
        return false;
    }
    if (scheduleChanged && !ScheduleUtils::validLessonDurations(
            candidate.getSchedule(), previous ? previous->getSchedule() : string{})) {
        error = "Mỗi buổi mới hoặc đổi giờ phải kéo dài ít nhất 60 phút.";
        return false;
    }
    const bool addingSubjects = previous && previous->getSubject() != candidate.getSubject();
    const bool matching = !previous || addingSubjects;
    if (matching && student->getIsLocked()) {
        error = "Học sinh đang bị khóa. Hãy mở khóa hồ sơ học sinh trước khi tiếp tục.";
        return false;
    }
    const auto title = candidate.getSubject();
    auto subjects = SubjectUtils::parseClassSubjects(title);
    // Bộ tách chuẩn hóa tên và bỏ môn trùng. Phát hiện cả bí danh lặp như "Anh, Tiếng Anh".
    if (matching) {
        size_t count = 1;
        for (char ch : title) if (ch == ',') ++count;
        if (subjects.size() != count) {
            error = "Danh sách môn học không được để trống hoặc lặp lại cùng một môn.";
            return false;
        }
    }
    if (addingSubjects) {
        const auto original = SubjectUtils::parseClassSubjects(previous->getSubject());
        if (subjects.size() <= original.size() || !SubjectUtils::containsAll(subjects, original)) {
            error = "Chỉ có thể thêm môn mới và phải giữ nguyên các môn đang học.";
            return false;
        }
        if (!tutor->getIsAvailable()) {
            error = "Hãy mở khóa gia sư trước khi bổ sung môn.";
            return false;
        }
    }
    if (candidate.hasPreviousGrade() &&
        (!previous || !previous->hasPreviousGrade() || addingSubjects ||
         (oldStudent && oldStudent->getGrade() != student->getGrade()))) {
        error = "Lớp đang giữ khối của năm trước. Cần đối chiếu lại khối và môn với gia sư.";
        return false;
    }
    if (!validateGrade(candidate, *student, error)) return false;
    if (subjects.empty() || (matching && !SubjectUtils::allFitGrade(subjects, candidate.getGrade()))) {
        error = "Môn học không phù hợp với khối hiện tại. Hãy kiểm tra môn đăng ký của học sinh.";
        return false;
    }

    // Khi đọc hoặc sửa lớp cũ, chỉ kiểm tra điều kiện bị thay đổi. Việc khóa hồ sơ,
    // đổi số điện thoại hay sửa lịch không yêu cầu đăng ký lại các môn của lớp cũ.
    if ((matching && !SubjectUtils::containsAll(student->getNeedSubjects(), subjects)) ||
        (oldStudent && losesSubject(subjects, oldStudent->getNeedSubjects(), student->getNeedSubjects()))) {
        error = "Môn của lớp chưa có trong danh sách môn học sinh đăng ký.";
        return false;
    }
    if ((matching && !SubjectUtils::containsAll(tutor->getSubjects(), subjects)) ||
        (oldTutor && losesSubject(subjects, oldTutor->getSubjects(), tutor->getSubjects()))) {
        error = "Gia sư phải dạy được tất cả môn được ghi trong lớp.";
        return false;
    }
    if (!previous && candidate.getRatePerHour() != tutor->getRatePerHour()) {
        error = "Học phí lớp phải đúng với học phí của gia sư.";
        return false;
    }
    if ((matching || (oldTutor && oldTutor->teachesGrade(candidate.getGrade()))) &&
        !tutor->teachesGrade(candidate.getGrade())) {
        error = "Gia sư không đăng ký dạy khối " + candidate.getGrade() + ".";
        return false;
    }

    if (matching || (oldStudent && oldStudent->getBudgetPerHour() != student->getBudgetPerHour())) {
        const auto budget = TextUtils::toLongLong(student->getBudgetPerHour(), -1);
        const auto fee = TextUtils::toLongLong(candidate.getRatePerHour(), -1);
        if (budget < 0 || (budget > 0 && fee > budget)) {
            error = "Học phí của lớp vượt ngân sách học sinh.";
            return false;
        }
    }

    const auto schedule = candidate.getSchedule();
    const bool studentHoursChanged = oldStudent &&
        oldStudent->getAvailableSchedule() != student->getAvailableSchedule();
    const bool tutorHoursChanged = oldTutor && oldTutor->getAvailability() != tutor->getAvailability();
    if (!schedule.empty() &&
        (((scheduleChanged || matching) && !fitsSchedule(schedule, *student, *tutor, scheduleChanged)) ||
         (studentHoursChanged && !ScheduleUtils::isSubset(schedule, student->getAvailableSchedule())) ||
         (tutorHoursChanged && !ScheduleUtils::isSubset(schedule, tutor->getAvailability())))) {
        error = "Lịch lớp phải nằm trong giờ rảnh chung của học sinh và gia sư.";
        return false;
    }

    if ((matching || scheduleChanged) && !checkOtherClasses(candidate, previous, subjects, error)) {
        return false;
    }
    if (!previous && !MatchingService::meetsRequirementsForSubjects(*student, *tutor, subjects, this)) {
        error = kTutorUnavailable;
        return false;
    }
    return true;
}

bool ClassService::synchronizeAndSave(string& error, const Trash::Change* change,
                                      const optional<string>& contracts) {
    synchronize();
    if (!FileManager::saveAll(students_, tutors_, classes_, change, contracts)) {
        error = FileManager::storageError();
        if (error.empty()) error = "Không thể lưu đồng bộ dữ liệu. Các thay đổi đã được hoàn tác.";
        return false;
    }
    return true;
}

string ClassService::nextStudentId() {
    auto ids = FileManager::deletedIds(Trash::Kind::Student);
    for (auto* item : students_) ids.push_back(item->getPersonID());
    for (auto* item : classes_) ids.push_back(item->getStudentID());
    for (auto& item : FileManager::lockedClasses()) ids.push_back(item.getStudentID());
    if (!ContractService::collectReferenceIds("STUDENT", ids)) return {};
    return IdGenerator::next("SV", ids);
}

string ClassService::nextTutorId() {
    auto ids = FileManager::deletedIds(Trash::Kind::Tutor);
    for (auto* item : tutors_) ids.push_back(item->getPersonID());
    for (auto* item : classes_) ids.push_back(item->getTutorID());
    for (auto& item : FileManager::lockedClasses()) ids.push_back(item.getTutorID());
    if (!ContractService::collectReferenceIds("TUTOR", ids)) return {};
    return IdGenerator::next("GS", ids);
}

static Vector<string> reservedClassIds() {
    auto ids = FileManager::legacyRequestIds();
    for (auto& id : FileManager::deletedIds(Trash::Kind::Class)) ids.push_back(id);
    return ids;
}

string ClassService::nextClassId() {
    auto ids = reservedClassIds();
    if (!ContractService::collectReferenceIds("CLASS", ids)) return {};
    for (TutoringClass* item : classes_) {
        ids.push_back(item->getClassID());
    }
    return IdGenerator::next("LH", ids);
}

bool ClassService::create(TutoringClass candidate, string& error) {
    Student* student = studentById(candidate.getStudentID());
    if (!student) {
        error = "Học sinh không tồn tại.";
        return false;
    }
    if (candidate.getGrade().empty()) {
        candidate.setGrade(student->getGrade());
    }
    if (GradeUtils::fromTitle(candidate.getSubject()).empty()) {
        candidate.setSubject(candidate.getGrade() + " - " + candidate.getSubject());
    }

    // Lớp mới không kế thừa ngoại lệ trong dữ liệu cũ.
    candidate.setPreviousGrade(false);
    candidate.setGradeException("");
    candidate.setTutorConsent("");
    if (!validate(candidate, nullptr, error)) {
        return false;
    }

    string id = candidate.getClassID();
    if (classById(id) || ContractService::hasSavedReference("CLASS", id)) {
        error = "Mã lớp đã được sử dụng hoặc có hợp đồng liên quan.";
        return false;
    }
    for (auto& reserved : reservedClassIds()) {
        if (id == reserved) {
            error = "Mã lớp đã được dùng trong dữ liệu lưu trữ.";
            return false;
        }
    }

    return insertClassWithContract(candidate, false, error);
}

bool ClassService::insertClassWithContract(TutoringClass& candidate, bool restoring, string& error) {
    // Hợp đồng cần tra được lớp và hai hồ sơ trước khi kiểm tra liên kết.
    auto* item = new TutoringClass(candidate);
    classes_.push_back(item);
    const string id = item->getClassID();
    ContractService ledger(students_, tutors_, classes_);
    optional<string> contracts;
    Trash::Change restore{Trash::Kind::Class, id, {}};
    if (ledger.prepareClassContract(id, restoring, contracts, error) &&
        synchronizeAndSave(error, restoring ? &restore : nullptr, contracts)) return true;

    classes_.pop_back();
    delete item;
    synchronize();
    return false;
}

bool ClassService::canChangeStartDate(TutoringClass& item) {
    if (item.getStatus() != TutoringClass::OPEN ||
        Validator::dateNumber(item.getStartDate()) <= Validator::localToday()) return false;
    ContractService ledger(students_, tutors_, classes_);
    const auto* contract = ledger.forClass(item.getClassID());
    return contract && !ledger.hasPaymentHistory(contract->id);
}

bool ClassService::update(string id, TutoringClass candidate, string& error) {
    TutoringClass* current = classById(id);
    if (!current) {
        error = "Không tìm thấy lớp học.";
        return false;
    }
    if (candidate.hasPreviousGrade() != current->hasPreviousGrade() ||
        candidate.getGradeException() != current->getGradeException() ||
        candidate.getTutorConsent() != current->getTutorConsent() ||
        candidate.getCreatedAt() != current->getCreatedAt()) {
        error = "Không được sửa thông tin lịch sử của lớp.";
        return false;
    }
    if (!validate(candidate, current, error)) {
        return false;
    }
    bool dateChanged = current->getStartDate() != candidate.getStartDate();
    if (dateChanged) {
        if (!canChangeStartDate(*current)) {
            error = "Chỉ được đổi ngày khi lớp chưa bắt đầu và chưa từng ghi nhận khoản thu.";
            return false;
        }
        if (Validator::dateNumber(candidate.getStartDate()) < Validator::localToday()) {
            error = "Ngày bắt đầu mới không được ở quá khứ.";
            return false;
        }
    }

    TutoringClass original = *current;
    *current = candidate;
    if (!synchronizeAndSave(error)) {
        *current = original;
        synchronize();
        return false;
    }
    return true;
}

template <class T>
bool ClassService::archiveRecord(Vector<T*>& records, T* item, Trash::Kind kind, string id, string& error) {
    for (size_t i = 0; i < records.size(); ++i) {
        if (!item || records[i] != item) continue;
        Trash::Change change{kind, id, item->toString()};
        optional<string> contracts;
        if (kind == Trash::Kind::Class) {
            // Đọc hợp đồng khi lớp vẫn còn trong danh sách. Cả hai thay đổi được lưu cùng lúc.
            ContractService ledger(students_, tutors_, classes_);
            if (!ledger.prepareClassCancellation(id, contracts, error)) return false;
        }
        Vector<T*> originalOrder = records;
        records.erase(i);
        if (!synchronizeAndSave(error, &change, contracts)) {
            records = originalOrder;
            synchronize();
            return false;
        }
        delete item;
        return true;
    }
    error = kind == Trash::Kind::Class ? "Không tìm thấy lớp cần khóa." : "Không tìm thấy hồ sơ.";
    return false;
}

bool ClassService::removeStudent(string id, string& error) {
    if (!canDeleteStudent(id)) {
        error = "Học sinh còn lớp học hoặc hợp đồng liên quan.";
        return false;
    }
    return archiveRecord(students_, studentById(id), Trash::Kind::Student, id, error);
}

bool ClassService::removeTutor(string id, string& error) {
    if (!canDeleteTutor(id)) {
        error = "Gia sư còn lớp học hoặc hợp đồng liên quan.";
        return false;
    }
    return archiveRecord(tutors_, tutorById(id), Trash::Kind::Tutor, id, error);
}

bool ClassService::lockClass(string id, string& error) {
    return archiveRecord(classes_, classById(id), Trash::Kind::Class, id, error);
}

template <class T>
bool ClassService::restoreProfile(Vector<T*>& records, Vector<T> deleted, Trash::Kind kind,
                                  string id, string& error) {
    for (auto& item : deleted) {
        if (item.getPersonID() != id) continue;
        for (auto* person : records) {
            if (person->getPersonID() == id ||
                (person->getDateOfBirth() == item.getDateOfBirth() &&
                 Validator::phoneDigits(person->getPhone()) == Validator::phoneDigits(item.getPhone()) &&
                 TextUtils::normalize(person->getFullName()) == TextUtils::normalize(item.getFullName()))) {
                error = "Hồ sơ trùng với " + person->getPersonID() + " trong danh sách hiện tại.";
                return false;
            }
        }
        Trash::Change change{kind, id, {}};
        auto* restored = new T(item);
        records.push_back(restored);
        if (synchronizeAndSave(error, &change)) return true;

        records.pop_back();
        delete restored;
        synchronize();
        return false;
    }
    error = "Không tìm thấy hồ sơ cần khôi phục trong dữ liệu cũ.";
    return false;
}

bool ClassService::restoreStudent(string id, string& error) {
    auto deleted = FileManager::deletedStudents();
    for (auto& student : deleted) {
        if (student.getPersonID() == id && GradeUtils::valid(student.getGrade())) {
            advanceGrade(student, currentSchoolYear());
        }
    }
    return restoreProfile(students_, deleted, Trash::Kind::Student, id, error);
}

bool ClassService::restoreTutor(string id, string& error) {
    return restoreProfile(tutors_, FileManager::deletedTutors(), Trash::Kind::Tutor, id, error);
}

bool ClassService::unlockClass(string id, string& error) {
    if (classById(id)) {
        error = "Mã lớp đã được sử dụng.";
        return false;
    }
    for (auto& item : FileManager::lockedClasses()) {
        if (item.getClassID() != id) continue;
        Student* student = studentById(item.getStudentID());
        Tutor* tutor = tutorById(item.getTutorID());
        if (!student || !tutor) {
            error = "Cần khôi phục hồ sơ học sinh " + item.getStudentID() +
                    " và gia sư " + item.getTutorID() + " trước khi mở khóa lớp.";
            return false;
        }
        // Vẫn cho mở lại lớp cũ kể cả khi học sinh hoặc gia sư đang bị khóa, nhưng phải
        // kiểm tra xung đột với các lớp đang mở, sĩ số gia sư, lịch rảnh và khối/môn.
        auto subjects = SubjectUtils::parseClassSubjects(item.getSubject());
        if (subjects.empty()) {
            error = "Lớp học không có môn học hợp lệ.";
            return false;
        }
        const auto grade = student->getGrade();
        const auto titleGrade = GradeUtils::fromTitle(item.getSubject());
        const bool updateGrade = item.getGrade() != grade || item.hasPreviousGrade() ||
                                 (!titleGrade.empty() && titleGrade != grade);
        if (updateGrade && GradeUtils::valid(grade)) {
            const int oldGradeNum = TextUtils::toInt(item.getGrade(), 0);
            const int newGradeNum = TextUtils::toInt(grade, 0);
            if (canTeachAtGrade(*tutor, item, grade)) {
                setClassGrade(item, grade);
                subjects = SubjectUtils::parseClassSubjects(item.getSubject());
            } else if (oldGradeNum > 0 && newGradeNum > oldGradeNum &&
                       student->getGradeYear() > 0 && GradeUtils::valid(item.getGrade()) &&
                       (titleGrade.empty() || titleGrade == item.getGrade())) {
                // Giữ thỏa thuận khối cũ như advanceSchoolYear(), không tự ép khối mà gia sư không dạy.
                item.setPreviousGrade(true);
            } else {
                error = "Khối hoặc môn của lớp " + id + " không còn phù hợp với học sinh (khối " +
                        grade + ") và gia sư. Hãy cập nhật khối/môn trước khi mở khóa.";
                return false;
            }
            auto now = time(nullptr);
            char date[11];
            auto* today = localtime(&now);
            if (!today || !strftime(date, sizeof(date), "%d/%m/%Y", today) ||
                !Validator::validClassDates(item.getCreatedAt(), date)) {
                error = "Không thể cập nhật khối của lớp " + id + ". Hãy kiểm tra ngày trên máy và ngày tạo lớp.";
                return false;
            }
            item.setUpdatedAt(date);
        }
        if (!item.getSchedule().empty()) {
            if (!ScheduleUtils::isSubset(item.getSchedule(), student->getAvailableSchedule())) {
                error = "Lịch lớp " + id + " không còn nằm trong giờ rảnh hiện tại của học sinh.";
                return false;
            }
            if (!ScheduleUtils::isSubset(item.getSchedule(), tutor->getAvailability())) {
                error = "Lịch lớp " + id + " không còn nằm trong giờ rảnh hiện tại của gia sư.";
                return false;
            }
        }
        if (!checkOtherClasses(item, nullptr, subjects, error)) {
            if (error == kTutorUnavailable) {
                error = "Gia sư đã nhận đủ " + to_string(MatchingService::kMaxStudentsPerTutor) +
                        " học sinh. Hãy khóa bớt lớp khác của gia sư trước khi mở khóa lớp này.";
            }
            return false;
        }

        return insertClassWithContract(item, true, error);
    }
    error = "Không tìm thấy lớp đã khóa.";
    return false;
}

bool ClassService::validateProfileChanges(Student* oldStudent, Tutor* oldTutor, string& error) {
    for (TutoringClass* item : classes_) {
        bool affectsStudent = oldStudent && item->getStudentID() == oldStudent->getPersonID();
        bool affectsTutor =
            oldTutor && item->getTutorID() == oldTutor->getPersonID() && isAssigned(*item);
        if (!affectsStudent && !affectsTutor) {
            continue;
        }
        if (!validate(*item, item, error, oldStudent, oldTutor)) {
            error = "Hồ sơ mới làm lớp " + item->getClassID() + " không hợp lệ: " + error;
            return false;
        }
    }
    return true;
}

bool ClassService::setStudentLocked(Student& student, bool locked, string& error) {
    if (studentById(student.getPersonID()) != &student) {
        error = "Không tìm thấy hồ sơ học sinh.";
        return false;
    }
    const bool original = student.getIsLocked();
    if (original == locked) return true;
    student.setIsLocked(locked);
    if (synchronizeAndSave(error)) return true;
    student.setIsLocked(original);
    synchronize();
    return false;
}

bool ClassService::setTutorLocked(Tutor& tutor, bool locked, string& error) {
    if (tutorById(tutor.getPersonID()) != &tutor) {
        error = "Không tìm thấy hồ sơ gia sư.";
        return false;
    }
    const bool available = tutor.getIsAvailable();
    if (available == !locked) return true;
    tutor.setIsAvailable(!locked);
    if (synchronizeAndSave(error)) return true;
    tutor.setIsAvailable(available);
    synchronize();
    return false;
}

bool ClassService::updateStudent(Student& student, Student proposed, string& error) {
    if (student.getPersonID() != proposed.getPersonID()) {
        error = "Không được đổi mã học sinh sau khi tạo.";
        return false;
    }
    if (!GradeUtils::valid(proposed.getGrade()) || proposed.getNeedSubjects().empty() ||
        !ScheduleUtils::validAvailability(proposed.getAvailableSchedule()) ||
        !Validator::isValidDate(proposed.getDateOfBirth()) ||
        !Validator::isValidPhone(proposed.getPhone()) ||
        !Validator::isNonNegativeNumber(proposed.getBudgetPerHour())) {
        error = "Hồ sơ học sinh chứa môn, lịch, ngày sinh, số điện thoại hoặc ngân sách không hợp lệ.";
        return false;
    }

    // Khi lên cấp, có thể giữ môn đang học theo thỏa thuận cũ nhưng không đăng ký thêm môn sai khối.
    const auto existing = student.getNeedSubjects();
    for (const auto& subject : proposed.getNeedSubjects()) {
        if (student.getGrade() == proposed.getGrade() && SubjectUtils::contains(existing, subject)) continue;
        if (!SubjectUtils::fitsGrade(subject, TextUtils::toInt(proposed.getGrade()))) {
            error = "Môn " + subject + " không phù hợp với khối " + proposed.getGrade() + ".";
            return false;
        }
    }

    Student original = student;
    // Đổi khóa hoặc thông tin liên hệ không làm mất các năm chưa tính.
    const int year = student.getGradeYear();
    proposed.setGradeYear(student.getGrade() == proposed.getGrade() ? year : max(year, currentSchoolYear()));
    student = proposed;
    if (!validateProfileChanges(&original, nullptr, error) || !synchronizeAndSave(error)) {
        student = original;
        synchronize();
        return false;
    }
    return true;
}

bool ClassService::updateTutor(Tutor& tutor, Tutor proposed, string& error) {
    if (tutor.getPersonID() != proposed.getPersonID()) {
        error = "Không được đổi mã gia sư sau khi tạo.";
        return false;
    }
    if (!validTutorProfile(proposed, error)) return false;

    Tutor original = tutor;
    tutor = proposed;
    // Khôi phục khối hoặc môn cuối cùng còn thiếu đều cho phép lớp bắt kịp khối mới.
    Vector<pair<TutoringClass*, TutoringClass>> oldClasses;
    for (auto* lesson : classes_) {
        if (!lesson->hasPreviousGrade() || lesson->getTutorID() != tutor.getPersonID()) continue;
        auto* student = studentById(lesson->getStudentID());
        if (!student) continue;
        const auto grade = student->getGrade();
        if (!canTeachAtGrade(tutor, *lesson, grade) || canTeachAtGrade(original, *lesson, grade)) continue;
        oldClasses.push_back({lesson, *lesson});
        setClassGrade(*lesson, grade);
    }
    if (!validateProfileChanges(nullptr, &original, error) || !synchronizeAndSave(error)) {
        for (auto& [lesson, saved] : oldClasses) *lesson = saved;
        tutor = original;
        synchronize();
        return false;
    }
    return true;
}

bool ClassService::canDeleteStudent(string id) {
    if (ContractService::hasSavedReference("STUDENT", id)) {
        return false;
    }
    for (TutoringClass* item : classes_) {
        if (item->getStudentID() == id) {
            return false;
        }
    }
    for (auto& item : FileManager::lockedClasses()) {
        if (item.getStudentID() == id) {
            return false;
        }
    }
    return true;
}

bool ClassService::canDeleteTutor(string id) {
    if (ContractService::hasSavedReference("TUTOR", id)) {
        return false;
    }
    for (TutoringClass* item : classes_) {
        if (item->getTutorID() == id) {
            return false;
        }
    }
    for (auto& item : FileManager::lockedClasses()) {
        if (item.getTutorID() == id) {
            return false;
        }
    }
    return true;
}

bool ClassService::hasAssignedSubject(string studentId, string subject) {
    if (SubjectUtils::canonical(subject).empty()) {
        return false;
    }
    for (TutoringClass* item : classes_) {
        if (item->getStudentID() != studentId || !isAssigned(*item) || !tutorById(item->getTutorID())) {
            continue;
        }
        auto enrolled = SubjectUtils::parseClassSubjects(item->getSubject());
        if (SubjectUtils::contains(enrolled, subject)) {
            return true;
        }
    }
    return false;
}

bool ClassService::isAssignedTo(string studentId, string tutorId) {
    for (TutoringClass* item : classes_) {
        if (item->getStudentID() == studentId && item->getTutorID() == tutorId && isAssigned(*item)) {
            return true;
        }
    }
    return false;
}

int ClassService::countDuplicateAssignments() {
    int duplicates = 0;
    set<pair<string, string>> seen;
    for (TutoringClass* item : classes_) {
        if (!isAssigned(*item)) {
            continue;
        }
        auto assignment = make_pair(item->getTutorID(), item->getStudentID());
        if (seen.count(assignment) > 0) {
            ++duplicates;
        }
        seen.insert(assignment);
    }
    return duplicates;
}

// Hồ sơ DELETED của phiên bản cũ chỉ hợp lệ cho lớp đã khóa.
set<string> ClassService::brokenLockedClassIds(Vector<TutoringClass>& locked) {
    optional<Vector<string>> deletedStudents, deletedTutors;
    auto archived = [](optional<Vector<string>>& ids, Trash::Kind kind, const string& id) {
        if (!ids) ids = FileManager::deletedIds(kind);
        return find(ids->begin(), ids->end(), id) != ids->end();
    };
    set<string> broken;
    for (auto& lesson : locked) {
        const string sid = lesson.getStudentID(), tid = lesson.getTutorID();
        if ((!studentById(sid) && !archived(deletedStudents, Trash::Kind::Student, sid)) ||
            (!tutorById(tid) && !archived(deletedTutors, Trash::Kind::Tutor, tid))) {
            broken.insert(lesson.getClassID());
        }
    }
    return broken;
}

int ClassService::countBrokenReferences() {
    auto locked = FileManager::lockedClasses();
    int invalid = static_cast<int>(brokenLockedClassIds(locked).size());
    for (TutoringClass* item : classes_) {
        if (!studentById(item->getStudentID()) || !tutorById(item->getTutorID())) {
            ++invalid;
        }
    }
    return invalid;
}

namespace {

void addWarning(map<string, string>& warnings, TutoringClass& item, const string& reason) {
    auto& text = warnings[item.getClassID()];
    if (!text.empty()) text += '\n';
    text += reason;
}

} // namespace

// Chỉ so các lớp cùng học sinh hoặc gia sư. Ghi nhận cả hai phía, kể cả lớp đọc trước.
map<string, string> ClassService::blockingClassWarnings() const {
    map<string, string> conflicts;
    map<string, Vector<TutoringClass*>> byStudent, byTutor;
    auto flagPair = [&](TutoringClass& first, TutoringClass& second, const string& reason) {
        addWarning(conflicts, first, reason + second.getClassID() + ".");
        addWarning(conflicts, second, reason + first.getClassID() + ".");
    };
    for (auto* item : classes_) {
        if (!ClassService::isAssigned(*item)) continue;
        const auto studentId = item->getStudentID();
        const auto tutorId = item->getTutorID();
        auto& studentClasses = byStudent[studentId];
        auto& tutorClasses = byTutor[tutorId];
        const auto subjects = SubjectUtils::parseClassSubjects(item->getSubject());
        for (auto* other : studentClasses) {
            const bool sameTutor = other->getTutorID() == tutorId;
            if (sameTutor) flagPair(*item, *other, "Trùng cặp học sinh và gia sư với lớp ");
            if (sharesSubject(*other, subjects)) flagPair(*item, *other, "Trùng môn với lớp ");
            if (ScheduleUtils::intersects(item->getSchedule(), other->getSchedule())) {
                flagPair(*item, *other, sameTutor ? "Trùng lịch với lớp " : "Trùng lịch học sinh với lớp ");
            }
        }
        for (auto* other : tutorClasses) {
            if (other->getStudentID() == studentId) continue; // Đã kiểm tra cùng học sinh ở trên.
            if (ScheduleUtils::intersects(item->getSchedule(), other->getSchedule()))
                flagPair(*item, *other, "Trùng lịch gia sư với lớp ");
        }
        studentClasses.push_back(item);
        tutorClasses.push_back(item);
    }
    for (const auto& [id, lessons] : byTutor) {
        if (lessons.size() <= MatchingService::kMaxStudentsPerTutor) continue;
        set<string> students;
        for (auto* lesson : lessons) students.insert(lesson->getStudentID());
        if (students.size() <= MatchingService::kMaxStudentsPerTutor) continue;
        const string reason = "Gia sư " + id + " đang dạy " + to_string(students.size()) +
                              " học sinh, vượt giới hạn " + to_string(MatchingService::kMaxStudentsPerTutor) + ".";
        for (auto* lesson : lessons) addWarning(conflicts, *lesson, reason);
    }
    return conflicts;
}
bool ClassService::hasBlockingConflicts() const {
    return !blockingClassWarnings().empty();
}

map<string, string> ClassService::classWarnings() {
    auto warnings = blockingClassWarnings();
    const int today = Validator::localToday();
    for (auto* item : classes_) {
        auto warn = [&](const string& reason) { addWarning(warnings, *item, reason); };
        string error;
        if (!validate(*item, item, error)) warn(error);
        auto* student = studentById(item->getStudentID());
        auto* tutor = tutorById(item->getTutorID());
        if (!student || !tutor) continue;

        const auto subjects = SubjectUtils::parseClassSubjects(item->getSubject());
        if (!SubjectUtils::containsAll(student->getNeedSubjects(), subjects))
            warn("Môn học khác đăng ký hiện tại của học sinh.");
        if (!SubjectUtils::containsAll(tutor->getSubjects(), subjects))
            warn("Gia sư không còn đăng ký dạy đủ môn của lớp.");
        // Thỏa thuận giữ khối cũ được đối chiếu với khối của lớp, không ép lên khối mới.
        const auto grade = item->getGrade();
        if (GradeUtils::valid(grade)) {
            if (!tutor->teachesGrade(grade)) warn("Gia sư không đăng ký dạy khối " + grade + ".");
            if (!SubjectUtils::allFitGrade(subjects, grade)) warn("Môn học không phù hợp với khối " + grade + ".");
        }
        const auto budget = TextUtils::toLongLong(student->getBudgetPerHour(), -1);
        const auto fee = TextUtils::toLongLong(item->getRatePerHour(), -1);
        if (budget > 0 && fee > budget) warn("Học phí vượt ngân sách hiện tại của học sinh.");

        const auto schedule = item->getSchedule();
        if (schedule.empty()) {
            warn("Lớp chưa có lịch học.");
            continue;
        }
        if (!ScheduleUtils::isSubset(schedule, student->getAvailableSchedule()))
            warn("Lịch lớp nằm ngoài giờ rảnh của học sinh.");
        if (!ScheduleUtils::isSubset(schedule, tutor->getAvailability()))
            warn("Lịch lớp nằm ngoài giờ rảnh của gia sư.");
        if (Validator::dateNumber(item->getStartDate()) > today &&
            !ScheduleUtils::includesDate(schedule, item->getStartDate()))
            warn("Ngày bắt đầu không khớp lịch buổi đầu tiên.");
    }
    return warnings;
}

int ClassService::countInvalidClasses(bool includeConflicts) {
    const auto conflicts = includeConflicts ? blockingClassWarnings() : map<string, string>{};
    int invalid = 0;
    for (TutoringClass* item : classes_) {
        string error;
        if (conflicts.count(item->getClassID()) || !validate(*item, item, error)) {
            ++invalid;
        }
    }
    return invalid;
}

bool ClassService::validateExisting(TutoringClass& item, string& error) {
    return validate(item, classById(item.getClassID()), error);
}
