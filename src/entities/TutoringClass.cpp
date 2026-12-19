#include "TutoringClass.h"

#include "TextUtils.h"

#include <sstream>

using namespace std;

TutoringClass::TutoringClass(TutoringClassData data) : data_(data) {}

TutoringClass::TutoringClass(string classID, string studentID, string tutorID,
                             string subject, string schedule, string startDate,
                             string status, string ratePerHour, string createdAt,
                             string updatedAt, string grade,
                             string gradeException, string tutorConsent)
    : data_{classID, studentID, tutorID, subject, schedule, startDate, status, ratePerHour,
            createdAt, updatedAt, grade, gradeException, tutorConsent} {}

bool TutoringClass::validStatus(string status) {
    return status == OPEN;
}

string TutoringClass::toString() {
    using TextUtils::cleanField;

    ostringstream row;
    row << cleanField(data_.classID) << '|'
        << cleanField(data_.studentID) << '|'
        << cleanField(data_.tutorID) << '|'
        << cleanField(data_.subject) << '|'
        << cleanField(data_.schedule) << '|'
        << cleanField(data_.startDate) << '|'
        << cleanField(data_.status) << '|'
        << cleanField(data_.ratePerHour) << '|'
        << cleanField(data_.createdAt) << '|'
        << cleanField(data_.updatedAt) << '|'
        << data_.grade << '|' << data_.gradeException << '|' << data_.tutorConsent;
    if (data_.previousGrade) row << "|previousGrade=true";
    return row.str();
}

string TutoringClass::getClassID() {
    return data_.classID;
}

string TutoringClass::getStudentID() {
    return data_.studentID;
}

string TutoringClass::getTutorID() {
    return data_.tutorID;
}

string TutoringClass::getSubject() {
    return data_.subject;
}

string TutoringClass::getSchedule() {
    return data_.schedule;
}

string TutoringClass::getStartDate() {
    return data_.startDate;
}

string TutoringClass::getStatus() {
    return data_.status;
}

string TutoringClass::getRatePerHour() {
    return data_.ratePerHour;
}

string TutoringClass::getCreatedAt() {
    return data_.createdAt;
}

string TutoringClass::getUpdatedAt() {
    return data_.updatedAt;
}

string TutoringClass::getGrade() {
    return data_.grade;
}

string TutoringClass::getGradeException() {
    return data_.gradeException;
}

string TutoringClass::getTutorConsent() {
    return data_.tutorConsent;
}

bool TutoringClass::hasPreviousGrade() const {
    return data_.previousGrade;
}

void TutoringClass::setClassID(string value) {
    data_.classID = value;
}

void TutoringClass::setStudentID(string value) {
    data_.studentID = value;
}

void TutoringClass::setTutorID(string value) {
    data_.tutorID = value;
}

void TutoringClass::setSubject(string value) {
    data_.subject = value;
}

void TutoringClass::setSchedule(string value) {
    data_.schedule = value;
}

void TutoringClass::setStartDate(string value) {
    data_.startDate = value;
}

void TutoringClass::setStatus(string value) {
    data_.status = value;
}

void TutoringClass::setRatePerHour(string value) {
    data_.ratePerHour = value;
}

void TutoringClass::setCreatedAt(string value) {
    data_.createdAt = value;
}

void TutoringClass::setUpdatedAt(string value) {
    data_.updatedAt = value;
}

void TutoringClass::setGrade(string value) {
    data_.grade = value;
}

void TutoringClass::setGradeException(string value) {
    data_.gradeException = value;
}

void TutoringClass::setTutorConsent(string value) {
    data_.tutorConsent = value;
}

void TutoringClass::setPreviousGrade(bool value) {
    data_.previousGrade = value;
}
