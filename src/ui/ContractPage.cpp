#include "ContractPage.h"

#include "FileManager.h"
#include "ManagementUi.h"
#include "ScheduleEditor.h"
#include "TextUtils.h"
#include "UiFeedback.h"

#include <QDateEdit>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QSaveFile>
#include <QScreen>
#include <QTextBrowser>
#include <QFormLayout>
#include <QHeaderView>
#include <QLocale>
#include <QMessageBox>
#include <QPageSize>
#include <QPdfWriter>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSignalBlocker>
#include <set>
#include <QStyle>
#include <QTextDocument>
#include <QVBoxLayout>
#include <limits>

using namespace std;
using namespace ManagementUi;

namespace {
QString value(string s) { return QString::fromStdString(s); }
QString money(int64_t n) { return QLocale(QLocale::Vietnamese, QLocale::Vietnam).toString(qlonglong(n)) + " đ"; }
constexpr auto dateFormat = "dd/MM/yyyy";
constexpr int64_t maxAmount = ContractService::maxAmount;
const QStringList states = {"Tất cả", CONTRACT_ACTIVE, CONTRACT_CANCELLED};

QString contractType(const ContractRecord& record) {
    if (record.type == "STUDENT") return "Học sinh";
    if (record.type == "TUTOR") return "Gia sư";
    return "Lớp học";
}

QString contractTitle(const ContractRecord& record) {
    return record.type == "CLASS" ? QString("Hợp đồng lớp học")
                                  : "Hợp đồng riêng · " + contractType(record);
}

QString classFeeText(const ContractRecord& record) {
    auto text = money(record.commission);
    // Chỉ giải thích cách tính khi khớp với mức phí đã ghi trên hợp đồng.
    if (record.hourlyRate > 0 && record.commission == ContractService::classServiceFee(record.hourlyRate))
        text += " (2 × " + money(record.hourlyRate) + ")";
    return text;
}

TutoringClass* findClass(Vector<TutoringClass*>& classes, string id) {
    for (auto* item : classes) if (item->getClassID() == id) return item;
    return nullptr;
}

template<class PersonType>
QString personLabel(Vector<PersonType*>& people, string id) {
    for (auto* p : people)
        if (p->getPersonID() == id) return value(id) + " · " + value(p->getFullName());
    return {};
}

QWidget* validityBadge(bool active) {
    return active ? pillBadge(states[1], "#D9F7EC", "#17896B", true)
                  : pillBadge(states[2], "#FEE2E2", "#BE3246", true);
}

QWidget* cell(QString first, QString second, QString color = TEXT_MAIN, int* amountWidth = nullptr) {
    auto* widget = new QWidget;
    auto* box = new QVBoxLayout(widget);
    box->setContentsMargins(6, 3, 4, 3);
    box->setSpacing(3);
    box->addStretch();
    auto addLine = [&](QString text, int size, bool bold, QString ink) {
        auto* line = label(text, size, bold, ink);
        line->setWordWrap(!amountWidth);
        box->addWidget(line);
    };
    addLine(first, 12, true, color);
    if (!second.isEmpty()) addLine(second, 11, false, TEXT_SUBTLE);
    box->addStretch();
    // Mỗi số tiền nằm trọn trên một dòng. Bảng có thêm 6 px đệm mỗi bên ô.
    if (amountWidth) *amountWidth = qMax(*amountWidth, widget->sizeHint().width() + 12);
    return widget;
}

QString editStyle() {
    return "QDialog { background:#F4F7FF; } QLabel { color:#243962; font-size:13px; } "
           "QLineEdit,QComboBox,QDateEdit { background:white; color:#153568; font-size:13px; border:1px solid #CFDBEF; "
           "border-radius:7px; padding:8px; min-height:20px; } "
           "QLineEdit[invalid=\"true\"] {border:1px solid #C3314B;background:#FFF2F2;} "
           "QLineEdit:read-only,QComboBox:disabled {color:#4A587F;background:#E6EEFF;} "
           "QDialogButtonBox QPushButton { background:#2F6BFF;color:white;border-radius:8px;padding:9px 16px; } "
           "QDialogButtonBox QPushButton:disabled {background:#CBD5EA;color:#516A9B;}";
}

QDateEdit* dateField(QDialog& dialog, QString name, QDate initial) {
    auto* field = new QDateEdit(&dialog);
    field->setObjectName(name);
    field->setDateRange(QDate(1900, 1, 1), qMax(initial, QDate::currentDate()));
    field->setCalendarPopup(true);
    field->setDisplayFormat(dateFormat);
    field->setLocale(QLocale(QLocale::Vietnamese, QLocale::Vietnam));
    field->setDate(initial);
    return field;
}

QLineEdit* amountField(QDialog& dialog, QString name, int64_t initial) {
    auto* field = new QLineEdit(QString::number(initial), &dialog);
    field->setObjectName(name);
    // Không cắt số tiền được dán vào thành một khoản thu khác.
    field->setInputMethodHints(Qt::ImhDigitsOnly);
    return field;
}

bool setContractInputError(QLineEdit* field, QLabel* hint, int64_t minAmount, int64_t maxValue) {
    static const QRegularExpression digits("\\A[0-9]{1,18}\\z");
    const bool numeric = digits.match(field->text()).hasMatch();
    const auto amount = numeric ? field->text().toLongLong() : 0;
    const bool valid = numeric && amount >= minAmount && amount <= maxValue;
    field->setProperty("invalid", !valid);
    field->style()->unpolish(field);
    field->style()->polish(field);
    hint->setStyleSheet(valid ? "color:#516A9B;" : "color:#C3314B;");
    if (valid) hint->setText(money(amount));
    else if (!field->text().isEmpty() && !numeric)
        hint->setText("Nhập tối đa 18 chữ số, không dùng dấu phân cách.");
    else if (maxValue == maxAmount) hint->setText("Phí dịch vụ tối thiểu là " + money(minAmount) + ".");
    else hint->setText("Nhập từ " + money(minAmount) + " đến " + money(maxValue) + ".");
    return valid;
}

QDialogButtonBox* saveActions(QDialog& dialog, QString name, QString text) {
    auto* box = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    box->button(QDialogButtonBox::Save)->setObjectName(name);
    box->button(QDialogButtonBox::Save)->setText(text);
    box->button(QDialogButtonBox::Cancel)->setText("Bỏ qua");
    box->button(QDialogButtonBox::Cancel)->setStyleSheet("background:#E1E8F8;color:#243962;");
    QObject::connect(box, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    return box;
}
}  // namespace

ContractPage::ContractPage(Vector<Student*>& students, Vector<Tutor*>& tutors,
                           Vector<TutoringClass*>& classes, QWidget* parent)
    : QWidget(parent), students_(students), tutors_(tutors), classes_(classes),
      service_(students, tutors, classes) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->viewport()->setAutoFillBackground(false);
    scroll->setStyleSheet("QScrollArea {background:transparent;border:none;}");
    auto* content = new QWidget;
    content->setObjectName("pageContent");
    content->setStyleSheet("QWidget#pageContent {background:transparent;}");
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(24, 10, 24, 14);
    layout->setSpacing(12);

