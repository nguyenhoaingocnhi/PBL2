#include "MatchingService.h"

#include "Algorithms.h"
#include "AreaUtils.h"
#include "ClassService.h"
#include "GradeUtils.h"
#include "ScheduleUtils.h"
#include "SubjectUtils.h"
#include "TextUtils.h"
#include "Validator.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <map>
#include <sstream>

using namespace std;

namespace {

double roundScore(double score) {
    return round(score * 10.0) / 10.0;
}

Vector<string> selectedSubjects(Student& student, Vector<string>& requested) {
    if (student.getIsLocked()) return {};
    Vector<string> selected;
    auto needs = student.getNeedSubjects();
    for (auto& name : requested) {
        string subject = TextUtils::trim(name);
        if (!SubjectUtils::contains(needs, subject)) {
            return {};
        }

        // Giữ cách viết đầu tiên khi cùng một môn có nhiều tên, ví dụ "Lý" và "Vật lý".
        if (!SubjectUtils::contains(selected, subject)) {
            selected.push_back(subject);
        }
    }
    return selected;
}

// Danh sách gia sư và chức năng tìm kiếm dùng chung các điều kiện này.
struct TutorCriteria {
    bool paused;
    int studentCount;
    bool full;
    bool missingSubjects;
    bool invalidGrades;
    long long rate = -1;

    TutorCriteria(Tutor& tutor, ClassService* bookings) {
        paused = !tutor.getIsAvailable();
        // Số ghi trong hồ sơ có thể chưa đồng bộ sau khi nạp. Dùng cùng sĩ số để lọc và tính điểm.
        studentCount = bookings ? bookings->studentCountForTutor(tutor.getPersonID()) : tutor.getCurrentStudents();
        full = studentCount >= MatchingService::kMaxStudentsPerTutor;

        auto subjects = tutor.getSubjects();
        missingSubjects = subjects.empty();
        for (auto& subject : subjects) {
            if (SubjectUtils::canonical(subject).empty()) {
                missingSubjects = true;
                break;
            }
        }

        auto grades = tutor.getTeachingGrades();
        invalidGrades = grades.empty() || !GradeUtils::validList(grades);
        if (!missingSubjects && !invalidGrades) {
            invalidGrades = none_of(grades.begin(), grades.end(), [&](const string& grade) {
                const int level = TextUtils::toInt(grade);
                return any_of(subjects.begin(), subjects.end(), [level](const string& subject) {
                    return SubjectUtils::fitsGrade(subject, level);
                });
            });
        }

        string price = tutor.getRatePerHour();
        if (Validator::isNonNegativeNumber(price)) {
            rate = TextUtils::toLongLong(price, -1);
        }
    }
};

bool meetsCriteria(Student& student, Tutor& tutor, const TutorCriteria& profile,
                   Vector<string>& subjects, Vector<string>& available, MatchAnalysis* analysis = nullptr) {
    bool missingSubject =
        profile.missingSubjects || !SubjectUtils::containsAll(tutor.getSubjects(), subjects);
    bool wrongGrade = profile.invalidGrades || !tutor.teachesGrade(student.getGrade()) ||
                      !SubjectUtils::allFitGrade(subjects, student.getGrade());

    // Ngân sách bằng 0 nghĩa là học sinh chưa đặt giới hạn học phí.
    long long budget = TextUtils::toLongLong(student.getBudgetPerHour(), -1);
    bool overBudget = budget > 0 && profile.rate > budget;
    bool invalidPrice = profile.rate <= 0 || budget < 0 || overBudget;

    if (analysis) {
        if (missingSubject) ++analysis->rejectedBySubject;
        if (wrongGrade) ++analysis->rejectedByGrade;
        if (profile.paused) ++analysis->rejectedByAvailability;
        if (profile.full) ++analysis->rejectedByCapacity;
        if (invalidPrice) ++analysis->rejectedByPrice;
        if (available.empty()) ++analysis->rejectedBySchedule;
    }

    return !subjects.empty() && !missingSubject && !wrongGrade && !profile.paused && !profile.full &&
           !invalidPrice && !available.empty();
}

Vector<string> commonHours(Student& student, Tutor& tutor) {
    auto common = ScheduleUtils::commonSlots(student.getAvailableSchedule(), tutor.getAvailability());
    return ScheduleUtils::freeSlots(common, {});
}

struct LocationMatch {
    string nearest;
    double km = -1.0;

    double score() {
        // Cùng khu vực được 10 điểm, cách 10 km được 5 điểm.
        if (km < 0) return 5.0;
        return roundScore(10.0 / (1.0 + km / 10.0));
    }

