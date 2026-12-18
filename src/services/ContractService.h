#pragma once

#include "Student.h"
#include "Tutor.h"
#include "TutoringClass.h"
#include "Vector.h"

#include <cstdint>
#include <string>

using namespace std;

// Hợp đồng lưu mã của lớp, học sinh hoặc gia sư. Một hợp đồng có thể thu tiền nhiều lần.
struct ContractRecord {
    string id;
    string type;            // CLASS, STUDENT, TUTOR
    string referenceId;     // Mã đối tượng liên kết
    string issuedDate;      // dd/MM/yyyy
    int64_t hourlyRate = 0; // Học phí lúc ký (đồng/giờ)
    int64_t commission = 0; // Tổng phí phải thu (đồng)
    bool active = true;
    string notes;
};

struct PaymentRecord {
    string id;
    string contractId;
    string paidDate;
    int64_t amount = 0;
    string notes;
};

class ContractService {
public:
    // Tối đa 18 chữ số theo định dạng của contracts.txt.
    static constexpr int64_t maxAmount = 999999999999999999LL;

    ContractService(Vector<Student*>& students, Vector<Tutor*>& tutors, Vector<TutoringClass*>& classes);

    bool reload(string& error);
    bool create(ContractRecord record, string& error);
    bool update(string id, ContractRecord record, string& error);
    bool remove(string id, string& error);
    bool addPayment(PaymentRecord payment, string& error);
    bool cancel(string id, string& error);

    const Vector<ContractRecord>& contracts() {
        return contracts_;
    }
    const Vector<PaymentRecord>& payments() {
        return payments_;
    }
    const ContractRecord* find(string id);
    int64_t totalPaid(string id);
    int64_t totalRevenue();
    int64_t revenueByMonth(int year, int month);
    int64_t outstanding(string id);
    bool hasReference(string type, string ref);
    static bool hasSavedReference(string type, string ref);
    static string makeNextId(const Vector<ContractRecord>& records, string type);
    static string makeNextPaymentId(const Vector<PaymentRecord>& records);

private:
    bool validRecord(ContractRecord& record, string replacing, string& error);
    bool persist(string& error);
    bool referenceExists(ContractRecord& record);
    TutoringClass* findClass(string id);

    Vector<Student*>& students_;
    Vector<Tutor*>& tutors_;
    Vector<TutoringClass*>& classes_;
    Vector<ContractRecord> contracts_;
    Vector<PaymentRecord> payments_;
    bool loadOk_ = false;
};
