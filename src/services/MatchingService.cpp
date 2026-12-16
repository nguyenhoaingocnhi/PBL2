#include "MatchingService.h"

#include "Algorithms.h"
#include "TextUtils.h"
#include "SubjectUtils.h"
#include "GradeUtils.h"

#include <cmath>
#include <string>

using namespace std;

namespace {

double round1(double v) { return std::round(v * 10.0) / 10.0; }

bool containsValue(const Vector<string>& list, const string& value) {
    for (size_t i = 0; i < list.size(); ++i) {
        if (list[i] == value) return true;
    }
    return false;
}

// Loại bỏ phần tử trùng nhau (giữ thứ tự xuất hiện).
Vector<string> unique(const Vector<string>& list) {
    Vector<string> out;
    for (size_t i = 0; i < list.size(); ++i) {
        if (!containsValue(out, list[i])) out.push_back(list[i]);
    }
    return out;
}

// Số mục trong lịch học sinh mà gia sư cũng rảnh (so sánh sau khi chuẩn hóa).
int countScheduleOverlap(const Vector<string>& studentSlots, const Vector<string>& tutorSlots) {
    int matched = 0;
    for (size_t i = 0; i < studentSlots.size(); ++i) {
        if (containsValue(tutorSlots, studentSlots[i])) ++matched;
    }
    return matched;
}

string formatMoney(long long amount) {
    string digits = to_string(amount);
    string out;
    int count = 0;
    for (size_t i = digits.size(); i > 0; --i) {
        out.insert(out.begin(), digits[i - 1]);
        if (++count % 3 == 0 && i > 1) out.insert(out.begin(), '.');
    }
    return out;
}

// Học sinh có yêu cầu giới tính gia sư không? Trả về "nam" / "nu" hoặc rỗng nếu không yêu cầu.
// (Dữ liệu cũ dùng "Khong"/"Co" nên coi như không yêu cầu.)
string genderPreference(Student& student) {
    string pref = TextUtils::normalize(student.getPreferredTutorGender());
    if (pref == "nam" || pref == "nu") return pref;
    return "";
}

// Số môn học sinh cần mà gia sư dạy được.
int countSubjectMatches(const Vector<string>& needed, Vector<string>& tutorSubjects) {
    Vector<string> tutorNorm;
    for (size_t i = 0; i < tutorSubjects.size(); ++i) {
        string n = SubjectUtils::canonical(tutorSubjects[i]);
        if (!n.empty()) tutorNorm.push_back(n);
    }
    int matched = 0;
    for (size_t i = 0; i < needed.size(); ++i) {
        if (containsValue(tutorNorm, SubjectUtils::canonical(needed[i]))) ++matched;
    }
    return matched;
}

MatchResult createMatchResult(Student& student, Tutor& tutor, const Vector<string>& neededSubjects,
                              int matchedSubjects) {
    MatchResult r;
    r.tutor = &tutor;

    long long rate = TextUtils::toLongLong(tutor.getRatePerHour(), 0);
    long long budget = TextUtils::toLongLong(student.getBudgetPerHour(), 0);

    r.experienceScore = MatchingService::calculateExperienceScore(tutor.getYearsOfExperience());
    r.locationScore = MatchingService::calculateLocationScore(student.getAddress(), tutor.getTeachingAreas());
    r.priceScore = MatchingService::calculatePriceScore(rate, budget);
    r.scheduleScore = MatchingService::calculateScheduleScore(student.getAvailableSchedule(), tutor.getAvailability());

    r.subjectCoverage = neededSubjects.empty()
                            ? 1.0
                            : static_cast<double>(matchedSubjects) / static_cast<double>(neededSubjects.size());

    double base = r.experienceScore + r.locationScore + r.priceScore + r.scheduleScore;
    double adjustment = 0.0;

    string pref = genderPreference(student);
    string tutorGender = TextUtils::normalize(tutor.getGender());
    if (!pref.empty() && !tutorGender.empty()) {
        adjustment += (pref == tutorGender) ? 3.0 : -8.0;
    }
    // Phạt nhẹ gia sư đang dạy nhiều học sinh để chia đều tải.
    adjustment -= static_cast<double>(tutor.getCurrentStudents());
    r.adjustment = round1(adjustment);

    double total = base * (0.85 + 0.15 * r.subjectCoverage) + adjustment;
    if (total < 0.0) total = 0.0;
    if (total > 100.0) total = 100.0;
    r.totalScore = round1(total);

    // ---- Lý do ghép (hiển thị trên giao diện) ----
    if (tutor.teachesGrade(student.getGrade())) r.reasons.push_back("Dạy đúng khối " + student.getGrade());
    if (neededSubjects.size() == 1 && matchedSubjects == 1) {
        r.reasons.push_back("Đáp ứng môn đang tìm: " + neededSubjects[0]);
    } else if (!neededSubjects.empty()) {
        r.reasons.push_back("Dạy được " + to_string(matchedSubjects) + "/" + to_string(neededSubjects.size()) +
                            " môn học sinh cần");
    }
    if (r.locationScore >= 8.0) {
        r.reasons.push_back("Dạy tại khu vực của học sinh");
    } else {
        r.reasons.push_back("Chưa dạy ở khu vực của học sinh");
    }
    Vector<string> studentSlots = unique(TextUtils::splitNormalized(student.getAvailableSchedule(), ','));
    Vector<string> tutorSlots = TextUtils::splitNormalized(tutor.getAvailability(), ',');
    if (!studentSlots.empty()) {
        r.reasons.push_back("Trùng " + to_string(countScheduleOverlap(studentSlots, tutorSlots)) + "/" +
                            to_string(studentSlots.size()) + " buổi rảnh của học sinh");
    }
    if (rate > 0 && budget > 0) {
        if (rate <= budget) {
            r.reasons.push_back("Học phí " + formatMoney(rate) + "đ/giờ trong ngân sách " + formatMoney(budget) + "đ/giờ");
        } else {
            r.reasons.push_back("Học phí " + formatMoney(rate) + "đ/giờ vượt ngân sách " + formatMoney(budget) + "đ/giờ");
        }
    }
    r.reasons.push_back("Kinh nghiệm " + to_string(tutor.getYearsOfExperience()) + " năm");
    if (!pref.empty() && !tutorGender.empty() && pref != tutorGender) {
        r.reasons.push_back("Không đúng giới tính gia sư học sinh mong muốn");
    }
    return r;
}

void sortMatches(Vector<MatchResult>& results) {
    mergeSort(results, [](const MatchResult& a, const MatchResult& b) {
        if (a.totalScore != b.totalScore) return a.totalScore > b.totalScore;
        long long ra = TextUtils::toLongLong(a.tutor->getRatePerHour(), 0);
        long long rb = TextUtils::toLongLong(b.tutor->getRatePerHour(), 0);
        if (ra != rb) return ra < rb;
        return a.tutor->getPersonID() < b.tutor->getPersonID();
    });
}

}  // namespace