    string description(string studentArea) {
        if (km < 0) return "Thiếu thông tin khu vực, tạm tính 5/10 điểm";
        if (km == 0) return "Cùng khu vực " + nearest;

        ostringstream message;
        message << studentArea << " – " << nearest << " cách nhau khoảng " << fixed << setprecision(1)
                << km << " km đường chim bay";
        return message.str();
    }
};

LocationMatch nearestArea(string studentArea, Vector<string>& tutorAreas) {
    LocationMatch best;
    for (auto& area : tutorAreas) {
        double km = AreaUtils::distanceKm(studentArea, area);
        if (km >= 0 && (best.km < 0 || km < best.km)) {
            best.nearest = AreaUtils::canonical(area);
            best.km = km;
        }
    }
    return best;
}

string formatMoney(long long amount) {
    string digits = to_string(amount);
    for (size_t end = digits.size(); end > 3; end -= 3) {
        digits.insert(end - 3, ".");
    }
    return digits;
}

string formatSchedule(Vector<string>& available) {
    string schedule;
    for (auto& slot : available) {
        if (!schedule.empty()) schedule += ",";
        schedule += slot;
    }
    return schedule;
}

double genderAdjustment(Student& student, Tutor& tutor) {
    string preference = TextUtils::normalize(student.getPreferredTutorGender());
    string gender = TextUtils::normalize(tutor.getGender());
    if (gender.empty() || (preference != "nam" && preference != "nu")) {
        return 0.0;
    }
    return preference == gender ? 3.0 : -8.0;
}

MatchResult createMatchResult(Student& student, Tutor& tutor, Vector<string>& neededSubjects,
                              Vector<string>& available, int studentCount) {
    long long rate = TextUtils::toLongLong(tutor.getRatePerHour());
    long long budget = TextUtils::toLongLong(student.getBudgetPerHour());
    auto tutorAreas = tutor.getTeachingAreas();
    LocationMatch location = nearestArea(student.getArea(), tutorAreas);
    double genderScore = genderAdjustment(student, tutor);

    MatchResult result;
    result.tutor = &tutor;
    result.freeSchedule = formatSchedule(available);
    result.subjectCoverage = 1.0; // Đã kiểm tra đủ môn trước khi chấm điểm.
    result.experienceScore = MatchingService::calculateExperienceScore(tutor.getYearsOfExperience());
    result.locationScore = location.score();
    result.priceScore = MatchingService::calculatePriceScore(rate, budget);
    result.scheduleScore =
        MatchingService::calculateScheduleScore(student.getAvailableSchedule(), result.freeSchedule);

    // Trừ một điểm cho mỗi học sinh mà gia sư đang dạy.
    double baseScore =
        result.experienceScore + result.locationScore + result.priceScore + result.scheduleScore;
    result.adjustment = genderScore - studentCount;
    result.totalScore = roundScore(clamp(baseScore + result.adjustment, 0.0, 100.0));

    auto& reasons = result.reasons;
    reasons.push_back("Dạy đúng khối " + student.getGrade());
    if (neededSubjects.size() == 1) {
        reasons.push_back("Đáp ứng môn đang tìm: " + neededSubjects[0]);
    } else {
        reasons.push_back("Dạy đủ " + to_string(neededSubjects.size()) + " môn đã chọn");
    }
    reasons.push_back(location.description(student.getArea()));
    reasons.push_back("Giờ rảnh chung: " + result.freeSchedule);
    if (budget > 0) {
        reasons.push_back("Học phí " + formatMoney(rate) + "đ/giờ trong ngân sách " +
                          formatMoney(budget) + "đ/giờ");
    }
    reasons.push_back("Kinh nghiệm " + to_string(tutor.getYearsOfExperience()) + " năm");
    if (genderScore < 0) {
        reasons.push_back("Không đúng giới tính gia sư học sinh mong muốn");
    }
    return result;
}

// Điểm cao hơn đứng trước. Khi bằng điểm, ưu tiên học phí thấp rồi đến mã gia sư.
bool ranksHigher(MatchResult& left, MatchResult& right) {
    if (left.totalScore != right.totalScore) {
        return left.totalScore > right.totalScore;
    }

    long long leftRate = TextUtils::toLongLong(left.tutor->getRatePerHour());
    long long rightRate = TextUtils::toLongLong(right.tutor->getRatePerHour());
    if (leftRate != rightRate) {
        return leftRate < rightRate;
    }
    return left.tutor->getPersonID() < right.tutor->getPersonID();
}

} // namespace

string MatchingService::tutorProfileBlockReason(Tutor& tutor, ClassService* bookings) {
    TutorCriteria profile(tutor, bookings);
    if (profile.paused) return "Gia sư đã bị khóa nhận lớp mới.";
    if (profile.full) return "Đã nhận đủ " + to_string(kMaxStudentsPerTutor) + " học sinh.";
    if (profile.missingSubjects) return "Cần chọn môn dạy.";
    if (profile.invalidGrades) return "Cần chọn khối phù hợp với môn dạy.";
    if (profile.rate <= 0) return "Cần chọn học phí lớn hơn 0.";
    return {};
}

