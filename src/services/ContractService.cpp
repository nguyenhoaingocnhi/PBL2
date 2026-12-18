#include "ContractService.h"

#include "FileManager.h"
#include "TextUtils.h"
#include "Validator.h"

#include <filesystem>
#include <fstream>
#include <limits>
#include <set>
#include <sstream>
#include <vector>

using namespace std;

namespace {
vector<string> fields(string& line) {
    vector<string> result;
    string token;
    istringstream input(line);
    while (getline(input, token, '|')) {
        result.push_back(token);
    }
    if (!line.empty() && line.back() == '|') {
        result.emplace_back();
    }
    return result;
}

bool decimalDigits(string text, size_t maxLength) {
    if (text.empty() || text.size() > maxLength) {
        return false;
    }
    for (char digit : text) {
        if (digit < '0' || digit > '9') {
            return false;
        }
    }
    return true;
}

// Giới hạn 18 chữ số để số tiền luôn nằm trong miền giá trị của int64_t.
bool readAmount(string text, int64_t& amount) {
    if (!decimalDigits(text, 18)) {
        return false;
    }
    amount = stoll(text);
    return true;
}

bool parsePositiveId(string id, string prefix, uint64_t& number) {
    if (id.compare(0, prefix.size(), prefix) != 0) {
        return false;
    }
    string digits = id.substr(prefix.size());
    if (!decimalDigits(digits, 16)) {
        return false;
    }
    number = stoull(digits);
    return number > 0;
}

bool validType(string type) {
    return type == "CLASS" || type == "STUDENT" || type == "TUTOR";
}

string prefixFor(string type) {
    if (type == "CLASS") {
        return "CTC";
    }
    if (type == "STUDENT") {
        return "CTS";
    }
    return "CTT";
}

int dateMonth(string date) {
    if (!Validator::isValidDate(date)) {
        return -1;
    }
    return stoi(date.substr(3, 2));
}

int dateYear(string date) {
    if (!Validator::isValidDate(date)) {
        return -1;
    }
    return stoi(date.substr(6, 4));
}

bool sumSafe(int64_t total, int64_t amount) {
    return amount >= 0 && total <= numeric_limits<int64_t>::max() - amount;
}

bool parseContract(vector<string>& columns, ContractRecord& record) {
    record.id = columns[1];
    record.type = columns[2];
    record.referenceId = columns[3];
    record.issuedDate = columns[4];
    record.active = columns[7] == "1";
    record.notes = columns[8];

    uint64_t number;
    return validType(record.type) && parsePositiveId(record.id, prefixFor(record.type), number) &&
           !record.referenceId.empty() && Validator::isValidDate(record.issuedDate) &&
           readAmount(columns[5], record.hourlyRate) && readAmount(columns[6], record.commission) &&
           (columns[7] == "0" || columns[7] == "1");
}

bool parsePayment(vector<string>& columns, PaymentRecord& payment) {
    payment.id = columns[1];
    payment.contractId = columns[2];
    payment.paidDate = columns[3];
    payment.notes = columns[5];

    uint64_t number;
    return parsePositiveId(payment.id, "PAY", number) && !payment.contractId.empty() &&
           Validator::isValidDate(payment.paidDate) && readAmount(columns[4], payment.amount) &&
           payment.amount > 0;
}

// Dòng C lưu hợp đồng, dòng P lưu một lần thu tiền của hợp đồng đó.
bool readRecords(Vector<ContractRecord>& contracts, Vector<PaymentRecord>& payments, string& error) {
    filesystem::path path(FileManager::dataPath("contracts.txt"));
    error_code fileError;
    if (!filesystem::exists(path, fileError)) {
        if (fileError) {
            error = "Không thể đọc contracts.txt.";
            return false;
        }
        return true;
    }

    ifstream input(path, ios::binary);
    if (!input) {
        error = "Không thể đọc contracts.txt.";
        return false;
    }

    set<string> contractIds;
    set<string> contractedClasses;
    set<string> paymentIds;
    string line;
    int lineNumber = 0;
    while (getline(input, line)) {
        ++lineNumber;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty() || line[0] == '#') {
            continue;
        }

        auto columns = fields(line);
        if (columns.size() == 9 && columns[0] == "C") {
            ContractRecord contract;
            if (!parseContract(columns, contract) || !contractIds.insert(contract.id).second) {
                error = "contracts.txt: hợp đồng không hợp lệ tại dòng " + to_string(lineNumber);
                return false;
            }
            if (contract.type == "CLASS" && !contractedClasses.insert(contract.referenceId).second) {
                error = "contracts.txt: lớp " + contract.referenceId + " có nhiều hơn một hợp đồng.";
                return false;
            }
            contracts.push_back(contract);
        } else if (columns.size() == 6 && columns[0] == "P") {
            PaymentRecord payment;
            if (!parsePayment(columns, payment) || !paymentIds.insert(payment.id).second) {
                error = "contracts.txt: thanh toán không hợp lệ tại dòng " + to_string(lineNumber);
                return false;
            }
            payments.push_back(payment);
        } else {
            error = "contracts.txt: không nhận diện được dòng " + to_string(lineNumber);
            return false;
        }
    }
    if (!input.eof()) {
        error = "contracts.txt: lỗi đọc file.";
        return false;
    }
    return true;
}