    auto* banner = new QFrame(content);
    applyBanner(banner, "#4AA8FF", "#7C8CF0");
    auto* top = new QHBoxLayout(banner);
    top->setContentsMargins(0, 0, 0, 0);
    top->setSpacing(12);
    top->addWidget(pageIcon("file-text"));
    top->addWidget(label("Quản lý hợp đồng", 24, true), 1);
    auto* reload = new QPushButton("Làm mới", banner);
    reload->setObjectName("contractRefresh");
    styleBannerButton(reload);
    setLucide(reload, "refresh-cw", Qt::white);
    connect(reload, &QPushButton::clicked, this, [this] {
        refresh();
        emit ledgerChanged();
    });
    top->addWidget(reload);
    layout->addWidget(banner);

    notice_ = label("", 13, true);
    notice_->setObjectName("contractLedgerNotice");
    notice_->setWordWrap(true);
    notice_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    notice_->setStyleSheet("color:#8E420A;background:#FFF4D8;border:1px solid #FED58C;"
                           "padding:10px 14px;border-radius:10px;font-size:13px;font-weight:600;");
    layout->addWidget(notice_);

    auto* tiles = new QHBoxLayout;
    tiles->setSpacing(14);
    auto* countTile = infoTileWithLabel("Tổng hợp đồng", total_, "0", "#4AA8FF");
    auto* activeTile = infoTileWithLabel(CONTRACT_ACTIVE, active_, "0", "#7C8CF0");
    auto* paidTile = infoTileWithLabel("Đã thu", collected_, "0 đ", "#17896B");
    auto* dueTile = infoTileWithLabel("Còn phải thu", outstanding_, "0 đ", "#F59E0B");
    for (auto* tile : {countTile, activeTile, paidTile, dueTile}) {
        tile->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        tiles->addWidget(tile, 1);
    }
    total_->setObjectName("contractTotal");
    active_->setObjectName("contractActive");
    collected_->setObjectName("contractCollected");
    outstanding_->setObjectName("contractOutstanding");
    layout->addLayout(tiles);

    contractFilter_ = new QComboBox;
    classFilter_ = new QComboBox;
    studentFilter_ = searchField("Mã hoặc tên");
    tutorFilter_ = searchField("Mã hoặc tên");
    contractFilter_->setObjectName("contractFilter");
    classFilter_->setObjectName("contractClassFilter");
    studentFilter_->setObjectName("contractStudentFilter");
    tutorFilter_->setObjectName("contractTutorFilter");
    paymentFilter_ = new QComboBox;
    paymentFilter_->setObjectName("contractPaymentFilter");
    paymentFilter_->addItems({"Tất cả", "Chưa thu", "Thu một phần", "Đã thu đủ"});
    searchPanel_ = createSearchPanel({
        {"Mã hợp đồng", contractFilter_}, {"Mã lớp", classFilter_},
        {"Học sinh", studentFilter_}, {"Gia sư", tutorFilter_}, {"Thanh toán", paymentFilter_}
    }, [this] { renderTables(true); }, [this] { resetFilters(); });
    layout->addWidget(searchPanel_);

    validity_ = new QComboBox(content);
    validity_->setObjectName("contractStatus");
    validity_->addItems(states);
    validity_->hide();
    auto* tabRow = new QHBoxLayout;
    tabRow->setSpacing(10);
    tabs_ = statusTabs(tabRow, validity_, states);
    tabRow->addStretch();
    typeFilter_ = new QComboBox(content);
    typeFilter_->setObjectName("contractTypeFilter");
    typeFilter_->setAccessibleName("Loại hợp đồng");
    typeFilter_->addItem("Mọi loại hợp đồng", QString());
    typeFilter_->addItem("Lớp học", "CLASS");
    typeFilter_->addItem("Hợp đồng riêng · Học sinh", "STUDENT");
    typeFilter_->addItem("Hợp đồng riêng · Gia sư", "TUTOR");
    typeFilter_->setMinimumHeight(34);
    typeFilter_->setStyleSheet("QComboBox{color:#243962;background:white;border-radius:8px;"
                               "border:1px solid #D9E1F6;padding:5px 10px;}");
    tabRow->addWidget(typeFilter_);
    connect(typeFilter_, &QComboBox::currentIndexChanged, this, [this] { renderTables(true); });
    layout->addLayout(tabRow);
    connect(validity_, &QComboBox::currentIndexChanged, this, [this] { renderTables(true); });

    auto* tableCard = card(content);
    auto* box = new QVBoxLayout(tableCard);
    box->setContentsMargins(13, 12, 13, 10);
    // Ưu tiên hiển thị phí dịch vụ. Trạng thái vẫn có ở cột lớp hoặc hồ sơ.
    table_ = new AdaptiveTable(7, tableCard, {{5, 935}, {4, 735}});
    table_->setObjectName("contractTable_CLASS");
    table_->setHorizontalHeaderLabels({"Hợp đồng", "Lớp / Môn học", "Học sinh / Gia sư", "Phí dịch vụ",
                                       "Đã thu / Còn lại", "Trạng thái", "Thao tác"});
    styleTable(table_);
    table_->setMinimumHeight(244);
    table_->setTextElideMode(Qt::ElideRight);
    connect(table_, &QTableWidget::cellDoubleClicked, this, [this](int, int) { viewDetails(); });
    box->addWidget(table_);
    empty_ = label("", 13, false, TEXT_SUBTLE);
    empty_->setAlignment(Qt::AlignCenter);
    empty_->setWordWrap(true);
    empty_->setMinimumHeight(100);
    box->addWidget(empty_);
    pager_ = pager(table_, "hợp đồng", tableCard);
    box->addWidget(pager_);
    layout->addWidget(tableCard, 1);
    scroll->setWidget(content);
    content->setAutoFillBackground(false);
    root->addWidget(scroll, 1);
    refresh();
}

