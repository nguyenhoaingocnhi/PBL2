#pragma once

#include "ContractService.h"

#include <QWidget>
#include <QTableWidget>
#include <QLineEdit>
#include <QComboBox>
#include <QLabel>
#include <QMap>
#include <QPushButton>
#include <QVector>

using namespace std;

// Giao diện dùng ContractService để kiểm tra và lưu hợp đồng, khoản thu.
class ContractPage : public QWidget {
    Q_OBJECT
public:
    ContractPage(Vector<Student*>& students, Vector<Tutor*>& tutors,
                 Vector<TutoringClass*>& classes, QWidget* parent = nullptr);
    void refresh();
    void openForClass(string classId);
    bool ledgerAvailable() const { return loaded_; }
    QString ledgerNotice() const { return notice_->text(); }
    int contractCount();
    int activeContractCount();
    int64_t totalPaid();
    int64_t paidThisMonth(int year, int month);
    int64_t monthlyRevenue(int year, int month);

signals:
    void classLockRequested(QString classId);
    void ledgerChanged();

private:
    void refreshClassHistory();
    TutoringClass* classForDisplay(const ContractRecord& record);
    void renderTables(bool firstPage = false);
    void resetFilters();
    bool focusContract(string id);
    void editContract();
    void recordPayment();
    void viewDetails();
    QString contractHtml(const ContractRecord& record);
    void exportPdf();
    static void saveContractPdf(QWidget* parent, const QString& id, const QString& html);
    bool voidPayment(const ContractRecord& record, QDialog* details);
    void writeFailed(QDialog& dialog, const QString& title, const string& error, QDialog* details = nullptr);
    QWidget* rowActions(int row, const ContractRecord& record, int64_t paid);
    const ContractRecord* selected();
    QString studentLabel(const ContractRecord& record);
    QString tutorLabel(const ContractRecord& record);

    Vector<Student*>& students_;
    Vector<Tutor*>& tutors_;
    Vector<TutoringClass*>& classes_;
    ContractService service_;
    bool loaded_ = false;
    bool writable_ = false;
    QLabel* notice_ = nullptr;
    QFrame* searchPanel_ = nullptr;
    QWidget* pager_ = nullptr;
    // Dùng khi tìm kiếm, xem và in hợp đồng của lớp đã khóa.
    QMap<QString, TutoringClass> lockedClasses_;
    QMap<QString, QString> archivedStudents_;
    QMap<QString, QString> archivedTutors_;
    QTableWidget* table_ = nullptr;
    QComboBox* contractFilter_ = nullptr;
    QComboBox* classFilter_ = nullptr;
    QComboBox* typeFilter_ = nullptr;
    QLineEdit* studentFilter_ = nullptr;
    QLineEdit* tutorFilter_ = nullptr;
    QComboBox* validity_ = nullptr;
    QComboBox* paymentFilter_ = nullptr;
    QVector<QPushButton*> tabs_;
    QLabel* total_ = nullptr;
    QLabel* active_ = nullptr;
    QLabel* collected_ = nullptr;
    QLabel* outstanding_ = nullptr;
    QLabel* empty_ = nullptr;
};
