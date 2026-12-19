#include "Student.h"

#include "AreaUtils.h"
#include "SubjectUtils.h"
#include "TextUtils.h"

#include <iostream>
#include <sstream>

using namespace std;

Student::Student(PersonInfo info, StudentProfile profile)
    : Person(info), profile_(profile) {
    setArea(profile.area);
}

Student::Student(string personID, string fullName, string phone,
                 string address, string gender, string dateOfBirth,
                 string grade, Vector<string> needSubjects,
                 string availableSchedule, string learningLevel,
                 string preferredTutorGender, string budgetPerHour,
                 string notes, bool isMatched, Vector<string> enrolledClasses)
    : Student({personID, fullName, phone, address, gender, dateOfBirth},
              {grade, needSubjects, availableSchedule, learningLevel, preferredTutorGender,
               budgetPerHour, notes, isMatched, enrolledClasses, {}}) {}

void Student::displayInfo() {
    cout << "Student: " << getPersonID() << " - " << getFullName() << endl;
}

string Student::toString() {
    using TextUtils::cleanField;

    // Danh sách lớp được tính từ class.txt khi đồng bộ hồ sơ.
    ostringstream row;
    row << personalFields() << '|'
        << cleanField(profile_.grade) << '|'
        << TextUtils::joinList(profile_.needSubjects) << '|'
        << cleanField(profile_.availableSchedule) << '|'
        << cleanField(profile_.learningLevel) << '|'
        << cleanField(profile_.preferredTutorGender) << '|'
        << cleanField(profile_.budgetPerHour) << '|'
        << cleanField(profile_.notes) << '|'
        << (profile_.isMatched ? "true" : "false")
        << "|area=" << cleanField(profile_.area);
    if (profile_.isLocked) row << "|locked=true";
    if (profile_.gradeYear != 0) row << "|gradeYear=" << profile_.gradeYear;
    return row.str();
}

string Student::getGrade() {
    return profile_.grade;
}

int Student::getGradeYear() const {
    return profile_.gradeYear;
}

Vector<string> Student::getNeedSubjects() {
    return profile_.needSubjects;
}

string Student::getAvailableSchedule() {
    return profile_.availableSchedule;
}

string Student::getLearningLevel() {
    return profile_.learningLevel;
}

string Student::getPreferredTutorGender() {
    return profile_.preferredTutorGender;
}

string Student::getBudgetPerHour() {
    return profile_.budgetPerHour;
}

string Student::getNotes() {
    return profile_.notes;
}

bool Student::getIsLocked() const {
    return profile_.isLocked;
}

void Student::setIsLocked(bool value) {
    profile_.isLocked = value;
}

bool Student::getIsMatched() {
    return profile_.isMatched;
}

Vector<string> Student::getEnrolledClasses() {
    return profile_.enrolledClasses;
}

string Student::getArea() {
    return profile_.area;
}

void Student::setGrade(string value) {
    profile_.grade = value;
}

void Student::setGradeYear(int value) {
    profile_.gradeYear = value;
}

void Student::setNeedSubjects(Vector<string> value) {
    profile_.needSubjects.clear();
    registerMultipleSubjects(value);
}

void Student::setAvailableSchedule(string value) {
    profile_.availableSchedule = value;
}

void Student::setLearningLevel(string value) {
    profile_.learningLevel = value;
}

void Student::setPreferredTutorGender(string value) {
    profile_.preferredTutorGender = value;
}

void Student::setBudgetPerHour(string value) {
    profile_.budgetPerHour = value;
}

void Student::setNotes(string value) {
    profile_.notes = value;
}

void Student::setIsMatched(bool value) {
    profile_.isMatched = value;
}

void Student::setEnrolledClasses(Vector<string> value) {
    profile_.enrolledClasses = value;
}

void Student::setArea(string value) {
    profile_.area = AreaUtils::canonical(value);
}

void Student::registerSubject(string subject) {
    string name = TextUtils::trim(subject);

    // "Lý" và "Vật lý" là một môn. Giữ cách viết đầu tiên để hiển thị.
    if (SubjectUtils::canonical(name).empty() || SubjectUtils::contains(profile_.needSubjects, name)) {
        return;
    }
    profile_.needSubjects.push_back(name);
}

void Student::registerMultipleSubjects(Vector<string> subjects) {
    for (auto& subject : subjects) {
        registerSubject(subject);
    }
}

bool Student::unregisterSubject(string subject) {
    string key = SubjectUtils::canonical(subject);
    for (size_t i = 0; i < profile_.needSubjects.size(); ++i) {
        if (SubjectUtils::canonical(profile_.needSubjects[i]) == key) {
            profile_.needSubjects.erase(i);
            return true;
        }
    }
    return false;
}

Vector<string> Student::getRegisteredSubjects() {
    return getNeedSubjects();
}

void Student::addEnrolledClass(string classID) {
    profile_.enrolledClasses.push_back(classID);
}
