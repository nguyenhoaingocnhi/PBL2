#pragma once

#include <string>

using namespace std;

struct TutoringClassData {
    string classID;
    string studentID;
    string tutorID;
    string subject;
    string schedule;
    string startDate;
    string status;
    string ratePerHour;
    string createdAt;
    string updatedAt;
    string grade;

    // Thỏa thuận của lớp cũ được giữ riêng khi học sinh lên khối.
    string gradeException;
    string tutorConsent;
    bool previousGrade = false;
};

class TutoringClass {
public:
    static constexpr char OPEN[] = "Đang mở";

    TutoringClass() = default;
    explicit TutoringClass(TutoringClassData data);
    TutoringClass(string classID, string studentID, string tutorID, string subject, string schedule,
                  string startDate, string status, string ratePerHour, string createdAt,
                  string updatedAt, string grade = "", string gradeException = "",
                  string tutorConsent = "");

    static bool validStatus(string status);
    string toString();

    string getClassID();
    string getStudentID();
    string getTutorID();
    string getSubject();
    string getSchedule();
    string getStartDate();
    string getStatus();
    string getRatePerHour();
    string getCreatedAt();
    string getUpdatedAt();
    string getGrade();
    string getGradeException();
    string getTutorConsent();
    bool hasPreviousGrade() const;

    void setClassID(string value);
    void setStudentID(string value);
    void setTutorID(string value);
    void setSubject(string value);
    void setSchedule(string value);
    void setStartDate(string value);
    void setStatus(string value);
    void setRatePerHour(string value);
    void setCreatedAt(string value);
    void setUpdatedAt(string value);
    void setGrade(string value);
    void setGradeException(string value);
    void setTutorConsent(string value);
    void setPreviousGrade(bool value);

private:
    TutoringClassData data_;
};
