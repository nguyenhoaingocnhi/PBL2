#pragma once

#include "Student.h"
#include "Tutor.h"
#include "Vector.h"
#include <string>

using namespace std;

// Kết quả ghép của một gia sư với một học sinh.
// Điểm thành phần giữ thang cũ để giao diện hiển thị đúng:
//   kinh nghiệm /25, khu vực /10, học phí /45, lịch /20  (tổng nền tối đa 100).
// totalScore = tổng nền x hệ số phủ môn + điều chỉnh giới tính - phạt quá tải, giới hạn 0..100.
struct MatchResult {
    Tutor* tutor = nullptr;
    bool eligible = true;
    bool gradeOnlyMismatch = false;
    bool scheduleAvailable = true;
    string rejectionReason;
    Vector<string> constraintFailures;
    double experienceScore = 0.0;
    double locationScore = 0.0;
    double priceScore = 0.0;
    double scheduleScore = 0.0;
    double subjectCoverage = 0.0;  // 0..1: tỉ lệ môn học sinh cần mà gia sư dạy được
    double adjustment = 0.0;       // điều chỉnh giới tính (+/-) và phạt số học sinh hiện có
    double totalScore = 0.0;
    Vector<string> reasons;        // lý do ghép, hiển thị cho người dùng
};

struct MatchAnalysis {
    Vector<MatchResult> eligibleCandidates;
    Vector<MatchResult> nearCandidates;
    size_t rejectedBySubject = 0;
    size_t rejectedByGrade = 0;
    size_t rejectedByPrice = 0;
    size_t rejectedBySchedule = 0;
    size_t rejectedByAvailability = 0;
    size_t rejectedByCapacity = 0;
};

class MatchingService {
public:
    // Số học sinh tối đa một gia sư nhận; đủ số này gia sư không còn xuất hiện trong kết quả.
    static constexpr int kMaxStudentsPerTutor = 8;

    // Required constraints for a new automatic assignment (not a similarity score).
    static bool meetsMandatoryRequirements(Student& student, Tutor& tutor, bool allowGradeException = false);

    // Matching cho MỘT môn học sinh đã đăng ký. Trả về rỗng nếu môn không hợp lệ
    // hoặc không có trong danh sách môn đăng ký; KHÔNG đòi một gia sư dạy mọi môn.
    // Danh sách vẫn được xếp hạng theo điểm phù hợp giảm dần.
    static Vector<MatchResult> matchForSubject(Student& student, Vector<Tutor*>& tutors,
                                               const string& requestedSubject);
    static MatchAnalysis analyzeForSubjects(Student& student, Vector<Tutor*>& tutors,
                                             const Vector<string>& requestedSubjects);
    static bool meetsRequirementsForSubjects(Student& student, Tutor& tutor,
                                              const Vector<string>& requestedSubjects, bool allowGradeException = false);
    static MatchAnalysis analyzeForSubject(Student& student, Vector<Tutor*>& tutors,
                                           const string& requestedSubject);

    // Kiểm tra điều kiện bắt buộc cho một môn cụ thể khi xác nhận ghép.
    static bool meetsRequirementsForSubject(Student& student, Tutor& tutor,
                                            const string& requestedSubject);

    // API cũ phục vụ trường hợp thực sự yêu cầu MỘT gia sư dạy trọn bộ môn.
    // Không dùng cho màn hình tìm gia sư từng môn.
    static Vector<MatchResult> matchStudentsToTutors(Student& student, Vector<Tutor*>& tutors);

    // Chỉ lấy n kết quả đầu.
    static Vector<MatchResult> matchTopN(Student& student, Vector<Tutor*>& tutors, size_t n);

    static double calculateExperienceScore(int yearsOfExperience);
    static double calculateLocationScore(string studentArea, Vector<string>& tutorAreas);
    static double calculatePriceScore(long long tutorRate, long long studentBudget);
    static double calculateScheduleScore(string studentSchedule, string tutorAvailability);
};