ContractRecord* findContract(Vector<ContractRecord>& contracts, string id) {
    for (auto& contract : contracts) {
        if (contract.id == id) {
            return &contract;
        }
    }
    return nullptr;
}

bool hasLink(Vector<ContractRecord>& contracts, string type, string id) {
    for (auto& contract : contracts) {
        if (contract.type == type && contract.referenceId == id) {
            return true;
        }
    }
    return false;
}

// Đọc xong toàn bộ tệp mới kiểm tra liên kết vì dòng P có thể đứng trước dòng C.
bool validPayments(Vector<ContractRecord>& contracts, Vector<PaymentRecord>& payments, string& error) {
    int64_t total = 0;
    for (auto& payment : payments) {
        auto* contract = findContract(contracts, payment.contractId);
        if (!contract) {
            error = "contracts.txt: thanh toán tham chiếu hợp đồng không tồn tại.";
            return false;
        }
        if (Validator::dateNumber(payment.paidDate) < Validator::dateNumber(contract->issuedDate)) {
            error = "contracts.txt: thanh toán xảy ra trước ngày lập hợp đồng.";
            return false;
        }
        if (!sumSafe(total, payment.amount)) {
            error = "Tổng thanh toán vượt miền giá trị hỗ trợ.";
            return false;
        }
        total += payment.amount;
    }

    // Mọi khoản thu đều dương nên tổng thu từng hợp đồng không thể vượt tổng thu toàn bộ.
    for (auto& contract : contracts) {
        int64_t paid = 0;
        for (auto& payment : payments) {
            if (payment.contractId == contract.id) {
                paid += payment.amount;
            }
        }
        if (paid > contract.commission) {
            error = "Thanh toán vượt phí hợp đồng.";
            return false;
        }
    }
    return true;
}

template <class PersonType>
bool hasPerson(Vector<PersonType*>& people, string id) {
    for (auto* person : people) {
        if (person && person->getPersonID() == id) {
            return true;
        }
    }
    return false;
}

} // namespace

ContractService::ContractService(Vector<Student*>& students, Vector<Tutor*>& tutors,
                                 Vector<TutoringClass*>& classes)
    : students_(students), tutors_(tutors), classes_(classes) {
    string error;
    reload(error);
}

