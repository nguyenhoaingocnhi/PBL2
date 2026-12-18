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

#include <set>
#include <string>
#include <utility>

using namespace std;

namespace {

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

bool ClassService::canReceiveStudents(Tutor& tutor) {
    return tutorBlockReason(tutor).empty();
}

string ClassService::tutorBlockReason(Tutor& tutor) {
    string reason = MatchingService::tutorProfileBlockReason(tutor);
    if (!reason.empty()) {
        return reason;
    }

    auto availability = ScheduleUtils::parseSlots(tutor.getAvailability());
    if (availability.empty()) {
        return "Cần chọn ngày và giờ rảnh.";
    }

    if (ScheduleUtils::freeSlots(availability, bookedSlots(classes_, {}, tutor.getPersonID(), {}))
            .empty()) {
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

Vector<string> ClassService::unmatchedSubjects(Student& student) {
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
        if (!student) {
            continue;
        }
        if (item->getGrade().empty()) {
            item->setGrade(student->getGrade());
        }
        if (!isAssigned(*item)) {
            continue;
        }
        Tutor* tutor = tutorById(item->getTutorID());
        if (!tutor) {
            continue;
        }

        student->addEnrolledClass(item->getClassID());
        tutor->addTeachingClass(item->getClassID());
        auto assignment = make_pair(item->getTutorID(), item->getStudentID());
        if (counted.count(assignment) == 0) {
            counted.insert(assignment);
            tutor->setCurrentStudents(tutor->getCurrentStudents() + 1);
        }
    }

    for (Student* student : students_) {
        bool hasClasses = !student->getEnrolledClasses().empty();
        bool hasSubjects = !student->getNeedSubjects().empty();
        student->setIsMatched(hasClasses && hasSubjects && unmatchedSubjects(*student).empty());
    }
}

namespace {

constexpr char kTutorUnavailable[] = "Gia sư không còn đủ điều kiện nhận lớp. Hãy tìm lại gia sư.";

bool sameAssignment(TutoringClass& candidate, TutoringClass& previous) {
    return candidate.getClassID() == previous.getClassID() &&
           candidate.getStudentID() == previous.getStudentID() &&
           candidate.getTutorID() == previous.getTutorID() &&
           candidate.getSubject() == previous.getSubject() &&
           candidate.getGrade() == previous.getGrade() &&
           candidate.getRatePerHour() == previous.getRatePerHour();
}

bool hasPreviousAgreement(TutoringClass* previous) {
    return previous &&
           (previous->getGradeException() == "legacy" || previous->getTutorConsent() == "confirmed");
}

bool validateClassDetails(TutoringClass& candidate, TutoringClass* previous, bool scheduleChanged,
                          string& error) {
    if (!previous && candidate.getStatus() != TutoringClass::OPEN) {
        error = "Chỉ có thể tạo lớp từ kết quả ghép gia sư phù hợp.";
        return false;
    }
    if (previous && previous->getStatus() == TutoringClass::COMPLETED &&
        candidate.getStatus() != TutoringClass::COMPLETED) {
        error = "Lớp đã hoàn thành không thể kích hoạt lại.";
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
    if (candidate.getStatus() == TutoringClass::COMPLETED && start > Validator::localToday()) {
        error = "Chưa đến ngày bắt đầu nên không thể hoàn thành lớp.";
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
    return true;
}

bool validateSubjects(TutoringClass& candidate, Student& student, Tutor& tutor, Vector<string>& subjects,
                      string& error) {
    string grade = candidate.getGrade();
    string titleGrade = GradeUtils::fromTitle(candidate.getSubject());
    if (!GradeUtils::valid(student.getGrade()) || grade != student.getGrade() ||
        (!titleGrade.empty() && titleGrade != grade)) {
        error = "Khối của lớp phải trùng với khối học sinh.";
        return false;
    }
    if (subjects.empty() || !SubjectUtils::containsAll(student.getNeedSubjects(), subjects)) {
        error = "Môn của lớp chưa có trong danh sách môn học sinh đăng ký.";
        return false;
    }
    if (!SubjectUtils::containsAll(tutor.getSubjects(), subjects)) {
        error = "Gia sư phải dạy được tất cả môn được ghi trong lớp.";
        return false;
    }
    return true;
}

bool fitsSchedule(string schedule, Student& student, Tutor& tutor, bool scheduleChanged) {
    auto common = ScheduleUtils::commonSlots(student.getAvailableSchedule(), tutor.getAvailability());
    if (!ScheduleUtils::isSubset(schedule, common)) {
        return false;
    }

    // Nếu một bên đã đăng ký giờ cụ thể, lịch mới phải ghi rõ giờ của ngày đó.
    if (scheduleChanged) {
        for (auto& lesson : ScheduleUtils::parseSlots(schedule)) {
            for (auto& slot : common) {
                if (lesson.day == slot.day && slot.hasTime && !lesson.hasTime) {
                    return false;
                }
            }
        }
    }
    return true;
}

bool sharesSubject(TutoringClass& other, Vector<string>& subjects) {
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
    bool sameSchedule = previous && candidate.getSchedule() == previous->getSchedule();
    bool approved = hasPreviousAgreement(previous);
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
        if (sameStudent && sameTutor) {
            error = "Học sinh đã có lớp đang hiệu lực với gia sư này.";
            return false;
        }
        if (sameStudent && sharesSubject(*other, subjects)) {
            error = "Môn này đã được ghép ở một lớp khác.";
            return false;
        }
        if (sameTutor) {
            assignedStudents.insert(other->getStudentID());
        }

        if (sameSchedule && (approved || other->getTutorConsent() == "confirmed")) {
            continue;
        }
        if (ScheduleUtils::intersects(candidate.getSchedule(), other->getSchedule())) {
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
        error = "Không thể đổi mã lớp, học sinh, gia sư, khối, môn hoặc học phí sau khi ghép.";
        return false;
    }

    Student* student = studentById(candidate.getStudentID());
    if (!student) {
        error = "Học sinh không tồn tại.";
        return false;
    }
    if (!TutoringClass::validStatus(candidate.getStatus())) {
        error = "Trạng thái lớp không hợp lệ.";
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
    // Lớp đã học xong giữ lịch cũ dù hồ sơ hiện tại của hai bên có thay đổi.
    if (candidate.getStatus() == TutoringClass::COMPLETED && !scheduleChanged) {
        return true;
    }

    auto subjects = SubjectUtils::parseClassSubjects(candidate.getSubject());
    if (!validateSubjects(candidate, *student, *tutor, subjects, error)) {
        return false;
    }
    if (!previous && candidate.getRatePerHour() != tutor->getRatePerHour()) {
        error = "Học phí lớp phải đúng với học phí của gia sư.";
        return false;
    }

    // Thỏa thuận đã lưu chỉ áp dụng cho điều kiện cũ. Phần hồ sơ thay đổi phải kiểm tra lại.
    bool approved = hasPreviousAgreement(previous);
    bool gradeApproved = approved || (previous && previous->getGradeException() == "confirmed");
    bool usedToTeachGrade = oldTutor && oldTutor->teachesGrade(candidate.getGrade());
    if (!tutor->teachesGrade(candidate.getGrade()) && (!gradeApproved || usedToTeachGrade)) {
        error = "Gia sư không đăng ký dạy khối " + candidate.getGrade() + ".";
        return false;
    }

    long long budget = TextUtils::toLongLong(student->getBudgetPerHour(), -1);
    long long fee = TextUtils::toLongLong(candidate.getRatePerHour(), -1);
    bool sameBudget = !oldStudent || oldStudent->getBudgetPerHour() == student->getBudgetPerHour();
    bool invalidBudget = budget < 0 || (budget > 0 && fee > budget);
    if (invalidBudget && !(approved && sameBudget)) {
        error = "Học phí của lớp vượt ngân sách học sinh.";
        return false;
    }

    bool sameHours =
        !scheduleChanged &&
        (!oldStudent || oldStudent->getAvailableSchedule() == student->getAvailableSchedule()) &&
        (!oldTutor || oldTutor->getAvailability() == tutor->getAvailability());
    if (!candidate.getSchedule().empty() && !(approved && sameHours) &&
        !fitsSchedule(candidate.getSchedule(), *student, *tutor, scheduleChanged)) {
        error = "Lịch lớp phải nằm trong giờ rảnh chung của học sinh và gia sư.";
        return false;
    }

    if (!checkOtherClasses(candidate, previous, subjects, error)) {
        return false;
    }
    if (!previous && !MatchingService::meetsRequirementsForSubjects(*student, *tutor, subjects)) {
        error = kTutorUnavailable;
        return false;
    }
    return true;
}

bool ClassService::synchronizeAndSave(string& error) {
    synchronize();
    if (!FileManager::saveAll(students_, tutors_, classes_)) {
        error = "Không thể lưu đồng bộ dữ liệu. Các thay đổi đã được hoàn tác.";
        return false;
    }
    return true;
}

string ClassService::nextClassId() {
    auto ids = FileManager::legacyRequestIds();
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
    for (auto& reserved : FileManager::legacyRequestIds()) {
        if (id == reserved) {
            error = "Mã lớp đã được dùng trong dữ liệu lưu trữ.";
            return false;
        }
    }

    auto* item = new TutoringClass(candidate);
    classes_.push_back(item);
    if (!synchronizeAndSave(error)) {
        classes_.pop_back();
        delete item;
        synchronize();
        return false;
    }
    return true;
}

bool ClassService::update(string id, TutoringClass candidate, string& error) {
    TutoringClass* current = classById(id);
    if (!current) {
        error = "Không tìm thấy lớp học.";
        return false;
    }
    if (current->getStatus() == TutoringClass::COMPLETED) {
        error = "Lớp đã hoàn thành chỉ có thể xem.";
        return false;
    }
    if (candidate.getGradeException() != current->getGradeException() ||
        candidate.getTutorConsent() != current->getTutorConsent() ||
        candidate.getCreatedAt() != current->getCreatedAt()) {
        error = "Không được sửa thông tin lịch sử của lớp.";
        return false;
    }
    if (!validate(candidate, current, error)) {
        return false;
    }
    bool dateChanged = current->getStartDate() != candidate.getStartDate();
    if (dateChanged && ContractService::hasSavedReference("CLASS", id)) {
        error = "Lớp đã có hợp đồng, không thể thay đổi ngày bắt đầu.";
        return false;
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

bool ClassService::remove(string id, string& error) {
    if (ContractService::hasSavedReference("CLASS", id)) {
        error = "Lớp đã có hợp đồng (kể cả đã hủy). Hãy xử lý hợp đồng trước khi xóa lớp.";
        return false;
    }
    for (size_t i = 0; i < classes_.size(); ++i) {
        if (classes_[i]->getClassID() != id) {
            continue;
        }

        // Giữ lại thứ tự lớp để khôi phục nếu không ghi được tệp.
        TutoringClass* item = classes_[i];
        Vector<TutoringClass*> originalOrder = classes_;
        classes_.erase(i);
        if (!synchronizeAndSave(error)) {
            classes_ = originalOrder;
            synchronize();
            return false;
        }
        delete item;
        return true;
    }
    error = "Không tìm thấy lớp học.";
    return false;
}

bool ClassService::saveProfileChanges(Student* oldStudent, Tutor* oldTutor, string& error) {
    for (TutoringClass* item : classes_) {
        bool affectsStudent = oldStudent && item->getStudentID() == oldStudent->getPersonID() &&
                              item->getStatus() != TutoringClass::COMPLETED;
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
    return synchronizeAndSave(error);
}

bool ClassService::updateStudent(Student& student, Student proposed, string& error) {
    if (student.getPersonID() != proposed.getPersonID()) {
        error = "Không được đổi mã học sinh sau khi tạo.";
        return false;
    }
    if (!GradeUtils::valid(proposed.getGrade()) || proposed.getNeedSubjects().empty() ||
        !ScheduleUtils::valid(proposed.getAvailableSchedule()) ||
        !Validator::isValidDate(proposed.getDateOfBirth()) ||
        !Validator::isValidPhone(proposed.getPhone()) ||
        !Validator::isNonNegativeNumber(proposed.getBudgetPerHour())) {
        error = "Hồ sơ học sinh chứa môn, lịch, ngày sinh, số điện thoại hoặc ngân sách không hợp lệ.";
        return false;
    }

    Student original = student;
    student = proposed;
    if (!saveProfileChanges(&original, nullptr, error)) {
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
    if (!GradeUtils::validList(proposed.getTeachingGrades()) || proposed.getSubjects().empty() ||
        !ScheduleUtils::valid(proposed.getAvailability()) ||
        !Validator::isValidDate(proposed.getDateOfBirth()) ||
        !Validator::isValidPhone(proposed.getPhone()) ||
        !Validator::isNonNegativeNumber(proposed.getRatePerHour()) ||
        proposed.getYearsOfExperience() < 0) {
        error = "Hồ sơ gia sư chứa môn, lịch, ngày sinh, số điện thoại hoặc học phí không hợp lệ.";
        return false;
    }

    Tutor original = tutor;
    tutor = proposed;
    if (!saveProfileChanges(nullptr, &original, error)) {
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

int ClassService::countBrokenReferences() {
    int invalid = 0;
    for (TutoringClass* item : classes_) {
        if (!studentById(item->getStudentID()) || !tutorById(item->getTutorID())) {
            ++invalid;
        }
    }
    return invalid;
}

int ClassService::countInvalidClasses() {
    int invalid = 0;
    for (TutoringClass* item : classes_) {
        string error;
        if (!validate(*item, item, error)) {
            ++invalid;
        }
    }
    return invalid;
}

bool ClassService::validateExisting(TutoringClass& item, string& error) {
    return validate(item, classById(item.getClassID()), error);
}
