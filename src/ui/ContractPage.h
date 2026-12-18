#pragma once

#include "ContractService.h"

#include <QWidget>
#include <QTableWidget>
#include <QLineEdit>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QVector>

using namespace std;

// Giao diện dùng ContractService để kiểm tra và lưu hợp đồng, khoản thu.
class ContractPage : public QWidget {
public:
    ContractPage(Vector<Student*>& students, Vector<Tutor*>& tutors,
                 Vector<TutoringClass*>& classes, QWidget* parent = nullptr);
    void refresh();
    void openForClass(string classId);
    int contractCount();
    int activeContractCount();
    int64_t totalPaid();
    int64_t paidThisMonth(int year, int month);
    int64_t monthlyRevenue(int year, int month);

private:
    void renderTables(bool firstPage = false);
    void resetFilters();
    void focusContract(string id);
    void editContract(bool creating, string classId = {});
    void recordPayment();
    void viewDetails();
    QString contractHtml(const ContractRecord& record);
    void exportPdf();
    void deleteContract();
    void cancelContract();
    QWidget* rowActions(int row, const ContractRecord& record, int64_t paid);
    const ContractRecord* selected();
    QString studentLabel(const ContractRecord& record);
    QString tutorLabel(const ContractRecord& record);

    Vector<Student*>& students_;
    Vector<Tutor*>& tutors_;
    Vector<TutoringClass*>& classes_;
    ContractService service_;
    QTableWidget* table_ = nullptr;
    QComboBox* contractFilter_ = nullptr;
    QComboBox* classFilter_ = nullptr;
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
    QPushButton* add_ = nullptr;
};