// Chọn một môn đã đăng ký rồi dùng lại bộ lọc, điểm và Merge Sort hiện có.
// Sao chép Student để không làm mất danh sách môn đăng ký gốc.
Vector<MatchResult> MatchingService::matchForSubject(Student& student, Vector<Tutor*>& tutors,
                                                     const string& requestedSubject) {
    return analyzeForSubject(student, tutors, requestedSubject).eligibleCandidates;
}

MatchAnalysis MatchingService::analyzeForSubject(Student& student, Vector<Tutor*>& tutors,
                                                 const string& requestedSubject) {
    Vector<string> subjects;
    subjects.push_back(requestedSubject);
    return analyzeForSubjects(student, tutors, subjects);
}

MatchAnalysis MatchingService::analyzeForSubjects(Student& student, Vector<Tutor*>& tutors,
                                                  const Vector<string>& requestedSubjects) {
    MatchAnalysis analysis;
    Vector<string> needed;
    for (size_t i = 0; i < requestedSubjects.size(); ++i) {
        const string selected = SubjectUtils::canonical(requestedSubjects[i]);
        if (selected.empty() || !SubjectUtils::contains(student.getNeedSubjects(), selected))
            return analysis;
        if (!containsValue(needed, selected)) needed.push_back(selected);
    }
    if (needed.empty() || !GradeUtils::valid(student.getGrade())) return analysis;

    Student request = student;
    request.setNeedSubjects(needed);
    const Vector<string> studentSlots = unique(TextUtils::splitNormalized(
        request.getAvailableSchedule(), ','));
    const long long budget = TextUtils::toLongLong(request.getBudgetPerHour(), 0);

    for (size_t i = 0; i < tutors.size(); ++i) {
        Tutor* tutor = tutors[i];
        if (!tutor) continue;

        const int matchedSubjects = countSubjectMatches(needed, tutor->getSubjects());
        const bool missingSubject = matchedSubjects != static_cast<int>(needed.size());
        if (missingSubject) ++analysis.rejectedBySubject;
        const bool gradeMismatch = !tutor->teachesGrade(student.getGrade());
        if (gradeMismatch) ++analysis.rejectedByGrade;

        const long long rate = TextUtils::toLongLong(tutor->getRatePerHour(), 0);
        const Vector<string> tutorSlots = unique(TextUtils::splitNormalized(
            tutor->getAvailability(), ','));
        const bool unavailable = !tutor->getIsAvailable();
        const bool atCapacity = tutor->getCurrentStudents() >= kMaxStudentsPerTutor;
        const bool overBudget = budget > 0 && (rate <= 0 || rate > budget);
        const bool scheduleUnavailable = studentSlots.empty() || tutorSlots.empty() ||
            countScheduleOverlap(studentSlots, tutorSlots) == 0;

        if (unavailable) ++analysis.rejectedByAvailability;
        if (atCapacity) ++analysis.rejectedByCapacity;
        if (overBudget) ++analysis.rejectedByPrice;
        if (scheduleUnavailable) ++analysis.rejectedBySchedule;

        MatchResult result = createMatchResult(request, *tutor, needed, matchedSubjects);
        if (missingSubject) continue;

        if (gradeMismatch)
            result.constraintFailures.push_back("Không đăng ký dạy khối " + student.getGrade());
        if (unavailable)
            result.constraintFailures.push_back("Gia sư hiện không nhận lớp");
        if (atCapacity)
            result.constraintFailures.push_back("Gia sư đã đủ sức chứa");
        if (overBudget)
            result.constraintFailures.push_back("Học phí vượt ngân sách");
        if (scheduleUnavailable)
            result.constraintFailures.push_back("Không trùng lịch rảnh");
        for (size_t j = 0; j < result.constraintFailures.size(); ++j) {
            if (j) result.rejectionReason += "; ";
            result.rejectionReason += result.constraintFailures[j];
        }

        result.gradeOnlyMismatch = gradeMismatch && result.constraintFailures.size() == 1;
        result.scheduleAvailable = !scheduleUnavailable;
        if (result.constraintFailures.empty()) {
            analysis.eligibleCandidates.push_back(result);
        } else {
            result.eligible = false;
            for (size_t j = 0; j < result.constraintFailures.size(); ++j)
                result.reasons.push_back(result.constraintFailures[j]);
            analysis.nearCandidates.push_back(result);
        }
    }

    sortMatches(analysis.eligibleCandidates);
    sortMatches(analysis.nearCandidates);
    return analysis;
}