void ContractPage::refreshClassHistory() {
    lockedClasses_.clear();
    archivedStudents_.clear();
    archivedTutors_.clear();
    // Đọc một lần khi nạp danh sách, không đọc lại tệp cho từng dòng hoặc mỗi lần tìm kiếm.
    set<string> missing;
    for (auto& record : service_.contracts()) {
        if (record.type == "CLASS" && !findClass(classes_, record.referenceId))
            missing.insert(record.referenceId);
    }
    if (missing.empty()) return;
    for (auto& lesson : FileManager::lockedClasses()) {
        if (missing.count(lesson.getClassID())) lockedClasses_.insert(value(lesson.getClassID()), lesson);
    }
    for (auto& student : FileManager::deletedStudents()) {
        auto id = value(student.getPersonID());
        archivedStudents_.insert(id, id + " · " + value(student.getFullName()));
    }
    for (auto& tutor : FileManager::deletedTutors()) {
        auto id = value(tutor.getPersonID());
        archivedTutors_.insert(id, id + " · " + value(tutor.getFullName()));
    }
}

TutoringClass* ContractPage::classForDisplay(const ContractRecord& record) {
    if (record.type != "CLASS") return nullptr;
    auto it = lockedClasses_.find(value(record.referenceId));
    if (it != lockedClasses_.end()) return &it.value();
    return findClass(classes_, record.referenceId);
}

QString ContractPage::studentLabel(const ContractRecord& record) {
    if (record.type == "TUTOR") return {};
    if (record.type == "STUDENT") return personLabel(students_, record.referenceId);
    auto* cls = classForDisplay(record);
    if (!cls) return "Không tìm thấy lớp";
    auto name = personLabel(students_, cls->getStudentID());
    auto id = value(cls->getStudentID());
    return name.isEmpty() ? archivedStudents_.value(id, id) : name;
}

QString ContractPage::tutorLabel(const ContractRecord& record) {
    if (record.type == "STUDENT") return {};
    if (record.type == "TUTOR") return personLabel(tutors_, record.referenceId);
    auto* cls = classForDisplay(record);
    if (!cls) return "Không tìm thấy lớp";
    auto name = personLabel(tutors_, cls->getTutorID());
    auto id = value(cls->getTutorID());
    return name.isEmpty() ? archivedTutors_.value(id, id) : name;
}

const ContractRecord* ContractPage::selected() {
    if (!loaded_ || table_->currentRow() < 0) return nullptr;
    auto* item = table_->item(table_->currentRow(), 0);
    return item ? service_.find(item->data(Qt::UserRole).toString().toStdString()) : nullptr;
}

QWidget* ContractPage::rowActions(int row, const ContractRecord& record, int64_t paid) {
    auto* group = new QWidget;
    auto* actions = new QHBoxLayout(group);
    actions->setContentsMargins(2, 2, 2, 2);
    actions->setSpacing(3);
    auto action = [&](QString name, QString icon, QString description,
                      QString color, QString bg, bool enabled, auto callback) {
        auto* b = new QPushButton(group);
        b->setObjectName(name);
        b->setFixedSize(30, 30);
        b->setCursor(Qt::PointingHandCursor);
        b->setEnabled(enabled);
        b->setStyleSheet(QString("QPushButton {background:%1;border:none;border-radius:15px;}"
                                 "QPushButton:hover {border:1px solid %2;}"
                                 "QPushButton:disabled {background:#F1F4F9;}").arg(bg, color));
        setLucide(b, icon, QColor(color), 17);
        UiFeedback::describeAction(b, description + " · " + value(record.id));
        actions->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, row, callback] {
            table_->setCurrentCell(row, 0);
            callback();
        });
    };
    bool collectible = writable_ && record.active && paid < record.commission;
    action("contractView", "eye", "Xem chi tiết", "#2F8CFF", "#E6EEFF", true, [this] { viewDetails(); });
    action("contractEdit", "pencil", !writable_ ? "Chỉ xem" : record.active ? "Chỉnh sửa" : "Hợp đồng đã hủy",
           BLUE, "#F3F6FF", writable_ && record.active, [this] { editContract(); });
    action("contractPay", "wallet", !writable_ ? "Chỉ xem" : !record.active ? "Hợp đồng đã hủy" : record.commission == 0 ? "Phí 0 đ" :
           collectible ? "Ghi nhận thanh toán" : "Đã thu đủ",
           "#17896B", "#D9F7EC", collectible, [this] { recordPayment(); });
    action("contractPdf", "file-text", "Xuất PDF", "#7252D3", "#EFEAFF", true, [this] { exportPdf(); });

    if (record.type == "CLASS") {
        const QString classId = value(record.referenceId);
        const bool locked = lockedClasses_.contains(classId);
        const QString description = " hợp đồng " + value(record.id) + " và lớp " + classId;
        auto* lock = ManagementUi::profileLockButton(group, locked, "toggleContractLock", description);
        lock->setEnabled(writable_);
        actions->addWidget(lock);
        connect(lock, &QPushButton::clicked, this, [this, classId] { emit classLockRequested(classId); });
    }
    actions->addStretch();
    return group;
}

void ContractPage::resetFilters() {
    const QSignalBlocker block(typeFilter_);
    typeFilter_->setCurrentIndex(0);
    contractFilter_->setCurrentIndex(0);
    classFilter_->setCurrentIndex(0);
    studentFilter_->clear();
    tutorFilter_->clear();
    paymentFilter_->setCurrentIndex(0);
    if (validity_->currentIndex() != 0) validity_->setCurrentIndex(0);
    else renderTables(true);
}

bool ContractPage::focusContract(string id) {
    resetFilters();
    for (int row = 0; row < table_->rowCount(); ++row) {
        auto* item = table_->item(row, 0);
        if (!item || item->data(Qt::UserRole).toString() != value(id)) continue;
        jumpToRow(table_, row);
        table_->setCurrentCell(row, 0);
        table_->scrollToItem(item);
        return true;
    }
    return false;
}