bool ContractService::reload(string& error) {
    // Chỉ thay dữ liệu đang dùng khi toàn bộ tệp hợp lệ.
    loadOk_ = false;
    Vector<ContractRecord> contracts;
    Vector<PaymentRecord> payments;
    if (!readRecords(contracts, payments, error) || !validPayments(contracts, payments, error)) {
        return false;
    }
    for (auto& contract : contracts) {
        if (!referenceExists(contract)) {
            error = "contracts.txt: hợp đồng " + contract.id +
                    " tham chiếu đến đối tượng không tồn tại. Hãy phục hồi dữ liệu trước khi ghi.";
            return false;
        }
    }

    contracts_ = contracts;
    payments_ = payments;
    loadOk_ = true;
    return true;
}

bool ContractService::referenceExists(ContractRecord& record) {
    if (record.type == "STUDENT") {
        return hasPerson(students_, record.referenceId);
    }
    if (record.type == "TUTOR") {
        return hasPerson(tutors_, record.referenceId);
    }
    auto* lesson = findClass(record.referenceId);
    return lesson && hasPerson(students_, lesson->getStudentID()) &&
           hasPerson(tutors_, lesson->getTutorID());
}

TutoringClass* ContractService::findClass(string id) {
    for (TutoringClass* lesson : classes_) {
        if (lesson->getClassID() == id) {
            return lesson;
        }
    }
    return nullptr;
}

const ContractRecord* ContractService::find(string id) {
    return findContract(contracts_, id);
}

bool ContractService::hasReference(string type, string ref) {
    return hasLink(contracts_, type, ref);
}

bool ContractService::hasSavedReference(string type, string ref) {
    Vector<ContractRecord> contracts;
    Vector<PaymentRecord> payments;
    string error;
    // Nếu không đọc được tệp, chặn xóa để tránh làm mất liên kết với hợp đồng.
    if (!readRecords(contracts, payments, error) || !validPayments(contracts, payments, error)) {
        return true;
    }
    return hasLink(contracts, type, ref);
}

string ContractService::makeNextId(const Vector<ContractRecord>& records, string type) {
    string prefix = prefixFor(type);
    uint64_t maxNumber = 0, number;
    for (auto& record : records) {
        if (parsePositiveId(record.id, prefix, number) && number > maxNumber) {
            maxNumber = number;
        }
    }
    return prefix + to_string(maxNumber + 1);
}

string ContractService::makeNextPaymentId(const Vector<PaymentRecord>& records) {
    uint64_t maxNumber = 0, number;
    for (auto& record : records) {
        if (parsePositiveId(record.id, "PAY", number) && number > maxNumber) {
            maxNumber = number;
        }
    }
    return "PAY" + to_string(maxNumber + 1);
}