bool MatchingService::meetsRequirementsForSubjects(Student& student, Tutor& tutor,
                                                   const Vector<string>& requestedSubjects, bool allowGradeException) {
    if (requestedSubjects.empty()) return false;
    Vector<string> normalized;
    for (size_t i = 0; i < requestedSubjects.size(); ++i) {
        const string selected = SubjectUtils::canonical(requestedSubjects[i]);
        if (selected.empty() || !SubjectUtils::contains(student.getNeedSubjects(), selected))
            return false;
        if (!containsValue(normalized, selected)) normalized.push_back(selected);
    }
    Student request = student;
    request.setNeedSubjects(normalized);
    return meetsMandatoryRequirements(request, tutor, allowGradeException);
}

bool MatchingService::meetsRequirementsForSubject(Student& student, Tutor& tutor,
                                                  const string& requestedSubject) {
    const string selected = SubjectUtils::canonical(requestedSubject);
    if (selected.empty() || !SubjectUtils::contains(student.getNeedSubjects(), selected)) return false;
    Student request = student;
    request.setNeedSubjects({selected});
    return meetsMandatoryRequirements(request, tutor);
}

bool MatchingService::meetsMandatoryRequirements(Student& student, Tutor& tutor, bool allowGradeException) {
    if (!GradeUtils::valid(student.getGrade()) || (!allowGradeException && !tutor.teachesGrade(student.getGrade()))) return false;
    if (!tutor.getIsAvailable() || tutor.getCurrentStudents() >= kMaxStudentsPerTutor) return false;
    Vector<string> needed;
    Vector<string>& raw = student.getNeedSubjects();
    for (size_t i = 0; i < raw.size(); ++i) {
        string n = SubjectUtils::canonical(raw[i]);
        if (!n.empty() && !containsValue(needed, n)) needed.push_back(n);
    }
    if (!needed.empty() && countSubjectMatches(needed, tutor.getSubjects()) != static_cast<int>(needed.size()))
        return false;
    Vector<string> s = unique(TextUtils::splitNormalized(student.getAvailableSchedule(), ','));
    Vector<string> t = unique(TextUtils::splitNormalized(tutor.getAvailability(), ','));
    if (s.empty() || t.empty() || countScheduleOverlap(s, t) == 0) return false;
    long long budget = TextUtils::toLongLong(student.getBudgetPerHour(), 0);
    long long rate = TextUtils::toLongLong(tutor.getRatePerHour(), 0);
    if (budget > 0 && (rate <= 0 || rate > budget)) return false;
    return true;
}