void ContractPage::renderTables(bool firstPage) {
    if (!loaded_) return;
    QStringList ids, classIds, studentNames, tutorNames;
    bool hasLegacy = false, hasZeroFee = false;
    for (auto& c : service_.contracts()) {
        ids << value(c.id);
        if (c.commission == 0) hasZeroFee = true;
        if (c.type == "CLASS") classIds << value(c.referenceId);
        else hasLegacy = true;
        if (c.type != "TUTOR") studentNames << studentLabel(c);
        if (c.type != "STUDENT") tutorNames << tutorLabel(c);
    }
    typeFilter_->setVisible(hasLegacy);
    table_->horizontalHeaderItem(1)->setText(hasLegacy ? "Lớp / Hồ sơ" : "Lớp / Môn học");
    if (!hasLegacy) {
        const QSignalBlocker block(typeFilter_);
        typeFilter_->setCurrentIndex(0);
    }
    constexpr int zeroFeeIndex = 4;
    if (hasZeroFee && paymentFilter_->count() == zeroFeeIndex) paymentFilter_->addItem("Phí 0 đ");
    if (!hasZeroFee && paymentFilter_->count() > zeroFeeIndex) {
        if (paymentFilter_->currentIndex() == zeroFeeIndex) paymentFilter_->setCurrentIndex(0);
        paymentFilter_->removeItem(zeroFeeIndex);
    }
    syncIdFilter(contractFilter_, ids);
    syncIdFilter(classFilter_, classIds);
    suggest(studentFilter_, studentNames);
    suggest(tutorFilter_, tutorNames);
    auto contractId = contractFilter_->currentData().toString();
    auto classId = classFilter_->currentData().toString();
    auto type = typeFilter_->currentData().toString();
    int state = validity_->currentIndex();
    int payment = paymentFilter_->currentIndex();
    QVector<int> counts(states.size(), 0);
    int feeWidth = 116, paymentWidth = 116;
    int64_t collected = 0, remaining = 0;
    bool overflow = false;
    table_->setRowCount(0);
    for (auto& c : service_.contracts()) {
        int64_t paid = service_.totalPaid(c.id);
        int64_t due = service_.outstanding(c.id);
        int status = c.active ? 1 : 2;
        int progress = c.commission == 0 ? zeroFeeIndex : paid == 0 ? 1 : paid < c.commission ? 2 : 3;
        ++counts[0];
        ++counts[status];
        collected += paid;
        if (due > numeric_limits<int64_t>::max() - remaining) overflow = true;
        else remaining += due;
        if ((!contractId.isEmpty() && contractId != value(c.id)) ||
            (!classId.isEmpty() && (c.type != "CLASS" || classId != value(c.referenceId))) ||
            (!type.isEmpty() && type != value(c.type)) ||
            (state != 0 && state != status) ||
            (payment != 0 && payment != progress)) continue;

        auto student = studentLabel(c);
        auto tutor = tutorLabel(c);
        if (!matchesSearch(student, studentFilter_->text()) || !matchesSearch(tutor, tutorFilter_->text())) continue;
        int row = table_->rowCount();
        table_->insertRow(row);
        auto* id = new QTableWidgetItem;
        id->setData(Qt::UserRole, value(c.id));
        table_->setItem(row, 0, id);
        table_->setCellWidget(row, 0, cell(value(c.id), {}, BLUE));
        if (c.type == "CLASS") {
            auto* cls = classForDisplay(c);
            auto classLabel = value(c.referenceId);
            classLabel += lockedClasses_.contains(classLabel) ? " · Đã khóa" : " · Đang mở";
            table_->setCellWidget(row, 1, cell(classLabel, cls ? classSubjects(*cls) : QString()));
            table_->setCellWidget(row, 2, cell(student, tutor));
        } else {
            table_->setCellWidget(row, 1, cell(contractType(c), states[status], "#7351C6"));
            table_->setCellWidget(row, 2, cell(c.type == "STUDENT" ? student : tutor, {}));
        }
        const auto rate = c.type == "CLASS" || c.hourlyRate ? money(c.hourlyRate) + "/giờ" : QString();
        table_->setCellWidget(row, 3, cell(money(c.commission), rate, TEXT_MAIN, &feeWidth));
        table_->setCellWidget(row, 4, cell(money(paid), c.active ? money(due) : QString("—"),
                                          "#17896B", &paymentWidth));
        table_->cellWidget(row, 4)->setAccessibleDescription(paymentFilter_->itemText(progress));
        table_->setCellWidget(row, 5, validityBadge(c.active));
        table_->setCellWidget(row, 6, rowActions(row, c, paid));
    }
    total_->setText(QString::number(counts[0]));
    active_->setText(QString::number(counts[1]));
    collected_->setText(money(collected));
    outstanding_->setText(overflow ? "Vượt giới hạn" : money(remaining));
    setTabCounts(tabs_, counts);
    bool empty = table_->rowCount() == 0;
    table_->setVisible(!empty);
    pager_->setVisible(!empty);
    empty_->setVisible(empty);
    empty_->setText(counts[0] == 0
        ? "Chưa có hợp đồng. Khi bạn ghép gia sư và tạo lớp, ứng dụng sẽ tự lập hợp đồng."
        : "Không tìm thấy hợp đồng phù hợp. Chọn “Xóa bộ lọc” để đặt lại bộ lọc.");
    fitColumns(table_);
    // Cột tên nhận phần còn lại sau khi dành chỗ cho năm nút thao tác.
    auto* header = table_->horizontalHeader();
    header->setStretchLastSection(false);
    header->setMinimumSectionSize(88);
    header->setSectionResizeMode(QHeaderView::Fixed);
    table_->setColumnWidth(0, 96);
    table_->setColumnWidth(1, 136);
    header->setSectionResizeMode(2, QHeaderView::Stretch);
    table_->setColumnWidth(3, feeWidth);
    table_->setColumnWidth(4, paymentWidth);
    table_->setColumnWidth(5, 111);
    // Qt trừ phần đệm hai bên ô trước khi đặt nhóm năm nút.
    table_->setColumnWidth(6, 186);

    if (firstPage && !empty) jumpToRow(table_, 0);
}