bool ContractService::validRecord(ContractRecord& record, string replacing, string& error) {
    if (!loadOk_) {
        error = "Dữ liệu hợp đồng chưa được đọc an toàn.";
        return false;
    }
    if (!validType(record.type) || record.referenceId.empty() ||
        !Validator::isValidDate(record.issuedDate) || record.hourlyRate < 0 || record.commission < 0 ||
        record.hourlyRate > maxAmount || record.commission > maxAmount) {
        error = "Loại, đối tượng, ngày lập hoặc phí hợp đồng không hợp lệ.";
        return false;
    }
    uint64_t num;
    if (!parsePositiveId(record.id, prefixFor(record.type), num)) {
        error = "Mã hợp đồng không đúng loại.";
        return false;
    }
    auto* old = find(record.id);
    if (!replacing.empty() && replacing != record.id) {
        error = "Không được đổi mã hợp đồng.";
        return false;
    }
    if (replacing.empty() && old) {
        error = "Mã hợp đồng đã tồn tại.";
        return false;
    }
    if (!replacing.empty() && !old) {
        error = "Không tìm thấy hợp đồng cần sửa.";
        return false;
    }
    if (!replacing.empty() && (old->type != record.type || old->referenceId != record.referenceId)) {
        error = "Không thể đổi đối tượng liên kết. Hãy lập hợp đồng mới.";
        return false;
    }
    if (old && !old->active) {
        error = "Hợp đồng đã hủy không thể sửa hoặc kích hoạt lại.";
        return false;
    }
    if (!record.active) {
        error = "Hãy dùng chức năng Hủy hiệu lực để hủy hợp đồng.";
        return false;
    }
    if (!referenceExists(record)) {
        error = "Không tìm thấy lớp, học sinh hoặc gia sư liên quan.";
        return false;
    }

    // Giữ nguyên ngày của dữ liệu cũ khi quản trị viên chỉ sửa phí hoặc ghi chú.
    bool dateChanged = !old || old->issuedDate != record.issuedDate;
    int issued = Validator::dateNumber(record.issuedDate);
    if (dateChanged && issued > Validator::localToday()) {
        error = "Ngày lập hợp đồng không được sau hôm nay.";
        return false;
    }
    if (record.type == "CLASS") {
        auto* lesson = findClass(record.referenceId);
        if (dateChanged && issued < Validator::dateNumber(lesson->getCreatedAt())) {
            error = "Ngày lập hợp đồng không được trước ngày tạo lớp " + lesson->getCreatedAt() + ".";
            return false;
        }
        // Lấy học phí lúc ghép lớp, kể cả khi gia sư đã đổi giá trên hồ sơ.
        if (record.hourlyRate != TextUtils::toLongLong(lesson->getRatePerHour(), -1)) {
            error = "Học phí theo giờ phải khớp với học phí của lớp.";
            return false;
        }
        for (auto& contract : contracts_) {
            if (contract.id != replacing && contract.type == "CLASS" &&
                contract.referenceId == record.referenceId) {
                error = "Lớp này đã có hợp đồng (kể cả hợp đồng đã hủy).";
                return false;
            }
        }
    }
    if (totalPaid(record.id) > record.commission) {
        error = "Phí mới thấp hơn tổng tiền đã thu.";
        return false;
    }
    for (auto& payment : payments_) {
        if (payment.contractId == record.id &&
            Validator::dateNumber(payment.paidDate) < issued) {
            error = "Ngày lập sau một khoản thanh toán đã ghi nhận.";
            return false;
        }
    }
    return true;
}

bool ContractService::persist(string& error) {
    if (!loadOk_) {
        error = "Không thể lưu: dữ liệu hợp đồng chưa được đọc đúng.";
        return false;
    }
    ostringstream out;
    out << "# TutorFlow contracts and payment history v1\n";
    for (auto& contract : contracts_) {
        out << "C|" << contract.id << '|' << contract.type << '|' << contract.referenceId << '|'
            << contract.issuedDate << '|' << contract.hourlyRate << '|' << contract.commission << '|'
            << (contract.active ? 1 : 0) << '|' << TextUtils::cleanField(contract.notes) << '\n';
    }
    for (auto& payment : payments_) {
        out << "P|" << payment.id << '|' << payment.contractId << '|' << payment.paidDate << '|'
            << payment.amount << '|' << TextUtils::cleanField(payment.notes) << '\n';
    }
    if (!FileManager::saveTextFile("contracts.txt", out.str())) {
        error = "Không thể ghi tệp hợp đồng. Đã hoàn tác các thay đổi.";
        return false;
    }
    return true;
}

bool ContractService::create(ContractRecord record, string& error) {
    if (record.id.empty()) {
        record.id = makeNextId(contracts_, record.type);
    }
    if (!validRecord(record, "", error)) {
        return false;
    }
    record.notes = TextUtils::cleanField(record.notes);
    contracts_.push_back(record);
    if (!persist(error)) {
        contracts_.pop_back();
        return false;
    }
    return true;
}

