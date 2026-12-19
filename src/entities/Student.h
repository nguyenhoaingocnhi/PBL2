#pragma once

#include "Person.h"
#include "Vector.h"

#include <string>

using namespace std;

struct StudentProfile {
    string grade;
    Vector<string> needSubjects;
    string availableSchedule;
    string learningLevel;
    string preferredTutorGender;
    string budgetPerHour;
    string notes;
    bool isMatched = false;
    Vector<string> enrolledClasses;
    string area;
    bool isLocked = false;
    int gradeYear = 0;  // Năm bắt đầu năm học của khối đã lưu, 0 nếu hồ sơ cũ chưa có mốc.
};

class Student : public Person {
public:
    Student() = default;
    Student(PersonInfo info, StudentProfile profile);
    Student(string personID, string fullName, string phone, string address, string gender,
            string dateOfBirth, string grade, Vector<string> needSubjects, string availableSchedule,
            string learningLevel, string preferredTutorGender, string budgetPerHour, string notes,
            bool isMatched, Vector<string> enrolledClasses = {});

    void displayInfo() override;
    string toString() override;

    string getGrade();
    int getGradeYear() const;
    Vector<string> getNeedSubjects();
    string getAvailableSchedule();
    string getLearningLevel();
    string getPreferredTutorGender();
    string getBudgetPerHour();
    string getNotes();
    bool getIsMatched();
    bool getIsLocked() const;
    Vector<string> getEnrolledClasses();
    string getArea();

    void setGrade(string value);
    void setGradeYear(int value);
    void setNeedSubjects(Vector<string> value);
    void setAvailableSchedule(string value);
    void setLearningLevel(string value);
    void setPreferredTutorGender(string value);
    void setBudgetPerHour(string value);
    void setNotes(string value);
    void setIsMatched(bool value);
    void setIsLocked(bool value);
    void setEnrolledClasses(Vector<string> value);
    void setArea(string value);

    void registerSubject(string subject);
    void registerMultipleSubjects(Vector<string> subjects);
    bool unregisterSubject(string subject);
    Vector<string> getRegisteredSubjects();

    void addEnrolledClass(string classID);

private:
    StudentProfile profile_;
};
