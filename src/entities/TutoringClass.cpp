#include "TutoringClass.h"

using namespace std;

TutoringClass::TutoringClass() = default;

TutoringClass::TutoringClass(string classID,
                             string studentID,
                             string tutorID,
                             string subject,
                             string schedule,
                             string startDate,
                             string status,
                             string ratePerHour,
                             string createdAt,
                             string updatedAt, string grade, string gradeException,
                             string tutorConsent)
    : data_{classID, studentID, tutorID, subject, schedule, startDate,
            status, ratePerHour, createdAt, updatedAt, grade, gradeException,
            tutorConsent} {}

string TutoringClass::getClassID() const {
    return data_.classID;
}

string TutoringClass::getStudentID() const {
    return data_.studentID;
}

string TutoringClass::getTutorID() const {
    return data_.tutorID;
}

string TutoringClass::getSubject() const {
    return data_.subject;
}

string TutoringClass::getSchedule() const {
    return data_.schedule;
}

string TutoringClass::getStartDate() const {
    return data_.startDate;
}

string TutoringClass::getStatus() const {
    return data_.status;
}

string TutoringClass::getRatePerHour() const {
    return data_.ratePerHour;
}

string TutoringClass::getCreatedAt() const {
    return data_.createdAt;
}

string TutoringClass::getUpdatedAt() const {
    return data_.updatedAt;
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

string TutoringClass::getGrade() const { return data_.grade; }
string TutoringClass::getGradeException() const { return data_.gradeException; }
string TutoringClass::getTutorConsent() const { return data_.tutorConsent; }
void TutoringClass::setGrade(string value) { data_.grade = value; }
void TutoringClass::setGradeException(string value) { data_.gradeException = value; }
void TutoringClass::setTutorConsent(string value) { data_.tutorConsent = value; }
