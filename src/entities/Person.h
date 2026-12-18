#pragma once

#include <string>

using namespace std;

struct PersonInfo {
    string personID;
    string fullName;
    string phone;
    string address;
    string gender;
    string dateOfBirth;
};

class Person {
public:
    virtual ~Person() = default;

    virtual void displayInfo() = 0;
    virtual string toString() = 0;

    string getPersonID();
    string getFullName();
    string getPhone();
    string getAddress();
    string getGender();
    string getDateOfBirth();

    void setPersonID(string id);
    void setFullName(string name);
    void setPhone(string phone);
    void setAddress(string address);
    void setGender(string gender);
    void setDateOfBirth(string dateOfBirth);

protected:
    Person() = default;
    explicit Person(PersonInfo info);

    // Hai tệp học sinh và gia sư dùng chung sáu cột đầu.
    string personalFields();

private:
    PersonInfo info_;
};
