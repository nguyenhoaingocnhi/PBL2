#pragma once

#include "Student.h"
#include "Trash.h"
#include "Tutor.h"
#include "TutoringClass.h"
#include "Vector.h"

#include <map>
#include <optional>
#include <set>
#include <string>

using namespace std;

// Ba danh sách thuộc về nơi gọi. ClassService cập nhật chúng cùng lúc khi xếp lớp.
class ClassService {
public:
    enum class StudentState { Matched = 1, NeedsTutor, Locked, NoSchedule };

    ClassService(Vector<Student*>& students, Vector<Tutor*>& tutors, Vector<TutoringClass*>& classes);

    // Tính lại số học sinh của từng gia sư và các môn còn thiếu từ danh sách lớp đang mở.
    void synchronize();
    // Lưu mốc năm học và các lớp liên quan cùng lúc, kể cả khi hồ sơ đang khóa.
    bool advanceSchoolYear(int year, string& error);
    static bool isAssigned(TutoringClass& item);
    int studentCountForTutor(const string& tutorId) const;
    bool canReceiveStudents(Tutor& tutor);
    string tutorBlockReason(Tutor& tutor);
    StudentState studentState(Student& student);
    Vector<string> unmatchedSubjects(Student& student);
    Vector<string> studentFreeSlots(Student& student);
    Vector<string> tutorFreeSlots(Tutor& tutor);

    // Khi sửa lịch, bỏ qua giờ của chính lớp đang sửa.
    Vector<string> availableSlots(Student& student, Tutor& tutor, string excludingClassId = {});

    string nextStudentId();
    string nextTutorId();
    string nextClassId();
    bool create(TutoringClass candidate, string& error);
    bool update(string id, TutoringClass candidate, string& error);
    bool canChangeStartDate(TutoringClass& item);

    // Lớp và hợp đồng đổi trạng thái cùng nhau, giữ nguyên thỏa thuận đã lưu.
    bool lockClass(string id, string& error);
    bool unlockClass(string id, string& error);

    // Hỗ trợ dữ liệu hồ sơ được lưu trữ bởi phiên bản cũ.
    bool removeStudent(string id, string& error);
    bool removeTutor(string id, string& error);
    bool restoreStudent(string id, string& error);
    bool restoreTutor(string id, string& error);

    // Khóa hồ sơ chỉ dừng ghép mới, không thay đổi lớp hoặc hợp đồng đã lập.
    bool setStudentLocked(Student& student, bool locked, string& error);
    bool setTutorLocked(Tutor& tutor, bool locked, string& error);

    // Chỉ lưu hồ sơ mới nếu các lớp đang học vẫn hợp lệ.
    bool updateStudent(Student& student, Student proposed, string& error);
    bool updateTutor(Tutor& tutor, Tutor proposed, string& error);

    bool canDeleteStudent(string id);
    bool canDeleteTutor(string id);
    bool isAssignedTo(string studentId, string tutorId);
    bool hasAssignedSubject(string studentId, string subject);

    bool validateExisting(TutoringClass& item, string& error);
    int countBrokenReferences();
    set<string> brokenLockedClassIds(Vector<TutoringClass>& locked);
    // Cảnh báo đối chiếu thỏa thuận cũ không chặn việc sửa hồ sơ hoặc lên khối.
    map<string, string> classWarnings();
    map<string, string> blockingClassWarnings() const;
    bool hasBlockingConflicts() const;
    int countInvalidClasses(bool includeConflicts = true);
    int countDuplicateAssignments();

private:
    Vector<Student*>& students_;
    Vector<Tutor*>& tutors_;
    Vector<TutoringClass*>& classes_;

    Student* studentById(string id);
    Tutor* tutorById(string id);
    TutoringClass* classById(string id);

    // previous bằng nullptr khi tạo lớp. Hồ sơ cũ chỉ cần khi sửa học sinh hoặc gia sư.
    bool validate(TutoringClass& candidate, TutoringClass* previous, string& error,
                  Student* oldStudent = nullptr, Tutor* oldTutor = nullptr);
    bool checkOtherClasses(TutoringClass& candidate, TutoringClass* previous, Vector<string>& subjects,
                           string& error);

    bool validateProfileChanges(Student* oldStudent, Tutor* oldTutor, string& error);
    bool synchronizeAndSave(string& error, const Trash::Change* change = nullptr,
                            const optional<string>& contracts = nullopt);
    bool insertClassWithContract(TutoringClass& candidate, bool restoring, string& error);

    template <class T>
    bool archiveRecord(Vector<T*>& records, T* item, Trash::Kind kind, string id, string& error);
    template <class T>
    bool restoreProfile(Vector<T*>& records, Vector<T> deleted, Trash::Kind kind, string id, string& error);
};
