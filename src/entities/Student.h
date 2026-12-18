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
    Vector<string> getNeedSubjects();
    string getAvailableSchedule();
    string getLearningLevel();
    string getPreferredTutorGender();
    string getBudgetPerHour();
    string getNotes();
    bool getIsMatched();
    Vector<string> getEnrolledClasses();
    string getArea();

    void setGrade(string value);
    void setNeedSubjects(Vector<string> value);
    void setAvailableSchedule(string value);
    void setLearningLevel(string value);
    void setPreferredTutorGender(string value);
    void setBudgetPerHour(string value);
    void setNotes(string value);
    void setIsMatched(bool value);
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