bool ContractService::update(string id, ContractRecord record, string& error) {
    if (!validRecord(record, id, error)) {
        return false;
    }
    for (auto& current : contracts_) {
        if (current.id == id) {
            ContractRecord old = current;
            record.notes = TextUtils::cleanField(record.notes);
            current = record;
            if (!persist(error)) {
                current = old;
                return false;
            }
            return true;
        }
    }
    error = "Không tìm thấy hợp đồng.";
    return false;
}

bool ContractService::remove(string id, string& error) {
    if (!loadOk_) {
        error = "Không thể xóa khi dữ liệu bị lỗi.";
        return false;
    }
    for (auto& payment : payments_) {
        if (payment.contractId == id) {
            error = "Hợp đồng đã có thanh toán. Hãy hủy hợp đồng để giữ lịch sử, không được xóa.";
            return false;
        }
    }
    for (size_t i = 0; i < contracts_.size(); ++i) {
        if (contracts_[i].id == id) {
            Vector<ContractRecord> originalOrder = contracts_;
            contracts_.erase(i);
            if (!persist(error)) {
                contracts_ = originalOrder;
                return false;
            }
            return true;
        }
    }
    error = "Không tìm thấy hợp đồng.";
    return false;
}

bool ContractService::cancel(string id, string& error) {
    auto* contract = findContract(contracts_, id);
    if (!contract || !contract->active) {
        error = "Hợp đồng không tồn tại hoặc đã hủy.";
        return false;
    }

    // Hủy hiệu lực chỉ ngừng thu thêm. Các khoản đã thu vẫn tính vào doanh thu.
    contract->active = false;
    if (!persist(error)) {
        contract->active = true;
        return false;
    }
    return true;
}

bool ContractService::addPayment(PaymentRecord payment, string& error) {
    if (!loadOk_) {
        error = "Không thể thanh toán khi dữ liệu bị lỗi.";
        return false;
    }
    auto* record = find(payment.contractId);
    if (!record || !record->active) {
        error = "Hợp đồng không tồn tại hoặc đã hủy.";
        return false;
    }
    int paidOn = Validator::dateNumber(payment.paidDate);
    if (paidOn < Validator::dateNumber(record->issuedDate) || paidOn > Validator::localToday()) {
        error = "Ngày thanh toán phải từ ngày lập hợp đồng đến hôm nay.";
        return false;
    }
    if (payment.amount <= 0 || payment.amount > outstanding(record->id) ||
        !sumSafe(totalRevenue(), payment.amount)) {
        error = "Số tiền không hợp lệ hoặc vượt phí còn phải thu.";
        return false;
    }
    if (payment.id.empty()) {
        payment.id = makeNextPaymentId(payments_);
    }
    uint64_t number;
    if (!parsePositiveId(payment.id, "PAY", number)) {
        error = "Mã thanh toán không hợp lệ.";
        return false;
    }
    for (auto& existing : payments_) {
        if (existing.id == payment.id) {
            error = "Mã thanh toán đã tồn tại.";
            return false;
        }
    }
    payment.notes = TextUtils::cleanField(payment.notes);
    payments_.push_back(payment);
    if (!persist(error)) {
        payments_.pop_back();
        return false;
    }
    return true;
}

int64_t ContractService::totalPaid(string id) {
    int64_t result = 0;
    for (auto& payment : payments_) {
        if (payment.contractId == id) {
            result += payment.amount;
        }
    }
    return result;
}

int64_t ContractService::outstanding(string id) {
    auto* contract = find(id);
    if (!contract || !contract->active) {
        return 0;
    }
    return contract->commission - totalPaid(id);
}

int64_t ContractService::totalRevenue() {
    int64_t result = 0;
    for (auto& payment : payments_) {
        result += payment.amount;
    }
    return result;
}

int64_t ContractService::revenueByMonth(int year, int month) {
    int64_t result = 0;
    for (auto& payment : payments_) {
        if (dateYear(payment.paidDate) == year && dateMonth(payment.paidDate) == month) {
            result += payment.amount;
        }
    }
    return result;
}