void ContractPage::refresh() {
    string error;
    loaded_ = service_.reload(error);
    const auto reason = loaded_ ? value(service_.writeBlockReason()) : value(error);
    writable_ = loaded_ && reason.isEmpty();
    notice_->setText(writable_ ? QString() : (loaded_ ? "Sổ hợp đồng chỉ cho xem. " :
                                                        "Không thể đọc sổ hợp đồng. ") + reason);
    notice_->setVisible(!writable_);
    table_->setEnabled(loaded_);
    searchPanel_->setVisible(loaded_);
    for (auto* tab : tabs_) tab->setVisible(loaded_);
    if (!loaded_) {
        // Khi đọc lỗi dịch vụ vẫn giữ bản cũ để hoàn tác. Không dùng nó làm số liệu hiện tại.
        table_->setRowCount(0);
        table_->hide();
        pager_->hide();
        typeFilter_->hide();
        empty_->setText("Tạm ẩn danh sách và số tiền. Kiểm tra dữ liệu rồi bấm Làm mới.");
        empty_->show();
        for (auto* tile : {total_, active_, collected_, outstanding_}) tile->setText("—");
        return;
    }
    refreshClassHistory();
    renderTables();
}

int ContractPage::contractCount() { return loaded_ ? int(service_.contracts().size()) : 0; }
int ContractPage::activeContractCount() {
    if (!loaded_) return 0;
    int count = 0;
    for (auto& contract : service_.contracts())
        if (contract.active) ++count;
    return count;
}
int64_t ContractPage::totalPaid() { return loaded_ ? service_.totalRevenue() : 0; }
int64_t ContractPage::paidThisMonth(int year, int month) { return monthlyRevenue(year, month); }
int64_t ContractPage::monthlyRevenue(int year, int month) {
    return loaded_ ? service_.revenueByMonth(year, month) : 0;
}

void ContractPage::openForClass(string classId) {
    if (!loaded_) return;
    auto* record = service_.forClass(classId);
    if (!record || !focusContract(record->id)) {
        QMessageBox::warning(this, "Không tìm thấy hợp đồng",
                             "Không tìm thấy hợp đồng của lớp " + value(classId) +
                                 ". Hãy kiểm tra dữ liệu lớp học và hợp đồng.");
        return;
    }
    viewDetails();
}

void ContractPage::writeFailed(QDialog& dialog, const QString& title, const string& error, QDialog* details) {
    QMessageBox::warning(&dialog, title, value(error));
    if (service_.writeBlockReason().empty()) return;
    // Sổ có thể đã đổi trong lúc nhập. Không tiếp tục thao tác với hợp đồng cũ.
    dialog.reject();
    if (details) details->reject();
    refresh();
    emit ledgerChanged();
}

void ContractPage::editContract() {
    auto* original = selected();
    if (!writable_ || !original || !original->active) return;
    ContractRecord record = *original;
    auto* cls = classForDisplay(record);
    if (record.type == "CLASS" && (!cls || personLabel(students_, cls->getStudentID()).isEmpty() ||
        personLabel(tutors_, cls->getTutorID()).isEmpty() ||
        TextUtils::toLongLong(cls->getRatePerHour(), -1) < 0)) {
        QMessageBox::warning(this, "Không thể sửa hợp đồng",
                             "Hãy kiểm tra lớp " + value(record.referenceId) + ", hồ sơ và học phí liên quan.");
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle("Chỉnh sửa hợp đồng " + value(record.id));
    dialog.setStyleSheet(editStyle());
    dialog.setMinimumWidth(565);
    auto* form = new QFormLayout(&dialog);
    form->setContentsMargins(22, 20, 22, 20);
    form->setSpacing(11);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->addRow("Mã hợp đồng", label(value(record.id), 14, true, BLUE));
    auto display = [&](QString title, QString text, bool bold = true) {
        auto* field = label(text, 13, bold, bold ? TEXT_MAIN : TEXT_SUBTLE);
        field->setWordWrap(true);
        form->addRow(title, field);
        return field;
    };
    if (cls) {
        display("Lớp đã ghép", value(record.referenceId))->setObjectName("contractClass");
        display("Học sinh", studentLabel(record));
        display("Gia sư", tutorLabel(record));
        display("Khối", classGrade(*cls));
        display("Môn học", classSubjects(*cls), false);
        auto hours = ScheduleEditor::summary(value(cls->getSchedule()));
        display("Lịch học", hours.isEmpty() ? "Chưa xếp lịch" : hours, false);
    } else {
        display("Loại hợp đồng", "Hợp đồng riêng từ phiên bản cũ");
        display(contractType(record), record.type == "STUDENT" ? studentLabel(record) : tutorLabel(record));
    }
    if (cls || record.hourlyRate)
        form->addRow("Học phí/giờ", label(money(record.hourlyRate), 13, true, BLUE));
    QDate today = QDate::currentDate();
    QDate initialDate = QDate::fromString(value(record.issuedDate), dateFormat);
    auto* issued = dateField(dialog, "contractDate", initialDate);
    QDate lastDate = today;
    for (auto& payment : service_.payments()) {
        if (payment.contractId == record.id && !payment.isVoided()) {
            lastDate = qMin(lastDate, QDate::fromString(value(payment.paidDate), dateFormat));
        }
    }

    // Giữ nguyên ngày lập cũ nếu đồng hồ máy tính bị lùi.
    QDate created = cls ? QDate::fromString(value(cls->getCreatedAt()), dateFormat) : QDate();
    if (!created.isValid()) created = QDate(1900, 1, 1);
    issued->setDateRange(qMin(created, initialDate), qMax(lastDate, initialDate));
    issued->setAccessibleDescription((cls ? "Ngày tạo lớp " + created.toString(dateFormat) + " · " : QString()) +
                                     "Ngày lập muộn nhất " + lastDate.toString(dateFormat));
    form->addRow("Ngày lập", issued);
    int64_t paid = service_.totalPaid(record.id);
    if (paid) form->addRow("Đã thu", label(money(paid), 13, true, "#17896B"));
    auto* buttons = saveActions(dialog, "saveContract", "Lưu hợp đồng");
    auto* save = buttons->button(QDialogButtonBox::Save);
    QLineEdit* legacyFee = nullptr;
    if (record.type == "CLASS") {
        display("Phí dịch vụ cố định", classFeeText(record))->setObjectName("contractCommission");
    } else {
        // Hợp đồng riêng của học sinh hoặc gia sư cũ không gắn với đơn giá của lớp.
        legacyFee = amountField(dialog, "contractCommission", record.commission);
        auto* hint = new QLabel(&dialog);
        auto* fees = new QComboBox(&dialog);
        fees->setObjectName("contractFees");
        fees->setInsertPolicy(QComboBox::NoInsert);
        fees->setEditable(true);
        fees->setLineEdit(legacyFee);
        legacyFee->setStyleSheet("QLineEdit {font-size:14px;padding:0;border:none;min-height:0;}"
                                "QLineEdit[invalid=\"true\"] {color:#C3314B;background:#FFF2F2;}");
        fees->setCompleter(nullptr);
        set<int64_t> prices{0, 50000, 100000, 150000, 200000, 300000, 500000, record.commission};
        for (auto& contract : service_.contracts())
            if (contract.type == record.type) prices.insert(contract.commission);
        for (auto price : prices)
            if (price >= paid) fees->addItem(QString::number(price));
        fees->setCurrentText(QString::number(record.commission));
        fees->setAccessibleDescription("Chọn mức phí có sẵn hoặc nhập số tiền khác.");
        form->addRow("Phí dịch vụ (đ)", fees);
        form->addRow("", hint);
        auto checkFee = [=] {
            bool valid = setContractInputError(legacyFee, hint, paid, maxAmount);
            if (valid && legacyFee->text().toLongLong() == 0)
                hint->setText("Hợp đồng vẫn có hiệu lực và chưa cần thu tiền.");
            save->setEnabled(valid);
        };
        connect(legacyFee, &QLineEdit::textChanged, &dialog, checkFee);
        checkFee();
    }
    auto* notes = new QLineEdit(value(record.notes), &dialog);
    notes->setObjectName("contractNotes");
    notes->setPlaceholderText("Không bắt buộc");
    form->addRow("Ghi chú", notes);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (!save->isEnabled()) return;
        save->setEnabled(false);
        record.issuedDate = issued->date().toString(dateFormat).toStdString();
        if (legacyFee) record.commission = legacyFee->text().toLongLong();
        record.notes = notes->text().trimmed().toStdString();
        string error;
        if (!service_.update(record.id, record, error)) {
            save->setEnabled(true);
            writeFailed(dialog, "Không thể lưu", error);
            return;
        }
        dialog.accept();
    });
    if (dialog.exec() != QDialog::Accepted) return;
    renderTables();
    UiFeedback::notify(this, "Đã cập nhật hợp đồng " + value(record.id) + " · " + value(record.referenceId) + ".");
    emit ledgerChanged();
}

