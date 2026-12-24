#pragma once

#include "Student.h"
#include "Tutor.h"
#include "TutoringClass.h"
#include "Vector.h"

#include <cstdint>
#include <optional>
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
    bool canceledWithClass = false; // Hợp đồng gắn với lớp đã khóa.
};

struct PaymentRecord {
    string id;
    string contractId;
    string paidDate;
    int64_t amount = 0;
    string notes;
    string voidedDate{};
    string voidReason{};

    bool isVoided() const { return !voidedDate.empty(); }
};

class ContractService {
public:
    // Tối đa 18 chữ số theo định dạng của contracts.txt.
    static constexpr int64_t maxAmount = 999999999999999999LL;

    // Đơn giá của lớp được chốt lúc ghép và có tối đa 12 chữ số.
    static constexpr int64_t classServiceFee(int64_t hourlyRate) {
        return hourlyRate * 2;
    }

    ContractService(Vector<Student*>& students, Vector<Tutor*>& tutors, Vector<TutoringClass*>& classes);

    bool reload(string& error);
    // Dữ liệu cũ có thể xem để đối chiếu ngay cả khi chưa thể ghi an toàn.
    string writeBlockReason() const;
    bool create(ContractRecord record, string& error);
    bool update(string id, ContractRecord record, string& error);
    bool remove(string id, string& error);
    bool restore(string id, string& error);
    bool addPayment(PaymentRecord payment, string& error);
    bool voidPayment(string paymentId, string reason, string& error);
    bool hasPaymentHistory(const string& contractId) const;
    // Hợp đồng lớp chỉ đổi trạng thái qua ClassService khi khóa hoặc mở khóa lớp.
    bool cancel(string id, string& error);

    // Chuẩn bị nội dung để lưu cùng lớp và hồ sơ, chưa thay đổi tệp hợp đồng.
    const ContractRecord* forClass(const string& classId, bool includeTrash = false) const;
    bool ensureClassContracts(string& error);
    bool prepareClassContract(const string& classId, bool restoring, optional<string>& content,
                              string& error) const;
    bool prepareClassCancellation(const string& classId, optional<string>& content, string& error) const;

    const Vector<ContractRecord>& contracts() {
        return contracts_;
    }
    const Vector<ContractRecord>& deletedContracts() const {
        return deletedContracts_;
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
    static bool collectReferenceIds(const string& type, Vector<string>& ids);
    static string classContractId(const string& classId);
    // Chỉ hợp đồng học sinh và gia sư có dãy số riêng.
    string nextId(string type) const;
    static string makeNextId(const Vector<ContractRecord>& records, string type);
    static string makeNextPaymentId(const Vector<PaymentRecord>& records);

private:
    bool validRecord(ContractRecord& record, string replacing, string& error, bool restoring = false,
                     TutoringClass* lockedClass = nullptr);
    bool moveContract(Vector<ContractRecord>& from, size_t index, Vector<ContractRecord>& to, string& error);
    bool alignClassContractIds(bool& changed, string& error);
    ContractRecord* attachClassContract(const string& classId, string& error,
                                        TutoringClass* lockedClass = nullptr);
    string serialize() const;
    bool checkCurrent(string& error) const;
    bool persist(string& error);
    bool referenceExists(const ContractRecord& record);
    TutoringClass* findClass(string id);

    Vector<Student*>& students_;
    Vector<Tutor*>& tutors_;
    Vector<TutoringClass*>& classes_;
    Vector<ContractRecord> contracts_;
    Vector<ContractRecord> deletedContracts_;
    Vector<PaymentRecord> payments_;
    string loadedContent_;
    bool loadOk_ = false;
    bool needsClassSync_ = false; // Cần lưu trạng thái hoặc phí đã đồng bộ với lớp.
};
