#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "FileManager.h"
#include "ClassService.h"
#include "Student.h"
#include "Tutor.h"
#include "TutoringClass.h"
#include "MatchingService.h"

#include <map>
#include <utility>
#include <QDate>
#include <QMainWindow>
#include <QMap>
#include <QStackedWidget>
#include <QTableWidget>
#include <QLineEdit>
#include <QComboBox>
#include <QListWidget>
#include <QLabel>
#include <QPushButton>
#include <QVector>

class QButtonGroup;
class QProgressBar;
class ContractPage;
class StatisticsView;

using namespace std;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr, QString username = "admin");
    ~MainWindow() override;

private:
    QString adminName;
    QDate displayedDate;
    void changePassword();
    bool hasLegacyRecords();
    void showLegacyRecords();
    QPushButton* legacyRecordsButton = nullptr;

    QStackedWidget* stackedWidget = nullptr;
    QButtonGroup* navGroup = nullptr;
    ContractPage* contractPage = nullptr;
    Vector<Student*> students;
    Vector<Tutor*> tutors;
    Vector<TutoringClass*> classes;
    // Các lớp đã khóa chỉ tham gia hiển thị, không chiếm lịch và sĩ số.
    std::map<string, TutoringClass> lockedClasses;
    // Chỉ dùng để xem và tìm lớp đã khóa, không đưa vào danh sách ghép.
    std::map<string, Student> archivedStudents;
    std::map<string, Tutor> archivedTutors;
    // Rebuilt from ClassService after every change. All views use the same snapshot.
    std::map<string, string> classIssues;
    QMap<Student*, ClassService::StudentState> studentStates;
    int fullyMatchedStudents = 0;
    int lockedStudents = 0;
    int studentsWithoutSchedule = 0;
    int lockedTutors = 0;
    QMap<QString, QString> tutorRestrictions;
    int receivingTutors() {
        return static_cast<int>(tutors.size()) - static_cast<int>(tutorRestrictions.size());
    }
    // Table references
    QTableWidget* studentTable = nullptr;
    QTableWidget* tutorTable = nullptr;
    QTableWidget* classTable = nullptr;
    QTableWidget* dashboardRecentTable = nullptr;

    // Bấm Tìm kiếm hoặc Enter để áp dụng các ô lọc. Xóa bộ lọc khôi phục danh sách.
    QComboBox* studentIdCombo = nullptr;
    QLineEdit *studentNameEdit = nullptr, *studentPhoneEdit = nullptr;
    QLineEdit *studentSubjectEdit = nullptr, *studentAddressEdit = nullptr;
    QComboBox* studentAreaCombo = nullptr;
    QComboBox* studentStatusCombo = nullptr;

    QComboBox* tutorIdCombo = nullptr;
    QLineEdit *tutorNameEdit = nullptr, *tutorPhoneEdit = nullptr;
    QLineEdit *tutorSubjectEdit = nullptr, *tutorAddressEdit = nullptr;
    QComboBox* tutorAreaCombo = nullptr;
    QComboBox *tutorExperienceCombo = nullptr, *tutorStatusCombo = nullptr;

    QComboBox *classIdCombo = nullptr, *classStatusCombo = nullptr;
    QLineEdit *classStudentEdit = nullptr, *classTutorEdit = nullptr;
    QLineEdit *classSubjectEdit = nullptr, *classScheduleEdit = nullptr;

    // Dashboard Metric / Status labels
    QLabel* dashTotalStudentsLabel = nullptr;
    QLabel* dashTotalTutorsLabel = nullptr;
    QLabel* dashActiveClassesLabel = nullptr;
    QLabel* dashMatchRateLabel = nullptr;
    QLabel* dashMatchedStudentsLabel = nullptr;
    QLabel* dashUnmatchedStudentsLabel = nullptr;
    QLabel* dashAvailTutorsLabel = nullptr;
    QLabel* dashLockedTutorsLabel = nullptr;
    QLabel* dashNoScheduleLabel = nullptr;
    QLabel* dashLockedStudentsLabel = nullptr;
    QLabel* dashUnavailableTutorsLabel = nullptr;

    StatisticsView* statisticsView = nullptr;

    // Tutor Page summary tiles
    QLabel* tutorSumTotal = nullptr;
    QLabel* tutorSumAvail = nullptr;
    QLabel* tutorSumLocked = nullptr;
    QLabel* tutorSumUnavailable = nullptr;
    QWidget* unavailableTutorTile = nullptr;
    QLabel* tutorSumAvgRate = nullptr;

    // Class Page summary tiles
    QLabel* classSumTotal = nullptr;
    QLabel* classSumActive = nullptr;
    QLabel* classSumLocked = nullptr;

    // Biểu đồ (kiểu cụ thể nằm trong MainWindow.cpp)
    QWidget* dashChartTutorSubject = nullptr;
    QProgressBar* matchedBar = nullptr;
    QProgressBar* availableBar = nullptr;

    // Student summary tiles
    QLabel* stuSumTotal = nullptr;
    QLabel* stuSumMatched = nullptr;
    QLabel* stuSumUnmatched = nullptr;
    QLabel* stuSumLocked = nullptr;
    QLabel* stuSumNoSchedule = nullptr;
    QLabel* stuSumAvgBudget = nullptr;
    // Tab trạng thái
    QVector<QPushButton*> stuTabs, tutorTabs, classTabs;

    // Matching UI references
    QComboBox* matchStudentCombo = nullptr;
    QPushButton* findTutorButton = nullptr;
    QWidget* matchDetails = nullptr;
    QListWidget* matchSubjectList = nullptr;
    QTableWidget* matchCandidatesTable = nullptr; // tutors covering selected subjects, ranked by fit
    QLabel* matchCandidatesSummary = nullptr;
    QPushButton* matchNextAction = nullptr;
    string suggestedClassId;
    Vector<MatchResult> matchCandidateResults;
    QLabel* matchReqSubject = nullptr;
    QLabel* matchReqGrade = nullptr;
    QLabel* matchReqArea = nullptr;
    QLabel* matchReqBudget = nullptr;
    QLabel* matchReqSchedule = nullptr;

    // Candidate card references
    QLabel* candidateRankBadge = nullptr;
    QLabel* candidateName = nullptr;
    QLabel* candidateId = nullptr;
    QLabel* candidateDegree = nullptr;
    QLabel* candidateExp = nullptr;
    QLabel* candidateArea = nullptr;
    QLabel* candidateFee = nullptr;
    QLabel* candidateServiceFee = nullptr;
    QLabel* candidateSchedule = nullptr;
    QWidget* candidateDonutContainer = nullptr;
    QWidget* candidateScoreBreakdownContainer = nullptr;
    QWidget* candidateWhyContainer = nullptr;
    QPushButton* btnAcceptCandidate = nullptr;
    Student* currentMatchedStudent = nullptr;
    Tutor* currentMatchedTutor = nullptr;
    Vector<string> currentMatchedSubjects;

    // Page creation
    QWidget* createDashboardPage();
    QWidget* createStudentPage();
    QWidget* createTutorPage();
    QWidget* createMatchingPage();
    QWidget* createClassPage();
    QWidget* createStatisticsPage();
    QWidget* createSidebar();

    void switchPage(int index);

    // Helpers
    static QString joinStrings(Vector<string> items);
    Student* findStudent(string id);
    Tutor* findTutor(string id);
    TutoringClass* findClass(string id);
    std::pair<Student*, Tutor*> classProfilesForDisplay(TutoringClass& lesson);

    // Populate & Refresh methods
    void resetStudentFilters();
    void resetTutorFilters();
    void resetClassFilters();
    void populateStudentTable();
    void populateTutorTable();
    void populateClassTable();
    void populateDashboardRecentTable();
    void setClassRow(QTableWidget* table, int row, TutoringClass& item);
    QWidget* classRowActions(TutoringClass& item, bool locked);
    void refreshDashboardMetrics();
    void refreshStatisticsMetrics();
    void refreshTutorSummary();
    void refreshClassSummary();
    void refreshStudentSummary();
    void refreshOverviewWidgets();
    void refreshAll();
    // Chuyển sang trang quản lý tương ứng, bỏ bộ lọc và chọn/cuộn tới bản ghi vừa thêm.
    void focusNewRecord(int pageIndex, QTableWidget* table, QString id);

    // Matching methods
    void openMatchingFor(Student* student, Vector<string> subjects = {});
    void updateMatchingStudentReqs(int studentIndex);
    Vector<string> selectedMatchSubjects();
    void clearMatchingCandidates();
    void selectMatchingCandidate(int row);
    void runSmartMatching();
    void acceptCandidateMatch();

    // CRUD Dialog slots
    void onAddStudent();
    void onEditStudent(Student* s);
    void onViewStudent(Student* s);

    void onAddTutor();
    void onEditTutor(Tutor* t);
    void onViewTutor(Tutor* t);

    bool editClassDetails(TutoringClass& candidate, Vector<string> freeSlots,
                          bool creating);
    void onEditClass(TutoringClass* c);
    void toggleClassLock(string id);

};

#endif