void ContractPage::recordPayment() {
    auto* c = selected();
    if (!writable_ || !c || !c->active) return;
    string contractId = c->id;
    int64_t due = service_.outstanding(contractId);
    if (due <= 0) return;
    auto today = QDate::currentDate();
    auto issued = QDate::fromString(value(c->issuedDate), dateFormat);
    if (issued > today) {
        QMessageBox::information(this, "Chưa đến ngày lập hợp đồng",
            "Có thể ghi nhận thanh toán từ ngày " + issued.toString(dateFormat) + ".");
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle("Ghi nhận thanh toán · " + value(contractId));
    dialog.setStyleSheet(editStyle());
    dialog.setMinimumWidth(475);
    auto* form = new QFormLayout(&dialog);
    form->setContentsMargins(22, 20, 22, 20);
    form->setSpacing(11);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    const bool isClass = c->type == "CLASS";
    auto* lesson = label(isClass ? value(c->referenceId) + " · " + studentLabel(*c)
                                 : (c->type == "STUDENT" ? studentLabel(*c) : tutorLabel(*c)));
    lesson->setTextFormat(Qt::PlainText);
    lesson->setWordWrap(true);
    if (!isClass) form->addRow("Loại hợp đồng", label("Hợp đồng riêng từ phiên bản cũ"));
    form->addRow(contractType(*c), lesson);
    form->addRow("Đã thu", label(money(service_.totalPaid(contractId)), 13, true, "#17896B"));
    form->addRow("Còn phải thu", label(money(due), 15, true, BLUE));
    auto* date = dateField(dialog, "paymentDate", today);
    date->setDateRange(issued, today);
    form->addRow("Ngày thanh toán", date);
    auto* preset = new QComboBox(&dialog);
    preset->setObjectName("paymentPreset");
    preset->addItem("Thu đủ phần còn lại");
    if (due > 1) preset->addItem("Thu một phần");
    form->addRow("Khoản thu", preset);
    auto* amount = amountField(dialog, "paymentAmount", due);
    auto* hint = new QLabel(&dialog);
    form->addRow("Số tiền (đ)", amount);
    form->addRow("", hint);
    auto* method = new QComboBox(&dialog);
    method->setObjectName("paymentMethod");
    method->addItems({"Chưa ghi rõ", "Tiền mặt", "Chuyển khoản", "Khác"});
    form->addRow("Phương thức", method);
    auto* memo = new QLineEdit(&dialog);
    memo->setObjectName("paymentNotes");
    memo->setPlaceholderText("Mã giao dịch hoặc ghi chú (nếu có)");
    form->addRow("Ghi chú", memo);
    auto* actions = saveActions(dialog, "savePayment", "Ghi nhận thanh toán");
    form->addRow(actions);
    auto* save = actions->button(QDialogButtonBox::Save);
    auto validateAmount = [=] {
        int64_t limit = preset->currentIndex() == 0 ? due : due - 1;
        save->setEnabled(setContractInputError(amount, hint, 1, limit));
    };
    auto applyPreset = [=] {
        bool full = preset->currentIndex() == 0;
        amount->setReadOnly(full);
        amount->setText(full ? QString::number(due) : QString());
        if (!full) amount->setFocus();
        validateAmount();
    };
    connect(preset, &QComboBox::currentIndexChanged, &dialog, applyPreset);
    connect(amount, &QLineEdit::textChanged, &dialog, validateAmount);
    applyPreset();
    connect(actions, &QDialogButtonBox::accepted, &dialog, [&] {
        if (!save->isEnabled()) return;
        save->setEnabled(false);
        PaymentRecord payment;
        payment.contractId = contractId;
        payment.paidDate = date->date().toString(dateFormat).toStdString();
        payment.amount = amount->text().toLongLong();
        QStringList notes;
        if (method->currentIndex() != 0) notes << method->currentText();
        if (!memo->text().trimmed().isEmpty()) notes << memo->text().trimmed();
        payment.notes = notes.join(" · ").toStdString();
        string error;
        if (!service_.addPayment(payment, error)) {
            save->setEnabled(true);
            writeFailed(dialog, "Không thể thanh toán", error);
            return;
        }
        dialog.accept();
    });
    if (dialog.exec() != QDialog::Accepted) return;
    renderTables();
    UiFeedback::notify(this, "Đã thu " + money(amount->text().toLongLong()) + " cho " + value(contractId) +
                             ". Còn phải thu " + money(service_.outstanding(contractId)) + ".");
    emit ledgerChanged();
}

QString ContractPage::contractHtml(const ContractRecord& record) {
    // Dùng cùng một nội dung cho cửa sổ chi tiết và bản in.
    auto* lesson = classForDisplay(record);
    bool locked = record.type == "CLASS" && lockedClasses_.contains(value(record.referenceId));
    QString html =
        "<html><head><style>"
        "body{font-family:'Arial';font-size:10pt;color:#172B4D;}"
        "h1{text-align:center;font-size:16pt;color:#0C338C;}"
        "h2{font-size:12pt;color:#164B9E;margin-top:14px;margin-bottom:6px;}"
        "table{border-collapse:collapse;width:100%;}"
        "td,th{border:1px solid #CBD8EB;padding:6px;}"
        "th{text-align:left;background:#EAF1FF;}"
        "</style></head><body><h1>" + contractTitle(record) + "</h1>";
    html += "<table width='100%'><tr>"
            "<td width='50%' align='right' style='border:none;padding:2px 8px;'><b>" +
            value(record.id).toHtmlEscaped() +
            "</b></td><td width='50%' align='left' style='border:none;padding:2px 8px;'>" +
            value(record.issuedDate).toHtmlEscaped() + " · " + states[record.active ? 1 : 2] +
            "</td></tr></table>";

    auto row = [&](QString title, QString text) {
        html += "<tr><th width='34%'>" + title + "</th><td>" + text.toHtmlEscaped() + "</td></tr>";
    };
    if (record.type == "CLASS") {
        html += "<h2>Thông tin lớp học</h2><table width='100%'>";
        row("Mã lớp", value(record.referenceId));
        row("Trạng thái lớp", locked ? CLASS_LOCKED : value(TutoringClass::OPEN));
        row("Học sinh", studentLabel(record));
        row("Gia sư", tutorLabel(record));
    } else {
        html += "<h2>Hợp đồng riêng từ phiên bản cũ</h2><table width='100%'>";
        row(contractType(record), record.type == "STUDENT" ? studentLabel(record) : tutorLabel(record));
    }
    if (lesson) {
        row(locked ? "Khối lúc khóa" : "Khối đang dạy", classGrade(*lesson));
        row("Môn học", classSubjects(*lesson));
        row("Ngày bắt đầu", value(lesson->getStartDate()));
        auto schedule = ScheduleEditor::summary(value(lesson->getSchedule()));
        row(locked ? "Lịch học trước khi khóa" : "Lịch học hiện tại",
            schedule.isEmpty() ? "Chưa xếp lịch" : schedule);
    }
    if (lesson || record.hourlyRate) row("Học phí/giờ", money(record.hourlyRate));
    html += "</table><h2>Phí dịch vụ</h2><table width='100%'>";
    if (record.type == "CLASS") row("Phí cố định", classFeeText(record));
    else row("Phí thỏa thuận", money(record.commission));
    row("Đã thu", money(service_.totalPaid(record.id)));
    row("Còn phải thu", record.active ? money(service_.outstanding(record.id)) : "Đã hủy, ngừng thu");
    if (!record.notes.empty()) row("Ghi chú", value(record.notes));
    html += "</table><h2>Lịch sử thanh toán</h2>";

    QString receipts;
    for (auto& payment : service_.payments()) {
        if (payment.contractId != record.id) continue;
        QString notes = value(payment.notes).toHtmlEscaped();
        if (payment.isVoided()) {
            if (!notes.isEmpty()) notes += "<br/>";
            notes += "<b style='color:#BE3246'>Đã hủy ngày " + value(payment.voidedDate).toHtmlEscaped() +
                     "</b><br/>Lý do hủy · " + value(payment.voidReason).toHtmlEscaped();
        }
        receipts += "<tr><td>" + value(payment.id).toHtmlEscaped() + "</td><td>" +
                    value(payment.paidDate).toHtmlEscaped() + "</td><td>" + money(payment.amount) +
                    "</td><td>" + notes + "</td></tr>";
    }
    if (receipts.isEmpty()) {
        html += "<p>Chưa ghi nhận khoản thanh toán.</p>";
    } else {
        html += "<table width='100%'><thead><tr><th width='15%'>Mã thu</th><th width='21%'>Ngày thu</th><th width='24%'>Số tiền</th>"
                "<th>Phương thức / Ghi chú</th></tr></thead>" + receipts + "</table>";
    }

    if (record.active) {
        html += "<h2>Xác nhận</h2><p>Các bên kiểm tra thông tin và thỏa thuận trước khi ký. "
                "Bản in này không thay thế hợp đồng đã ký.</p>"
                "<table width='100%'><tr><td width='50%' align='center'>ĐẠI DIỆN TRUNG TÂM<br/>(Ký, ghi rõ họ tên)<br/><br/><br/></td>"
                "<td width='50%' align='center'>BÊN LIÊN QUAN<br/>(Ký, ghi rõ họ tên)<br/><br/><br/></td></tr></table>";
    } else if (record.type == "CLASS") {
        html += "<p>Hợp đồng ngừng hiệu lực khi khóa lớp và có hiệu lực trở lại khi mở khóa lớp.</p>";
    } else {
        html += "<p>Hợp đồng riêng đã hủy. Các phiếu thu còn hiệu lực vẫn được tính vào doanh thu.</p>";
    }
    return html + "</body></html>";
}

void ContractPage::viewDetails() {
    auto* current = selected();
    if (!current) return;
    // Giữ đúng hợp đồng và nội dung đang xem trong suốt thời gian hộp thoại mở.
    const ContractRecord record = *current;
    const QString html = contractHtml(record);

    QDialog dialog(this);
    dialog.setObjectName("contractDetails");
    dialog.setWindowTitle("Chi tiết hợp đồng " + value(record.id));
    dialog.setStyleSheet(editStyle());
    dialog.resize(QSize(660, 570).boundedTo(dialog.screen()->availableGeometry().size() - QSize(32, 64)));
    auto* layout = new QVBoxLayout(&dialog);
    auto* details = new QTextBrowser(&dialog);
    details->setObjectName("contractSummary");
    details->setStyleSheet("background:white;border:1px solid #CFDBEF;border-radius:8px;padding:10px;");
    details->setHtml(html);
    layout->addWidget(details);

    auto* actions = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    actions->button(QDialogButtonBox::Close)->setText("Đóng");
    if (writable_ && service_.totalPaid(record.id) > 0) {
        auto* cancel = actions->addButton("Hủy phiếu thu", QDialogButtonBox::ActionRole);
        cancel->setObjectName("voidPayment");
        cancel->setStyleSheet("background:#FEE2E2;color:#BE3246;");
        connect(cancel, &QPushButton::clicked, &dialog, [&] {
            if (voidPayment(record, &dialog)) dialog.accept();
        });
    }
    auto* pdf = actions->addButton("Xuất PDF", QDialogButtonBox::ActionRole);
    connect(pdf, &QPushButton::clicked, &dialog, [&] {
        saveContractPdf(&dialog, value(record.id), html);
    });
    connect(actions, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(actions);
    if (dialog.exec() == QDialog::Accepted) {
        renderTables();
        UiFeedback::notify(this, "Đã hủy phiếu thu và cập nhật số tiền của hợp đồng " + value(record.id) + ".");
        emit ledgerChanged();
    }
}

void ContractPage::exportPdf() {
    auto* record = selected();
    if (!record) return;
    saveContractPdf(this, value(record->id), contractHtml(*record));
}

void ContractPage::saveContractPdf(QWidget* parent, const QString& id, const QString& html) {
    QFileDialog dialog(parent, "Xuất hợp đồng PDF");
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setNameFilter("PDF (*.pdf)");
    dialog.setDefaultSuffix("pdf");
    dialog.selectFile("HopDong_" + id + ".pdf");
    if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty()) return;
    QString name = dialog.selectedFiles().first();
    if (!name.endsWith(".pdf", Qt::CaseInsensitive)) {
        QMessageBox::warning(parent, "Tên tệp không hợp lệ", "Hãy chọn tên tệp có đuôi .pdf.");
        return;
    }

    // Chỉ thay tệp có sẵn sau khi Qt đã ghi xong toàn bộ tài liệu.
    QSaveFile file(name);
    if (!file.open(QIODevice::WriteOnly)) {
        QMessageBox::warning(parent, "Không thể tạo PDF", file.errorString());
        return;
    }
    {
        QPdfWriter writer(&file);
        writer.setPageSize(QPageSize(QPageSize::A4));
        writer.setResolution(200);
        writer.setTitle("Hợp đồng " + id);
        QTextDocument document;
        document.setHtml(html);
        document.print(&writer);
    }
    if (file.error() != QFileDevice::NoError || file.size() <= 0 || !file.commit()) {
        QMessageBox::warning(parent, "Xuất PDF thất bại", "Không thể ghi tệp PDF tại đường dẫn đã chọn.");
        return;
    }
    QMessageBox::information(parent, "Đã xuất hợp đồng", "Đã tạo tệp PDF tại\n" + name);
}

bool ContractPage::voidPayment(const ContractRecord& record, QDialog* details) {
    if (!writable_) return false;
    QDialog dialog(details);
    dialog.setWindowTitle("Hủy phiếu thu · " + value(record.id));
    dialog.setStyleSheet(editStyle());
    dialog.setMinimumWidth(475);
    auto* form = new QFormLayout(&dialog);
    form->setContentsMargins(22, 20, 22, 20);
    form->setSpacing(12);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    auto* choices = new QComboBox;
    choices->setObjectName("voidPaymentId");
    for (const auto& payment : service_.payments()) {
        if (payment.contractId != record.id || payment.isVoided()) continue;
        choices->addItem(value(payment.id) + " · " + value(payment.paidDate) + " · " +
                         money(payment.amount), value(payment.id));
    }
    auto* reason = new QLineEdit;
    reason->setObjectName("voidPaymentReason");
    reason->setPlaceholderText("Nhập lý do hủy phiếu thu");
    form->addRow("Phiếu thu", choices);
    form->addRow("Lý do hủy *", reason);
    auto* note = label("Phiếu vẫn lưu trong lịch sử. Số tiền trên phiếu sẽ được trừ khỏi doanh thu của tháng thu.",
                       12, false, TEXT_SUBTLE);
    note->setWordWrap(true);
    form->addRow(note);
    auto* actions = saveActions(dialog, "confirmVoidPayment", "Hủy phiếu thu");
    form->addRow(actions);
    auto* save = actions->button(QDialogButtonBox::Save);
    save->setEnabled(false);
    connect(reason, &QLineEdit::textChanged, &dialog, [=] {
        save->setEnabled(choices->currentIndex() >= 0 && !reason->text().trimmed().isEmpty());
    });
    connect(actions, &QDialogButtonBox::accepted, &dialog, [&] {
        if (!save->isEnabled()) return;
        QString message = "Hủy phiếu " + choices->currentText() + " của hợp đồng " + value(record.id) + "?\n";
        if (record.active) message += "Số tiền này sẽ được tính lại vào phần còn phải thu.";
        else if (record.type == "CLASS") message += "Số tiền này sẽ được tính lại vào phần còn phải thu khi mở khóa lớp.";
        else message += "Hợp đồng riêng đã hủy sẽ không phát sinh khoản phải thu.";
        QMessageBox confirm(QMessageBox::Warning, "Xác nhận hủy phiếu", message,
                            QMessageBox::Yes | QMessageBox::No, &dialog);
        confirm.button(QMessageBox::Yes)->setText("Hủy phiếu");
        confirm.button(QMessageBox::No)->setText("Giữ phiếu");
        confirm.setDefaultButton(QMessageBox::No);
        if (confirm.exec() != QMessageBox::Yes) return;
        string error;
        if (!service_.voidPayment(choices->currentData().toString().toStdString(),
                                  reason->text().trimmed().toStdString(), error)) {
            writeFailed(dialog, "Không thể hủy phiếu", error, details);
            return;
        }
        dialog.accept();
    });
    reason->setFocus();
    return dialog.exec() == QDialog::Accepted;
}
