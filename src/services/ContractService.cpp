#include "ContractService.h"

#include "ClassService.h"
#include "FileManager.h"
#include "TextUtils.h"
#include "Trash.h"
#include "Validator.h"

#include <ctime>
#include <limits>
#include <map>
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
    if (columns.size() == 10) {
        if (record.type != "CLASS" || record.active ||
            (columns[9] != "CLASS" && columns[9] != "MANUAL")) return false;
        record.canceledWithClass = columns[9] == "CLASS";
    }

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
    if (columns.size() == 9) {
        payment.voidedDate = columns[7];
        payment.voidReason = TextUtils::trim(columns[8]);
        if (columns[6] != "VOID" || payment.voidReason.empty() ||
            !Validator::isValidDate(payment.voidedDate) ||
            Validator::compareDates(payment.voidedDate, payment.paidDate) < 0) return false;
    }

    uint64_t number;
    return parsePositiveId(payment.id, "PAY", number) && !payment.contractId.empty() &&
           Validator::isValidDate(payment.paidDate) && readAmount(columns[4], payment.amount) &&
           payment.amount > 0;
}

// Với hợp đồng lớp, trạng thái lớp là căn cứ duy nhất, kể cả dữ liệu MANUAL cũ.
bool syncClassStatus(ContractRecord& contract, bool open) {
    if (contract.active == open && contract.canceledWithClass == !open) return false;
    contract.active = open;
    contract.canceledWithClass = !open;
    return true;
}

