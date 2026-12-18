#include "Person.h"

#include "TextUtils.h"

#include <sstream>

using namespace std;

Person::Person(PersonInfo info) : info_(info) {}

string Person::personalFields() {
    using TextUtils::cleanField;

    ostringstream row;
    row << cleanField(info_.personID) << '|'
        << cleanField(info_.fullName) << '|'
        << cleanField(info_.phone) << '|'
        << cleanField(info_.address) << '|'
        << cleanField(info_.gender) << '|'
        << cleanField(info_.dateOfBirth);
    return row.str();
}

string Person::getPersonID() {
    return info_.personID;
}

string Person::getFullName() {
    return info_.fullName;
}

string Person::getPhone() {
    return info_.phone;
}

string Person::getAddress() {
    return info_.address;
}

string Person::getGender() {
    return info_.gender;
}

string Person::getDateOfBirth() {
    return info_.dateOfBirth;
}

void Person::setPersonID(string id) {
    info_.personID = id;
}

void Person::setFullName(string name) {
    info_.fullName = name;
}

void Person::setPhone(string phone) {
    info_.phone = phone;
}

void Person::setAddress(string address) {
    info_.address = address;
}

void Person::setGender(string gender) {
    info_.gender = gender;
}

void Person::setDateOfBirth(string dateOfBirth) {
    info_.dateOfBirth = dateOfBirth;
}
