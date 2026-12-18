#pragma once

#include "Student.h"
#include "Tutor.h"
#include "TutoringClass.h"
#include "Vector.h"

#include <string>

using namespace std;

// Ba danh sách thuộc về nơi gọi. ClassService cập nhật chúng cùng lúc khi xếp lớp.
class ClassService {
public:
    ClassService(Vector<Student*>& students, Vector<Tutor*>& tutors, Vector<TutoringClass*>& classes);

    // Tính lại số học sinh của từng gia sư và các môn còn thiếu từ danh sách lớp đang mở.
    void synchronize();
    static bool isAssigned(TutoringClass& item);
    bool canReceiveStudents(Tutor& tutor);
    string tutorBlockReason(Tutor& tutor);
    Vector<string> unmatchedSubjects(Student& student);

    // Khi sửa lịch, bỏ qua giờ của chính lớp đang sửa.
    Vector<string> availableSlots(Student& student, Tutor& tutor, string excludingClassId = {});

    string nextClassId();
    bool create(TutoringClass candidate, string& error);
    bool update(string id, TutoringClass candidate, string& error);
    bool remove(string id, string& error);

    // Chỉ lưu hồ sơ mới nếu các lớp đang học vẫn hợp lệ.
    bool updateStudent(Student& student, Student proposed, string& error);
    bool updateTutor(Tutor& tutor, Tutor proposed, string& error);

    bool canDeleteStudent(string id);
    bool canDeleteTutor(string id);
    bool isAssignedTo(string studentId, string tutorId);
    bool hasAssignedSubject(string studentId, string subject);

    bool validateExisting(TutoringClass& item, string& error);
    int countBrokenReferences();
    int countInvalidClasses();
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

    bool saveProfileChanges(Student* oldStudent, Tutor* oldTutor, string& error);
    bool synchronizeAndSave(string& error);
};
