#pragma once

#include "Student.h"
#include "Tutor.h"
#include "Vector.h"

#include <cstddef>
#include <string>

using namespace std;

class ClassService;

struct MatchResult {
    Tutor* tutor = nullptr;
    string freeSchedule; // Có thể có nhiều khung giờ để chọn trong cùng một ngày.

    double experienceScore = 0.0; // Tối đa 25 điểm
    double locationScore = 0.0;   // Tối đa 10 điểm
    double priceScore = 0.0;      // Tối đa 45 điểm
    double scheduleScore = 0.0;   // Tối đa 20 điểm
    double subjectCoverage = 0.0; // Bằng 1 khi gia sư dạy đủ các môn đã chọn
    double adjustment = 0.0;
    double totalScore = 0.0;
    Vector<string> reasons;
};

// Một gia sư có thể bị loại vì nhiều lý do cùng lúc.
struct MatchAnalysis {
    Vector<MatchResult> eligibleCandidates;
    size_t rejectedByAssignment = 0;
    size_t rejectedBySubject = 0;
    size_t rejectedByGrade = 0;
    size_t rejectedByPrice = 0;
    size_t rejectedBySchedule = 0;
    size_t rejectedByAvailability = 0;
    size_t rejectedByCapacity = 0;
};

class MatchingService {
public:
    static constexpr int kMaxStudentsPerTutor = 8;

    // Kiểm tra hồ sơ gia sư trước khi xét nhu cầu của từng học sinh.
    static string tutorProfileBlockReason(Tutor& tutor, ClassService* bookings = nullptr);

    // Chỉ xét các môn đã chọn. Nếu có danh sách lớp, loại cả môn đã ghép và giờ đã bận.
    static MatchAnalysis analyzeForSubjects(Student& student, Vector<Tutor*>& tutors,
                                            Vector<string> requestedSubjects,
                                            ClassService* bookings = nullptr);
    static MatchAnalysis analyzeForSubject(Student& student, Vector<Tutor*>& tutors,
                                           string requestedSubject);
    static Vector<MatchResult> matchForSubject(Student& student, Vector<Tutor*>& tutors,
                                               string requestedSubject);

    // Kiểm tra điều kiện bắt buộc trước khi tạo lớp.
    static bool meetsRequirementsForSubjects(Student& student, Tutor& tutor,
                                             Vector<string> requestedSubjects, ClassService* bookings = nullptr);
    static bool meetsRequirementsForSubject(Student& student, Tutor& tutor, string requestedSubject);

    // Trường hợp cần một gia sư dạy tất cả các môn học sinh đã đăng ký.
    static bool meetsMandatoryRequirements(Student& student, Tutor& tutor);
    static Vector<MatchResult> matchStudentsToTutors(Student& student, Vector<Tutor*>& tutors);
    static Vector<MatchResult> matchTopN(Student& student, Vector<Tutor*>& tutors, size_t n);

    static double calculateExperienceScore(int yearsOfExperience);
    static double calculateLocationScore(string studentArea, Vector<string> tutorAreas);
    static double calculatePriceScore(long long tutorRate, long long studentBudget);
    static double calculateScheduleScore(string studentSchedule, string tutorAvailability);
};
