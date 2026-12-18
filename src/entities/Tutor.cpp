#include "Tutor.h"

#include "GradeUtils.h"
#include "TextUtils.h"

#include <algorithm>
#include <iostream>
#include <sstream>
#include <stdexcept>

using namespace std;

Tutor::Tutor(PersonInfo info, TutorProfile profile)
    : Person(info), profile_(profile) {
    setTeachingGrades(profile.teachingGrades);
}

Tutor::Tutor(string personID, string fullName, string phone,
             string address, string gender, string dateOfBirth,
             Vector<string> subjects, string degrees, int yearsOfExperience,
             string experienceDetails, string ratePerHour, string availability,
             bool isAvailable, int currentStudents, Vector<string> teachingClasses,
             Vector<string> teachingAreas, string achievements,
             Vector<string> teachingGrades)
    : Tutor({personID, fullName, phone, address, gender, dateOfBirth},
            {subjects, degrees, yearsOfExperience, experienceDetails, ratePerHour, availability,
             isAvailable, currentStudents, teachingClasses, teachingAreas, achievements, teachingGrades}) {}

void Tutor::displayInfo() {
    cout << "Tutor: " << getPersonID() << " - " << getFullName() << endl;
}

string Tutor::toString() {
    using TextUtils::cleanField;
    using TextUtils::joinList;

    ostringstream row;
    row << personalFields() << '|'
        << joinList(profile_.subjects) << '|'
        << cleanField(profile_.degrees) << '|'
        << profile_.yearsOfExperience << '|'
        << cleanField(profile_.experienceDetails) << '|'
        << cleanField(profile_.ratePerHour) << '|'
        << cleanField(profile_.availability) << '|'
        << joinList(profile_.teachingAreas) << '|'
        << (profile_.isAvailable ? "true" : "false") << '|'
        << profile_.currentStudents << "|grades=" << joinList(profile_.teachingGrades);
    return row.str();
}

Vector<string> Tutor::getSubjects() {
    return profile_.subjects;
}

string Tutor::getDegrees() {
    return profile_.degrees;
}

int Tutor::getYearsOfExperience() {
    return profile_.yearsOfExperience;
}

string Tutor::getExperienceDetails() {
    return profile_.experienceDetails;
}

string Tutor::getRatePerHour() {
    return profile_.ratePerHour;
}

string Tutor::getAvailability() {
    return profile_.availability;
}

bool Tutor::getIsAvailable() {
    return profile_.isAvailable;
}

int Tutor::getCurrentStudents() {
    return profile_.currentStudents;
}

Vector<string> Tutor::getTeachingClasses() {
    return profile_.teachingClasses;
}

Vector<string> Tutor::getTeachingAreas() {
    return profile_.teachingAreas;
}

string Tutor::getAchievements() {
    return profile_.achievements;
}

Vector<string> Tutor::getTeachingGrades() {
    return profile_.teachingGrades;
}

void Tutor::setSubjects(Vector<string> value) {
    profile_.subjects = value;
}

void Tutor::setDegrees(string value) {
    profile_.degrees = value;
}

void Tutor::setYearsOfExperience(int value) {
    profile_.yearsOfExperience = value;
}

void Tutor::setExperienceDetails(string value) {
    profile_.experienceDetails = value;
}

void Tutor::setRatePerHour(string value) {
    profile_.ratePerHour = value;
}

void Tutor::setAvailability(string value) {
    profile_.availability = value;
}

void Tutor::setIsAvailable(bool value) {
    profile_.isAvailable = value;
}

void Tutor::setCurrentStudents(int value) {
    profile_.currentStudents = value;
}

void Tutor::setTeachingClasses(Vector<string> value) {
    profile_.teachingClasses = value;
}

void Tutor::setTeachingAreas(Vector<string> value) {
    profile_.teachingAreas = value;
}

void Tutor::setAchievements(string value) {
    profile_.achievements = value;
}

void Tutor::setTeachingGrades(Vector<string> value) {
    if (!GradeUtils::validList(value)) {
        throw invalid_argument("Invalid teaching grade");
    }

    // Duyệt theo thứ tự khối để kết quả tăng dần và mỗi khối chỉ xuất hiện một lần.
    Vector<string> grades;
    for (int number = 1; number <= 12; ++number) {
        string grade = to_string(number);
        if (find(value.begin(), value.end(), grade) != value.end()) {
            grades.push_back(grade);
        }
    }
    profile_.teachingGrades = grades;
}

bool Tutor::teachesGrade(string grade) {
    auto& grades = profile_.teachingGrades;
    return find(grades.begin(), grades.end(), grade) != grades.end();
}

void Tutor::addTeachingClass(string classID) {
    profile_.teachingClasses.push_back(classID);
}