MatchAnalysis MatchingService::analyzeForSubjects(Student& student, Vector<Tutor*>& tutors,
                                                  Vector<string> requestedSubjects,
                                                  ClassService* bookings) {
    MatchAnalysis analysis;
    auto needed = selectedSubjects(student, requestedSubjects);
    if (needed.empty()) return analysis;
    if (bookings && !SubjectUtils::containsAll(bookings->unmatchedSubjects(student), needed)) {
        return analysis;
    }

    for (Tutor* tutor : tutors) {
        if (!tutor) continue;

        auto available =
            bookings ? bookings->availableSlots(student, *tutor) : commonHours(student, *tutor);
        const TutorCriteria profile(*tutor, bookings);
        if (!meetsCriteria(student, *tutor, profile, needed, available, &analysis)) {
            continue;
        }
        if (bookings && bookings->isAssignedTo(student.getPersonID(), tutor->getPersonID())) {
            ++analysis.rejectedByAssignment;
            continue;
        }
        analysis.eligibleCandidates.push_back(createMatchResult(student, *tutor, needed, available,
                                                                profile.studentCount));
    }

    mergeSort(analysis.eligibleCandidates, ranksHigher);
    return analysis;
}

MatchAnalysis MatchingService::analyzeForSubject(Student& student, Vector<Tutor*>& tutors,
                                                 string requestedSubject) {
    return analyzeForSubjects(student, tutors, {requestedSubject});
}

Vector<MatchResult> MatchingService::matchForSubject(Student& student, Vector<Tutor*>& tutors,
                                                     string requestedSubject) {
    return analyzeForSubject(student, tutors, requestedSubject).eligibleCandidates;
}

bool MatchingService::meetsRequirementsForSubjects(Student& student, Tutor& tutor,
                                                   Vector<string> requestedSubjects, ClassService* bookings) {
    auto needed = selectedSubjects(student, requestedSubjects);
    if (needed.empty()) return false;
    if (bookings && (bookings->isAssignedTo(student.getPersonID(), tutor.getPersonID()) ||
                     !SubjectUtils::containsAll(bookings->unmatchedSubjects(student), needed))) return false;
    auto available = bookings ? bookings->availableSlots(student, tutor) : commonHours(student, tutor);
    return meetsCriteria(student, tutor, TutorCriteria(tutor, bookings), needed, available);
}

bool MatchingService::meetsRequirementsForSubject(Student& student, Tutor& tutor,
                                                  string requestedSubject) {
    return meetsRequirementsForSubjects(student, tutor, {requestedSubject});
}

bool MatchingService::meetsMandatoryRequirements(Student& student, Tutor& tutor) {
    return meetsRequirementsForSubjects(student, tutor, student.getNeedSubjects());
}

Vector<MatchResult> MatchingService::matchStudentsToTutors(Student& student, Vector<Tutor*>& tutors) {
    return analyzeForSubjects(student, tutors, student.getNeedSubjects()).eligibleCandidates;
}

Vector<MatchResult> MatchingService::matchTopN(Student& student, Vector<Tutor*>& tutors, size_t n) {
    Vector<MatchResult> matches = matchStudentsToTutors(student, tutors);
    while (matches.size() > n) {
        matches.pop_back();
    }
    return matches;
}

double MatchingService::calculateExperienceScore(int yearsOfExperience) {
    if (yearsOfExperience >= 10) return 25.0;
    if (yearsOfExperience >= 5) return 20.0;
    if (yearsOfExperience >= 3) return 15.0;
    if (yearsOfExperience >= 1) return 10.0;
    return 5.0;
}

double MatchingService::calculateLocationScore(string studentArea, Vector<string> tutorAreas) {
    return nearestArea(studentArea, tutorAreas).score();
}

double MatchingService::calculatePriceScore(long long tutorRate, long long studentBudget) {
    if (studentBudget <= 0 || tutorRate <= 0) return 22.0;

    double ratio = static_cast<double>(tutorRate) / studentBudget;
    if (ratio <= 0.8) return 45.0;
    if (ratio <= 1.0) return 40.0;
    if (ratio <= 1.2) return 30.0;
    if (ratio <= 1.5) return 20.0;
    return 10.0;
}

double MatchingService::calculateScheduleScore(string studentSchedule, string tutorAvailability) {
    if (TextUtils::trim(studentSchedule).empty()) return 10.0;

    auto requested = ScheduleUtils::parseWindows(studentSchedule);
    if (requested.empty()) return 0.0;

    // Một lớp chỉ có một buổi mỗi thứ. Các khung cùng thứ là các lựa chọn thay thế.
    // Mỗi ngày được chấm một lần, so với khung dài nhất mà học sinh đăng ký hôm đó.
    struct Day {
        int longestRequested = 0;
        int longestCommon = 0;
        bool flexible = false;
    };
    map<string, Day> days;
    for (const auto& window : requested) {
        auto& day = days[window.day];
        day.longestRequested = max(day.longestRequested, window.end - window.start);
        day.flexible = day.flexible || !window.hasTime;
    }
    for (const auto& slot : ScheduleUtils::commonSlots(studentSchedule, tutorAvailability)) {
        auto& day = days[slot.day];
        day.longestCommon = max(day.longestCommon, slot.end - slot.start);
    }
    double coverage = 0.0;
    for (const auto& [key, day] : days) {
        if (day.longestCommon < ScheduleUtils::kMinLessonMinutes) continue;
        coverage += day.flexible ? 1.0 : static_cast<double>(day.longestCommon) / day.longestRequested;
    }
    return roundScore(20.0 * coverage / days.size());
}