Vector<MatchResult> MatchingService::matchStudentsToTutors(Student& student, Vector<Tutor*>& tutors) {
    Vector<MatchResult> results;
    Vector<string> needed = unique(TextUtils::splitNormalized(
        [&]() {
            string joined;
            Vector<string>& subs = student.getNeedSubjects();
            for (size_t i = 0; i < subs.size(); ++i) {
                if (i > 0) joined += ",";
                joined += subs[i];
            }
            return joined;
        }(),
        ','));

    for (size_t i = 0; i < tutors.size(); ++i) {
        Tutor* tutor = tutors[i];
        if (tutor == nullptr || !meetsMandatoryRequirements(student, *tutor)) continue;

        int matched = countSubjectMatches(needed, tutor->getSubjects());
        // Có yêu cầu môn học thì gia sư phải dạy được ít nhất một môn.
        if (!needed.empty() && matched != static_cast<int>(needed.size())) continue;

        results.push_back(createMatchResult(student, *tutor, needed, matched));
    }

    sortMatches(results);
    return results;
}

Vector<MatchResult> MatchingService::matchTopN(Student& student, Vector<Tutor*>& tutors, size_t n) {
    Vector<MatchResult> all = matchStudentsToTutors(student, tutors);
    while (all.size() > n) all.pop_back();
    return all;
}

double MatchingService::calculateExperienceScore(int yearsOfExperience) {
    if (yearsOfExperience >= 10) return 25.0;
    if (yearsOfExperience >= 5) return 20.0;
    if (yearsOfExperience >= 3) return 15.0;
    if (yearsOfExperience >= 1) return 10.0;
    return 5.0;
}

double MatchingService::calculateLocationScore(string studentArea, Vector<string>& tutorAreas) {
    if (tutorAreas.empty()) return 5.0;  // chưa biết khu vực -> điểm trung tính
    string area = TextUtils::normalize(studentArea);
    if (area.empty()) return 5.0;
    double best = 3.0;  // khác khu vực
    for (size_t i = 0; i < tutorAreas.size(); ++i) {
        string t = TextUtils::normalize(tutorAreas[i]);
        if (t.empty()) continue;
        if (t == area) return 10.0;
        if (t.find(area) != string::npos || area.find(t) != string::npos) best = 8.0;  // vd "quan hai chau"
    }
    return best;
}

double MatchingService::calculatePriceScore(long long tutorRate, long long studentBudget) {
    // Thiếu dữ liệu (ngân sách hoặc học phí = 0) -> điểm trung tính, không được thưởng tối đa.
    if (studentBudget <= 0 || tutorRate <= 0) return 22.0;
    double r = static_cast<double>(tutorRate) / static_cast<double>(studentBudget);
    if (r <= 0.8) return 45.0;
    if (r <= 1.0) return 40.0;
    if (r <= 1.2) return 30.0;
    if (r <= 1.5) return 20.0;
    return 10.0;
}

double MatchingService::calculateScheduleScore(string studentSchedule, string tutorAvailability) {
    Vector<string> s = unique(TextUtils::splitNormalized(studentSchedule, ','));
    Vector<string> t = TextUtils::splitNormalized(tutorAvailability, ',');
    if (s.empty()) return 10.0;  // học sinh chưa nêu lịch -> trung tính
    double ratio = static_cast<double>(countScheduleOverlap(s, t)) / static_cast<double>(s.size());
    return round1(20.0 * ratio);
}