bool readRecords(Vector<ContractRecord>& contracts, Vector<ContractRecord>& deleted,
                 Vector<PaymentRecord>& payments, string& error, string* source = nullptr) {
    string text;
    if (!FileManager::readContractFile(text, error)) return false;
    istringstream input(text);
    if (source) *source = move(text);
    set<string> contractIds;
    set<string> contractedClasses;
    set<string> paymentIds;
    string line;
    int lineNumber = 0;
    while (getline(input, line)) {
        ++lineNumber;
        // Tệp UTF-8 do trình soạn thảo Windows lưu có thể có BOM trước dòng đầu.
        // loadedContent_ vẫn giữ đủ byte gốc để nhận ra thay đổi từ bên ngoài.
        if (lineNumber == 1 && line.rfind("\xEF\xBB\xBF", 0) == 0) line.erase(0, 3);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line.empty() || line[0] == '#') {
            continue;
        }

        bool inTrash = Trash::stripMarker(line);
        auto columns = fields(line);
        if ((columns.size() == 9 || columns.size() == 10) && columns[0] == "C") {
            ContractRecord contract;
            if (!parseContract(columns, contract) || !contractIds.insert(contract.id).second) {
                error = "contracts.txt: hợp đồng không hợp lệ tại dòng " + to_string(lineNumber);
                return false;
            }
            if (!inTrash && contract.type == "CLASS" &&
                !contractedClasses.insert(contract.referenceId).second) {
                error = "contracts.txt: lớp " + contract.referenceId + " có nhiều hơn một hợp đồng.";
                return false;
            }
            (inTrash ? deleted : contracts).push_back(contract);
        } else if (!inTrash && (columns.size() == 6 || columns.size() == 9) && columns[0] == "P") {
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
            error = "contracts.txt: thanh toán tham chiếu hợp đồng không tồn tại hoặc đã bị xóa.";
            return false;
        }
        if (payment.isVoided()) continue;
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
            if (payment.contractId == contract.id && !payment.isVoided()) {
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
    Vector<ContractRecord> deleted;
    Vector<PaymentRecord> payments;
    if (!readRecords(contracts, deleted, payments, error, &loadedContent_) ||
        !validPayments(contracts, payments, error)) {
        return false;
    }
    // Khi mở khóa, ClassService đã thêm lớp vào danh sách đang mở trong bộ nhớ.
    // Chỉ tìm trên đĩa nếu lớp không có trong danh sách đó.
    optional<map<string, int64_t>> lockedRates;
    auto lockedRate = [&](const string& classId) -> optional<int64_t> {
        if (!lockedRates) {
            lockedRates.emplace();
            auto locked = FileManager::lockedClasses();
            const auto broken = ClassService(students_, tutors_, classes_).brokenLockedClassIds(locked);
            for (auto& lesson : locked) {
                if (broken.count(lesson.getClassID())) continue;
                lockedRates->emplace(lesson.getClassID(), TextUtils::toLongLong(lesson.getRatePerHour(), -1));
            }
        }
        auto it = lockedRates->find(classId);
        if (it == lockedRates->end()) return nullopt;
        return it->second;
    };
    // Kể cả phiếu đã hủy cũng là lịch sử thu tiền. Đối chiếu trước khi đổi mã hợp đồng cũ.
    set<string> withReceipts;
    for (const auto& payment : payments) withReceipts.insert(payment.contractId);
    bool needsClassSync = false;
    for (auto& contract : contracts) {
        if (contract.type == "CLASS") {
            // Kiểm tra cả hợp đồng đã có sẵn trước khi cho thu tiền hoặc in.
            auto* lesson = findClass(contract.referenceId);
            const auto rate = lesson ? optional<int64_t>(TextUtils::toLongLong(lesson->getRatePerHour(), -1))
                                     : lockedRate(contract.referenceId);
            if (rate && contract.hourlyRate != *rate) {
                error = "contracts.txt: học phí theo giờ của hợp đồng " + contract.id +
                        " không khớp với lớp " + contract.referenceId + ".";
                return false;
            }
            // Đồng bộ ngay để danh sách và thống kê dùng cùng trạng thái. Chỉ ghi khi
            // toàn bộ liên kết đã hợp lệ và dữ liệu gốc vẫn chưa bị thay đổi.
            if (rate && syncClassStatus(contract, lesson != nullptr)) needsClassSync = true;
            const auto fee = classServiceFee(contract.hourlyRate);
            if (rate && !withReceipts.count(contract.id) && contract.commission != fee) {
                contract.commission = fee;
                needsClassSync = true;
            }
            if (!lesson && rate) continue;
        }
        if (referenceExists(contract)) continue;
        error = "contracts.txt: hợp đồng " + contract.id +
                " tham chiếu đến đối tượng không tồn tại. Hãy phục hồi dữ liệu trước khi ghi.";
        return false;
    }

    contracts_ = contracts;
    deletedContracts_ = deleted;
    payments_ = payments;
    needsClassSync_ = needsClassSync;
    loadOk_ = true;
    return true;
}

bool ContractService::referenceExists(const ContractRecord& record) {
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

// Giữ chỗ cả mã trong hợp đồng lưu trữ để hồ sơ mới không nhận nhầm lịch sử cũ.
bool ContractService::collectReferenceIds(const string& type, Vector<string>& ids) {
    Vector<ContractRecord> contracts, deleted;
    Vector<PaymentRecord> payments;
    string error;
    if (!readRecords(contracts, deleted, payments, error)) return false;
    for (auto* list : {&contracts, &deleted}) {
        for (const auto& contract : *list) {
            if (contract.type == type) ids.push_back(contract.referenceId);
        }
    }
    return true;
}

bool ContractService::hasSavedReference(string type, string ref) {
    Vector<ContractRecord> contracts;
    Vector<ContractRecord> deleted;
    Vector<PaymentRecord> payments;
    string error;
    // Nếu không đọc được tệp, chặn xóa để tránh làm mất liên kết với hợp đồng.
    if (!readRecords(contracts, deleted, payments, error) || !validPayments(contracts, payments, error)) {
        return true;
    }
    return hasLink(contracts, type, ref);
}

string ContractService::classContractId(const string& classId) {
    uint64_t number;
    if (!parsePositiveId(classId, "LH", number)) return {};
    return "CTC" + to_string(number);
}

static string nextContractId(const Vector<ContractRecord>& records, const Vector<ContractRecord>& deleted,
                             string type) {
    if (type == "CLASS") return {};
    string prefix = prefixFor(type);
    uint64_t maxNumber = 0, number;
    for (auto* list : {&records, &deleted}) {
        for (auto& record : *list) {
            if (parsePositiveId(record.id, prefix, number) && number > maxNumber) {
                maxNumber = number;
            }
        }
    }
    return prefix + to_string(maxNumber + 1);
}

string ContractService::nextId(string type) const {
    return nextContractId(contracts_, deletedContracts_, type);
}

string ContractService::makeNextId(const Vector<ContractRecord>& records, string type) {
    // Lời gọi tĩnh chỉ nhận danh sách đang dùng nên cần đọc thêm các mã đã lưu trữ.
    Vector<ContractRecord> saved, deleted;
    Vector<PaymentRecord> payments;
    string error;
    if (!readRecords(saved, deleted, payments, error) || !validPayments(saved, payments, error)) {
        return {};
    }
    return nextContractId(records, deleted, type);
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

bool ContractService::validRecord(ContractRecord& record, string replacing, string& error, bool restoring,
                                  TutoringClass* lockedClass) {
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
    if (record.type == "CLASS" && record.id != classContractId(record.referenceId)) {
        error = "Số hợp đồng phải trùng với số lớp " + record.referenceId + ".";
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
    if (!restoring && findContract(deletedContracts_, record.id)) {
        error = "Mã hợp đồng này đã được sử dụng trong dữ liệu cũ.";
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
    if (old && !old->active && !restoring) {
        error = "Không thể chỉnh sửa hợp đồng đã hủy.";
        return false;
    }
    if (record.canceledWithClass && (record.active || record.type != "CLASS")) {
        error = "Trạng thái hủy theo lớp không hợp lệ.";
        return false;
    }
    if (lockedClass) {
        // Hồ sơ cũ của một lớp đã khóa có thể không còn trong danh sách đang dùng.
        if (record.type != "CLASS" || record.active || record.referenceId != lockedClass->getClassID()) {
            error = "Hợp đồng không khớp với lớp đã khóa.";
            return false;
        }
    } else if (!record.active && !restoring) {
        error = record.type == "CLASS"
            ? "Hợp đồng tự ngừng hiệu lực khi bạn khóa lớp trong mục Lớp học."
            : "Không thể thay đổi hiệu lực khi chỉnh sửa hợp đồng.";
        return false;
    }
    if (!lockedClass && !referenceExists(record)) {
        error = restoring ? "Cần có hồ sơ và lớp liên quan trước khi khôi phục hợp đồng."
                          : "Không tìm thấy lớp, học sinh hoặc gia sư liên quan.";
        return false;
    }

    // Giữ nguyên ngày của dữ liệu cũ khi quản trị viên chỉ sửa ghi chú.
    bool dateChanged = !old || old->issuedDate != record.issuedDate;
    int issued = Validator::dateNumber(record.issuedDate);
    if (dateChanged && issued > Validator::localToday()) {
        error = "Ngày lập hợp đồng không được sau hôm nay.";
        return false;
    }
    if (record.type == "CLASS") {
        auto* lesson = lockedClass ? lockedClass : findClass(record.referenceId);
        if (dateChanged && issued < Validator::dateNumber(lesson->getCreatedAt())) {
            error = "Ngày lập hợp đồng không được trước ngày tạo lớp " + lesson->getCreatedAt() + ".";
            return false;
        }
        // Lấy học phí lúc ghép lớp, kể cả khi gia sư đã đổi giá trên hồ sơ.
        if (record.hourlyRate != TextUtils::toLongLong(lesson->getRatePerHour(), -1)) {
            error = "Học phí theo giờ phải khớp với học phí của lớp.";
            return false;
        }
        if (old && record.commission != old->commission) {
            error = "Phí dịch vụ của hợp đồng lớp là cố định, không thể chỉnh sửa.";
            return false;
        }
        // Hợp đồng tạo mới hoặc lấy lại từ thùng rác đều chưa từng có phiếu thu.
        if (!old) record.commission = classServiceFee(record.hourlyRate);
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
        if (!payment.isVoided() && payment.contractId == record.id &&
            Validator::dateNumber(payment.paidDate) < issued) {
            error = "Ngày lập sau một khoản thanh toán đã ghi nhận.";
            return false;
        }
    }
    return true;
}

const ContractRecord* ContractService::forClass(const string& classId, bool includeTrash) const {
    for (const auto& contract : contracts_) {
        if (contract.type == "CLASS" && contract.referenceId == classId) return &contract;
    }
    if (includeTrash) {
        for (const auto& contract : deletedContracts_) {
            if (contract.type == "CLASS" && contract.referenceId == classId) return &contract;
        }
    }
    return nullptr;
}

// Kiểm tra cả hợp đồng lưu trữ. Cùng một quy tắc cho đồng bộ, thu tiền và sửa sổ.
static bool planClassContractIds(const Vector<ContractRecord>& active,
                                 const Vector<ContractRecord>& archived,
                                 map<string, string>& renames, string& error) {
    set<string> targets;
    for (const auto* records : {&active, &archived}) {
        for (const auto& record : *records) {
            if (record.type != "CLASS") continue;
            const string target = ContractService::classContractId(record.referenceId);
            if (target.empty()) {
                error = "Mã lớp không hợp lệ trong hợp đồng " + record.id + ".";
                return false;
            }
            if (!targets.insert(target).second) {
                error = "Nhiều hợp đồng cùng mang số " + target +
                        " sau khi đồng bộ. Hãy kiểm tra cả hợp đồng đã lưu trữ.";
                return false;
            }
            if (record.id != target) renames.emplace(record.id, target);
        }
    }
    return true;
}

string ContractService::writeBlockReason() const {
    string error;
    if (!checkCurrent(error)) return error;
    map<string, string> renames;
    if (!planClassContractIds(contracts_, deletedContracts_, renames, error)) return error;
    if (!renames.empty()) return "Cần đồng bộ mã hợp đồng lớp trước khi ghi sổ.";
    return {};
}

// Dữ liệu cũ cấp số hợp đồng độc lập. Đổi trên bản sao để có thể hoàn tác cả sổ thu.
bool ContractService::alignClassContractIds(bool& changed, string& error) {
    changed = false;
    if (!loadOk_) {
        error = "Không đọc được dữ liệu hợp đồng. Hãy kiểm tra contracts.txt.";
        return false;
    }
    map<string, string> renames;
    if (!planClassContractIds(contracts_, deletedContracts_, renames, error)) return false;
    if (renames.empty()) return true;
    for (auto* records : {&contracts_, &deletedContracts_}) {
        for (auto& record : *records) {
            auto it = renames.find(record.id);
            if (it != renames.end()) record.id = it->second;
        }
    }
    // Tra đúng một lần theo mã ban đầu, kể cả khi hai hợp đồng đổi chỗ cho nhau.
    for (auto& payment : payments_) {
        auto it = renames.find(payment.contractId);
        if (it != renames.end()) payment.contractId = it->second;
    }
    changed = true;
    return validPayments(contracts_, payments_, error);
}

ContractRecord* ContractService::attachClassContract(const string& classId, string& error,
                                                      TutoringClass* lockedClass) {
    auto* lesson = lockedClass ? lockedClass : findClass(classId);
    if (!loadOk_ || !lesson) {
        error = "Không thể kiểm tra dữ liệu hợp đồng của lớp " + classId + ".";
        return nullptr;
    }
    for (auto& record : contracts_) {
        if (record.type != "CLASS" || record.referenceId != classId) continue;
        syncClassStatus(record, lockedClass == nullptr);
        if (!validRecord(record, record.id, error, true, lockedClass)) return nullptr;
        return &record;
    }

    // Các phiên bản trước cho phép xóa riêng hợp đồng lớp chưa có khoản thu.
    size_t archived = deletedContracts_.size();
    for (size_t i = 0; i < deletedContracts_.size(); ++i) {
        const auto& record = deletedContracts_[i];
        if (record.type != "CLASS" || record.referenceId != classId) continue;
        if (archived != deletedContracts_.size()) {
            error = "Có nhiều hợp đồng cũ của lớp " + classId + ". Cần kiểm tra lại mã hợp đồng.";
            return nullptr;
        }
        archived = i;
    }
    const bool fromTrash = archived < deletedContracts_.size();
    ContractRecord record;
    if (fromTrash) {
        record = deletedContracts_[archived];
    } else {
        record.id = classContractId(classId);
        record.type = "CLASS";
        record.referenceId = classId;
        record.issuedDate = lesson->getCreatedAt();
        record.hourlyRate = TextUtils::toLongLong(lesson->getRatePerHour(), -1);
    }
    syncClassStatus(record, lockedClass == nullptr);
    if (!validRecord(record, "", error, fromTrash, lockedClass)) return nullptr;
    if (fromTrash) deletedContracts_.erase(archived);
    contracts_.push_back(move(record));
    return &contracts_[contracts_.size() - 1];
}

// Đổi mã trước khi bổ sung lớp thiếu hợp đồng để giải phóng các số đang bị dùng nhầm.
bool ContractService::ensureClassContracts(string& error) {
    ContractService draft(*this);
    bool changed;
    if (!draft.alignClassContractIds(changed, error)) return false;
    auto locked = FileManager::lockedClasses();
    if (!FileManager::storageError().empty() || !FileManager::recoveryError().empty()) {
        error = "Không thể đọc đầy đủ dữ liệu lớp để đồng bộ hợp đồng.";
        return false;
    }
    ClassService service(students_, tutors_, classes_);
    const auto broken = service.brokenLockedClassIds(locked);
    if (!broken.empty()) {
        error = "Lớp đã khóa " + *broken.begin() + " thiếu hồ sơ học sinh hoặc gia sư. Hãy khôi phục hồ sơ trước khi đồng bộ.";
        return false;
    }
    optional<map<string, string>> conflicts;
    for (auto* lesson : classes_) {
        const string id = lesson->getClassID();
        const auto* saved = draft.forClass(id);
        if (saved && saved->active) continue;
        // Giữ hợp đồng cũ để đối chiếu. Chỉ chặn tự lập mới cho lớp đang xung đột.
        if (!draft.forClass(id, true)) {
            if (!conflicts)
                conflicts = service.blockingClassWarnings();
            const auto issue = conflicts->find(id);
            if (issue != conflicts->end()) {
                error = "Chưa thể lập hợp đồng cho lớp " + id + ". " + issue->second;
                return false;
            }
        }
        if (!draft.attachClassContract(id, error)) return false;
        changed = true;
    }
    // Lớp khóa vẫn có hợp đồng để tra cứu phí và phiếu thu, kể cả khi phiên bản cũ
    // đã xóa riêng hợp đồng hoặc chưa tạo hợp đồng cho lớp này.
    for (auto& lesson : locked) {
        const string id = lesson.getClassID();
        if (findClass(id)) {
            error = "Lớp " + id + " có trong cả danh sách đang dùng và danh sách đã khóa.";
            return false;
        }
        const auto* saved = draft.forClass(id);
        if (saved && !saved->active) continue;
        if (!draft.attachClassContract(id, error, &lesson)) return false;
        changed = true;
    }
    if (!changed && !needsClassSync_) return checkCurrent(error);
    if (!draft.persist(error)) return false;
    contracts_ = move(draft.contracts_);
    deletedContracts_ = move(draft.deletedContracts_);
    payments_ = move(draft.payments_);
    loadedContent_ = move(draft.loadedContent_);
    needsClassSync_ = false;
    return true;
}

bool ContractService::prepareClassContract(const string& classId, bool restoring,
                                           optional<string>& content, string& error) const {
    content.reset();
    if (!checkCurrent(error)) return false;
    if (!restoring && forClass(classId, true)) {
        error = "Mã lớp " + classId + " đã gắn với một hợp đồng.";
        return false;
    }
    ContractService draft(*this);
    bool renumbered;
    if (!draft.alignClassContractIds(renumbered, error)) return false;
    if (!draft.attachClassContract(classId, error)) return false;
    content = draft.serialize();
    return true;
}

bool ContractService::prepareClassCancellation(const string& classId, optional<string>& content,
                                                string& error) const {
    content.reset();
    if (!checkCurrent(error)) return false;
    ContractService draft(*this);
    bool renumbered;
    if (!draft.alignClassContractIds(renumbered, error)) return false;
    auto* contract = draft.attachClassContract(classId, error);
    if (!contract) return false;
    syncClassStatus(*contract, false);
    content = draft.serialize();
    return true;
}

string ContractService::serialize() const {
    ostringstream out;
    out << "# TutorFlow contracts and payment history v2\n";
    auto writeContract = [&](const ContractRecord& contract) {
        out << "C|" << contract.id << '|' << contract.type << '|' << contract.referenceId << '|'
            << contract.issuedDate << '|' << contract.hourlyRate << '|' << contract.commission << '|'
            << (contract.active ? 1 : 0) << '|' << TextUtils::cleanField(contract.notes);
        if (contract.type == "CLASS" && !contract.active)
            out << (contract.canceledWithClass ? "|CLASS" : "|MANUAL");
        out << '\n';
    };
    for (auto& contract : contracts_) {
        writeContract(contract);
    }
    for (auto& contract : deletedContracts_) {
        out << Trash::prefix;
        writeContract(contract);
    }
    for (auto& payment : payments_) {
        out << "P|" << payment.id << '|' << payment.contractId << '|' << payment.paidDate << '|'
            << payment.amount << '|' << TextUtils::cleanField(payment.notes);
        if (payment.isVoided())
            out << "|VOID|" << payment.voidedDate << '|' << TextUtils::cleanField(payment.voidReason);
        out << '\n';
    }
    return out.str();
}

bool ContractService::checkCurrent(string& error) const {
    if (!loadOk_) {
        error = "Không thể lưu: dữ liệu hợp đồng chưa được đọc đúng.";
        return false;
    }
    // Một lần tạo, khóa hoặc mở khóa lớp có thể đã ghi hợp đồng qua ClassService.
    string current;
    if (!FileManager::readContractFile(current, error)) return false;
    if (!FileManager::storageError().empty()) {
        error = FileManager::storageError();
        return false;
    }
    if (current != loadedContent_) {
        error = "Dữ liệu hợp đồng đã thay đổi. Hãy tải lại danh sách trước khi ghi.";
        return false;
    }
    return true;
}

bool ContractService::persist(string& error) {
    error = writeBlockReason();
    if (!error.empty()) return false;
    for (const auto& contract : contracts_) {
        if (contract.active && !referenceExists(contract)) {
            error = "Hồ sơ hoặc lớp đã thay đổi. Hãy tải lại danh sách hợp đồng trước khi ghi.";
            return false;
        }
    }
    string content = serialize();
    if (!FileManager::saveTextFile("contracts.txt", content)) {
        error = FileManager::storageError();
        if (error.empty()) error = "Không thể ghi tệp hợp đồng. Đã hoàn tác các thay đổi.";
        return false;
    }
    loadedContent_ = move(content);
    needsClassSync_ = false;
    return true;
}

bool ContractService::create(ContractRecord record, string& error) {
    if (record.id.empty()) {
        record.id = record.type == "CLASS" ? classContractId(record.referenceId) : nextId(record.type);
    }
    if (record.type == "CLASS" && !forClass(record.referenceId) && forClass(record.referenceId, true)) {
        error = "Lớp này đã có hợp đồng cũ. Hãy đồng bộ hợp đồng trước khi tiếp tục.";
        return false;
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

bool ContractService::moveContract(Vector<ContractRecord>& from, size_t index,
                                   Vector<ContractRecord>& to, string& error) {
    Vector<ContractRecord> originalOrder = from;
    to.push_back(from[index]);
    from.erase(index);
    if (!persist(error)) {
        to.pop_back();
        from = originalOrder;
        return false;
    }
    return true;
}

bool ContractService::remove(string id, string& error) {
    if (!loadOk_) {
        error = "Không thể xóa khi dữ liệu bị lỗi.";
        return false;
    }
    if (hasPaymentHistory(id)) {
        error = "Hợp đồng có lịch sử phiếu thu nên phải được giữ lại để đối chiếu.";
        return false;
    }
    for (size_t i = 0; i < contracts_.size(); ++i) {
        if (contracts_[i].id == id) {
            if (contracts_[i].type == "CLASS") {
                error = "Hợp đồng gắn với lớp học và tự ngừng hiệu lực khi bạn khóa lớp.";
                return false;
            }
            return moveContract(contracts_, i, deletedContracts_, error);
        }
    }
    error = "Không tìm thấy hợp đồng.";
    return false;
}

bool ContractService::restore(string id, string& error) {
    if (!loadOk_) {
        error = "Không thể khôi phục khi dữ liệu hợp đồng bị lỗi.";
        return false;
    }
    for (size_t i = 0; i < deletedContracts_.size(); ++i) {
        auto& record = deletedContracts_[i];
        if (record.id != id) continue;
        if (record.type == "CLASS") {
            error = "Hợp đồng lớp học được khôi phục cùng lớp.";
            return false;
        }
        if (!validRecord(record, "", error, true)) return false;
        return moveContract(deletedContracts_, i, contracts_, error);
    }
    error = "Không tìm thấy hợp đồng đã lưu trữ.";
    return false;
}

bool ContractService::cancel(string id, string& error) {
    auto* contract = findContract(contracts_, id);
    if (!contract || !contract->active) {
        error = "Hợp đồng không tồn tại hoặc đã hủy.";
        return false;
    }

    if (contract->type == "CLASS") {
        error = "Hãy khóa lớp để hủy hợp đồng tương ứng.";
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
    if (payment.isVoided() || !payment.voidReason.empty()) {
        error = "Phiếu thu mới không thể có thông tin hủy.";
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

bool ContractService::voidPayment(string paymentId, string reason, string& error) {
    reason = TextUtils::trim(TextUtils::cleanField(reason));
    if (reason.empty()) {
        error = "Hãy nhập lý do hủy phiếu thu.";
        return false;
    }
    for (auto& payment : payments_) {
        if (payment.id != paymentId) continue;
        if (payment.isVoided()) {
            error = "Phiếu thu này đã bị hủy.";
            return false;
        }
        auto now = time(nullptr);
        auto* today = localtime(&now);
        char date[11]{};
        if (!today || !strftime(date, sizeof date, "%d/%m/%Y", today) ||
            Validator::compareDates(date, payment.paidDate) < 0) {
            error = "Ngày hủy không được trước ngày thu. Hãy kiểm tra ngày trên máy.";
            return false;
        }
        // Giữ nguyên chứng từ và liên kết kể cả khi hợp đồng đã hủy hiệu lực.
        payment.voidedDate = date;
        payment.voidReason = reason;
        if (persist(error)) return true;
        payment.voidedDate.clear();
        payment.voidReason.clear();
        return false;
    }
    error = "Không tìm thấy phiếu thu.";
    return false;
}

bool ContractService::hasPaymentHistory(const string& contractId) const {
    for (const auto& payment : payments_) {
        if (payment.contractId == contractId) return true;
    }
    return false;
}

int64_t ContractService::totalPaid(string id) {
    int64_t result = 0;
    for (auto& payment : payments_) {
        if (!payment.isVoided() && payment.contractId == id) {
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
        if (!payment.isVoided()) result += payment.amount;
    }
    return result;
}

int64_t ContractService::revenueByMonth(int year, int month) {
    int64_t result = 0;
    for (auto& payment : payments_) {
        if (!payment.isVoided() && dateYear(payment.paidDate) == year && dateMonth(payment.paidDate) == month) {
            result += payment.amount;
        }
    }
    return result;
}
