#include "ContractPage.h"

#include "ManagementUi.h"
#include "ScheduleEditor.h"
#include "TextUtils.h"
#include "UiFeedback.h"

#include <QDateEdit>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QSaveFile>
#include <QTextBrowser>
#include <QFormLayout>
#include <QHeaderView>
#include <QLocale>
#include <QMessageBox>
#include <QPageSize>
#include <QPdfWriter>
#include <QRegularExpressionValidator>
#include <QScrollArea>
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
const QStringList states = {"Tất cả", "Có hiệu lực", "Đã hủy"};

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

QWidget* cell(QString first, QString second, QString color = TEXT_MAIN) {
    auto* widget = new QWidget;
    auto* box = new QVBoxLayout(widget);
    box->setContentsMargins(6, 3, 4, 3);
    box->setSpacing(3);
    box->setAlignment(Qt::AlignVCenter);
    for (auto* line : {label(first, 12, true, color), label(second, 11, false, TEXT_SUBTLE)}) {
        line->setTextFormat(Qt::PlainText);
        line->setWordWrap(true);
        box->addWidget(line);
    }
    return widget;
}

QString editStyle() {
    return "QDialog { background:#F4F7FF; } QLabel { color:#243962; } "
           "QLineEdit,QComboBox,QDateEdit { background:white; color:#153568; border:1px solid #CFDBEF; "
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
    field->setMaxLength(18);
    field->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{0,18}"), field));
    return field;
}

bool setContractInputError(QLineEdit* field, QLabel* hint, int64_t minAmount, int64_t maxValue) {
    bool parsed = false;
    auto amount = field->text().toLongLong(&parsed);
    bool valid = parsed && amount >= minAmount && amount <= maxValue;
    field->setProperty("invalid", !valid);
    field->style()->unpolish(field);
    field->style()->polish(field);
    hint->setStyleSheet(valid ? "color:#516A9B;" : "color:#C3314B;");
    if (valid) hint->setText(money(amount));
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
    auto* titles = new QVBoxLayout;
    titles->setSpacing(2);
    titles->addWidget(label("Quản lý hợp đồng", 24, true));
    titles->addWidget(label("Lập hợp đồng cho lớp đã ghép gia sư, theo dõi thu phí và xuất PDF.", 13, false, TEXT_MUTED));
    top->addLayout(titles, 1);
    add_ = new QPushButton("Tạo hợp đồng", banner);
    add_->setObjectName("createContract");
    styleBannerButton(add_);
    setLucide(add_, "file-text", QColor("#FFFFFF"));
    UiFeedback::describeAction(add_, "Lập hợp đồng cho một lớp đã ghép gia sư");
    connect(add_, &QPushButton::clicked, this, [this] { editContract(true); });
    top->addWidget(add_);
    layout->addWidget(banner);

    auto* tiles = new QHBoxLayout;
    tiles->setSpacing(14);
    tiles->addWidget(infoTileWithLabel("Tổng hợp đồng", total_, "0", "#4AA8FF"), 1);
    tiles->addWidget(infoTileWithLabel("Có hiệu lực", active_, "0", "#7C8CF0"), 1);
    tiles->addWidget(infoTileWithLabel("Đã thu", collected_, "0 đ", "#17896B"), 1);
    tiles->addWidget(infoTileWithLabel("Còn phải thu", outstanding_, "0 đ", "#F59E0B"), 1);
    layout->addLayout(tiles);

    contractFilter_ = new QComboBox;
    classFilter_ = new QComboBox;
    studentFilter_ = searchField("Mã hoặc tên học sinh");
    tutorFilter_ = searchField("Mã hoặc tên gia sư");
    contractFilter_->setObjectName("contractFilter");
    classFilter_->setObjectName("contractClassFilter");
    studentFilter_->setObjectName("contractStudentFilter");
    tutorFilter_->setObjectName("contractTutorFilter");
    paymentFilter_ = new QComboBox;
    paymentFilter_->setObjectName("contractPaymentFilter");
    paymentFilter_->addItems({"Tất cả", "Chưa thu", "Thu một phần", "Đã thu đủ"});
    layout->addWidget(createSearchPanel({
        {"Mã hợp đồng", contractFilter_}, {"Mã lớp", classFilter_},
        {"Học sinh", studentFilter_}, {"Gia sư", tutorFilter_}, {"Thanh toán", paymentFilter_}
    }, [this] { renderTables(true); }, [this] { resetFilters(); }));

    validity_ = new QComboBox(content);
    validity_->setObjectName("contractStatus");
    validity_->addItems(states);
    validity_->hide();
    auto* tabRow = new QHBoxLayout;
    tabRow->setSpacing(10);
    tabs_ = statusTabs(tabRow, validity_, states);
    tabRow->addStretch();
    layout->addLayout(tabRow);
    connect(validity_, &QComboBox::currentIndexChanged, this, [this] { renderTables(true); });

    auto* tableCard = card(content);
    auto* box = new QVBoxLayout(tableCard);
    box->setContentsMargins(13, 12, 13, 10);
    table_ = new AdaptiveTable(7, tableCard, {{3, 931}});
    table_->setObjectName("contractTable_CLASS");
    table_->setHorizontalHeaderLabels({"Hợp đồng", "Lớp", "Học sinh / Gia sư", "Phí dịch vụ",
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
    box->addWidget(pager(table_, "hợp đồng", tableCard));
    layout->addWidget(tableCard, 1);
    scroll->setWidget(content);
    content->setAutoFillBackground(false);
    root->addWidget(scroll, 1);
    refresh();
}

QString ContractPage::studentLabel(const ContractRecord& record) {
    auto* cls = findClass(classes_, record.referenceId);
    if (!cls) return "Không tìm thấy lớp";
    auto name = personLabel(students_, cls->getStudentID());
    return name.isEmpty() ? value(cls->getStudentID()) : name;
}

QString ContractPage::tutorLabel(const ContractRecord& record) {
    auto* cls = findClass(classes_, record.referenceId);
    if (!cls) return "Không tìm thấy lớp";
    auto name = personLabel(tutors_, cls->getTutorID());
    return name.isEmpty() ? value(cls->getTutorID()) : name;
}

const ContractRecord* ContractPage::selected() {
    if (table_->currentRow() < 0) return nullptr;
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
    bool collectible = record.active && paid < record.commission;
    action("contractView", "eye", "Xem chi tiết", "#2F8CFF", "#E6EEFF", true, [this] { viewDetails(); });
    action("contractEdit", "pencil", record.active ? "Chỉnh sửa" : "Hợp đồng đã hủy",
           BLUE, "#F3F6FF", record.active, [this] { editContract(false); });
    action("contractPay", "wallet", !record.active ? "Hợp đồng đã hủy" : collectible ? "Ghi nhận thanh toán" : "Đã thu đủ",
           "#17896B", "#D9F7EC", collectible, [this] { recordPayment(); });
    action("contractPdf", "file-text", "Xuất PDF", "#7252D3", "#EFEAFF", true, [this] { exportPdf(); });
    action("contractCancel", "hand", record.active ? "Hủy hiệu lực" : "Hợp đồng đã hủy",
           "#BD590E", "#FFEDD5", record.active, [this] { cancelContract(); });
    action("contractDelete", "trash-2", paid ? "Không thể xóa hợp đồng đã có thanh toán" : "Xóa hợp đồng",
           "#D64545", "#FEF2F2", paid == 0, [this] { deleteContract(); });
    actions->addStretch();
    return group;
}

void ContractPage::resetFilters() {
    contractFilter_->setCurrentIndex(0);
    classFilter_->setCurrentIndex(0);
    studentFilter_->clear();
    tutorFilter_->clear();
    paymentFilter_->setCurrentIndex(0);
    if (validity_->currentIndex() != 0) validity_->setCurrentIndex(0);
    else renderTables(true);
}

void ContractPage::focusContract(string id) {
    resetFilters();
    for (int row = 0; row < table_->rowCount(); ++row) {
        if (table_->item(row, 0)->data(Qt::UserRole).toString() != value(id)) continue;
        jumpToRow(table_, row);
        table_->setCurrentCell(row, 0);
        table_->scrollToItem(table_->item(row, 0));
        return;
    }
}

void ContractPage::renderTables(bool firstPage) {
    QStringList ids, classIds, studentNames, tutorNames;
    for (auto& c : service_.contracts()) {
        if (c.type != "CLASS") continue;
        ids << value(c.id);
        classIds << value(c.referenceId);
        studentNames << studentLabel(c);
        tutorNames << tutorLabel(c);
    }
    syncIdFilter(contractFilter_, ids);
    syncIdFilter(classFilter_, classIds);
    suggest(studentFilter_, studentNames);
    suggest(tutorFilter_, tutorNames);
    auto contractId = contractFilter_->currentData().toString();
    auto classId = classFilter_->currentData().toString();
    int state = validity_->currentIndex();
    int payment = paymentFilter_->currentIndex();
    QVector<int> counts(states.size(), 0);
    int64_t collected = 0, remaining = 0;
    bool overflow = false;
    table_->setRowCount(0);
    for (auto& c : service_.contracts()) {
        if (c.type != "CLASS") continue;
        int64_t paid = service_.totalPaid(c.id);
        int64_t due = service_.outstanding(c.id);
        int status = c.active ? 1 : 2;
        int progress = paid == c.commission ? 3 : (paid == 0 ? 1 : 2);
        ++counts[0];
        ++counts[status];
        collected += paid;
        if (due > numeric_limits<int64_t>::max() - remaining) overflow = true;
        else remaining += due;
        if ((!contractId.isEmpty() && contractId != value(c.id)) ||
            (!classId.isEmpty() && classId != value(c.referenceId)) ||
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
        auto* cls = findClass(classes_, c.referenceId);
        table_->setCellWidget(row, 0, cell(value(c.id), value(c.issuedDate), BLUE));
        table_->setCellWidget(row, 1, cell(value(c.referenceId), cls ? classSubject(*cls) : QString()));
        table_->setCellWidget(row, 2, cell(student, tutor));
        table_->setCellWidget(row, 3, cell(money(c.commission), money(c.hourlyRate) + "/giờ"));
        table_->setCellWidget(row, 4, cell(money(paid), c.active ? money(due) : QString("—"), "#17896B"));
        table_->cellWidget(row, 4)->setToolTip(paymentFilter_->itemText(progress));
        table_->setCellWidget(row, 5, validityBadge(c.active));
        table_->setCellWidget(row, 6, rowActions(row, c, paid));
    }
    total_->setText(QString::number(counts[0]));
    active_->setText(QString::number(counts[1]));
    collected_->setText(money(collected));
    outstanding_->setText(overflow ? "Vượt giới hạn" : money(remaining));
    for (auto* tile : {total_, active_, collected_, outstanding_}) tile->setToolTip(tile->text());
    setTabCounts(tabs_, counts);
    bool empty = table_->rowCount() == 0;
    table_->setVisible(!empty);
    empty_->setVisible(empty);
    empty_->setText(counts[0] == 0
        ? "Chưa có hợp đồng. Chọn “Tạo hợp đồng” để lập hợp đồng cho một lớp đã ghép gia sư."
        : "Không tìm thấy hợp đồng phù hợp. Chọn “Xóa bộ lọc” để đặt lại bộ lọc.");
    fitColumns(table_);
    // Cột tên nhận phần còn lại sau khi dành chỗ cho sáu nút thao tác.
    auto* header = table_->horizontalHeader();
    header->setStretchLastSection(false);
    header->setMinimumSectionSize(88);
    header->setSectionResizeMode(QHeaderView::Fixed);
    table_->setColumnWidth(0, 92);
    table_->setColumnWidth(1, 106);
    header->setSectionResizeMode(2, QHeaderView::Stretch);
    table_->setColumnWidth(3, 106);
    table_->setColumnWidth(4, 108);
    table_->setColumnWidth(5, 111);
    table_->setColumnWidth(6, 206);

    if (firstPage && !empty) jumpToRow(table_, 0);
}

void ContractPage::refresh() {
    string error;
    bool loaded = service_.reload(error);
    add_->setEnabled(loaded);
    table_->setEnabled(loaded);
    if (!loaded) {
        QMessageBox::critical(this, "Lỗi dữ liệu hợp đồng", value(error));
        return;
    }
    renderTables();
}

int ContractPage::contractCount() { return int(service_.contracts().size()); }
int ContractPage::activeContractCount() {
    int count = 0;
    for (auto& contract : service_.contracts())
        if (contract.active) ++count;
    return count;
}
int64_t ContractPage::totalPaid() { return service_.totalRevenue(); }
int64_t ContractPage::paidThisMonth(int year,int month) { return service_.revenueByMonth(year,month); }
int64_t ContractPage::monthlyRevenue(int year,int month) { return service_.revenueByMonth(year,month); }

void ContractPage::openForClass(string classId) {
    if (!add_->isEnabled() || classId.empty()) return;
    for (auto& c : service_.contracts()) {
        if (c.type == "CLASS" && c.referenceId == classId) {
            focusContract(c.id);
            viewDetails();
            return;
        }
    }
    editContract(true, classId);
}

void ContractPage::editContract(bool creating, string classId) {
    auto* original = creating ? nullptr : selected();
    if (!creating && (!original || !original->active)) return;
    ContractRecord record = original ? *original : ContractRecord{};
    if (creating) {
        record.type = "CLASS";
        record.id = ContractService::makeNextId(service_.contracts(), record.type);
        record.referenceId = classId;
    }
    QDialog dialog(this);
    dialog.setWindowTitle(creating ? "Tạo hợp đồng lớp học" : "Chỉnh sửa hợp đồng " + value(record.id));
    dialog.setStyleSheet(editStyle());
    dialog.setMinimumWidth(565);
    auto* form = new QFormLayout(&dialog);
    form->setContentsMargins(22, 20, 22, 20);
    form->setSpacing(11);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->addRow("Mã hợp đồng", label(value(record.id), 14, true, BLUE));
    auto* entity = new QComboBox(&dialog);
    entity->setObjectName("contractClass");
    entity->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    entity->setMinimumContentsLength(36);
    for (auto* cls : classes_) {
        auto id = cls->getClassID();
        if (!record.referenceId.empty() && id != record.referenceId) continue;
        QDate created = QDate::fromString(value(cls->getCreatedAt()), dateFormat);
        if (creating && created > QDate::currentDate()) continue;
        if (creating && service_.hasReference("CLASS", id)) continue;
        auto student = personLabel(students_, cls->getStudentID());
        auto tutor = personLabel(tutors_, cls->getTutorID());
        if (student.isEmpty() || tutor.isEmpty() || TextUtils::toLongLong(cls->getRatePerHour(), -1) < 0) continue;
        entity->addItem(value(id) + " · " + student.section(" · ", 1) + " / " +
                        tutor.section(" · ", 1) + " · " + classSubject(*cls), value(id));
    }
    if (!record.referenceId.empty()) entity->setCurrentIndex(entity->findData(value(record.referenceId)));
    if (entity->currentIndex() < 0) {
        QMessageBox::information(this, "Chưa có lớp phù hợp", record.referenceId.empty()
            ? "Chỉ có thể tạo một hợp đồng cho mỗi lớp đã ghép gia sư. "
              "Hãy tạo lớp trong mục Tìm gia sư hoặc xem hợp đồng đã có."
            : "Hãy kiểm tra ngày tạo lớp, học sinh, gia sư và học phí của lớp trước khi lập hợp đồng.");
        return;
    }
    entity->setEnabled(creating && classId.empty());
    form->addRow("Lớp đã ghép", entity);
    auto* student = label("", 13, true);
    auto* tutor = label("", 13, true);
    auto* subject = label("", 13, false, TEXT_SUBTLE);
    auto* schedule = label("", 13, false, TEXT_SUBTLE);
    auto* rate = label("", 13, true, BLUE);
    for (auto* field : {student, tutor, subject, schedule}) {
        field->setTextFormat(Qt::PlainText);
        field->setWordWrap(true);
    }
    form->addRow("Học sinh", student);
    form->addRow("Gia sư", tutor);
    form->addRow("Môn học", subject);
    form->addRow("Lịch học", schedule);
    form->addRow("Học phí/giờ", rate);
    QDate today = QDate::currentDate();
    QDate initialDate = creating ? today : QDate::fromString(value(record.issuedDate), dateFormat);
    auto* issued = dateField(dialog, "contractDate", initialDate);
    QDate lastDate = today;
    for (auto& payment : service_.payments()) {
        if (payment.contractId == record.id) {
            lastDate = qMin(lastDate, QDate::fromString(value(payment.paidDate), dateFormat));
        }
    }

    auto setClass = [&] {
        record.referenceId = entity->currentData().toString().toStdString();
        auto* cls = findClass(classes_, record.referenceId);
        if (!cls) return;
        if (creating) record.hourlyRate = TextUtils::toLongLong(cls->getRatePerHour(), -1);
        student->setText(studentLabel(record));
        tutor->setText(tutorLabel(record));
        subject->setText(classSubject(*cls));
        schedule->setText(cls->getSchedule().empty() ? "Chưa xếp lịch" : ScheduleEditor::summary(value(cls->getSchedule())));
        rate->setText(money(record.hourlyRate));
        entity->setToolTip(entity->currentText());

        // Hợp đồng có thể lập trước buổi học đầu tiên, nhưng không trước ngày tạo lớp.
        QDate created = QDate::fromString(value(cls->getCreatedAt()), dateFormat);
        if (!created.isValid()) created = QDate(1900, 1, 1);
        if (creating) {
            issued->setDateRange(qMin(created, today), today);
        } else {
            // Không tự sửa ngày trên hợp đồng cũ nếu đồng hồ máy tính bị lùi.
            issued->setDateRange(qMin(created, initialDate), qMax(lastDate, initialDate));
        }
        issued->setToolTip("Ngày tạo lớp " + created.toString(dateFormat) +
                           " · Ngày lập muộn nhất " + lastDate.toString(dateFormat));
    };
    connect(entity, &QComboBox::currentIndexChanged, &dialog, setClass);
    setClass();

    form->addRow("Ngày lập", issued);
    int64_t paid = service_.totalPaid(record.id);
    if (paid) form->addRow("Đã thu", label(money(paid), 13, true, "#17896B"));
    auto* commission = amountField(dialog, "contractCommission", record.commission);
    auto* hint = new QLabel(&dialog);
    auto* fees = new QComboBox(&dialog);
    fees->setObjectName("contractFees");
    fees->setInsertPolicy(QComboBox::NoInsert);
    fees->setEditable(true);
    fees->setLineEdit(commission);
    fees->setCompleter(nullptr);
    set<int64_t> prices{0, 50000, 100000, 150000, 200000, 300000, 500000, record.commission};
    for (auto& contract : service_.contracts())
        if (contract.type == "CLASS") prices.insert(contract.commission);
    for (auto price : prices)
        if (price >= paid) fees->addItem(QString::number(price));
    fees->setCurrentText(QString::number(record.commission));
    fees->setToolTip("Chọn mức phí có sẵn hoặc nhập số tiền khác.");
    form->addRow("Phí dịch vụ (đ)", fees);
    form->addRow("", hint);
    auto* notes = new QLineEdit(value(record.notes), &dialog);
    notes->setObjectName("contractNotes");
    notes->setPlaceholderText("Không bắt buộc");
    form->addRow("Ghi chú", notes);
    auto* buttons = saveActions(dialog, "saveContract", "Lưu hợp đồng");
    form->addRow(buttons);
    auto* save = buttons->button(QDialogButtonBox::Save);
    auto checkFee = [=] { save->setEnabled(setContractInputError(commission, hint, paid, maxAmount)); };
    connect(commission, &QLineEdit::textChanged, &dialog, checkFee);
    checkFee();
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (!save->isEnabled()) return;
        save->setEnabled(false);
        record.issuedDate = issued->date().toString(dateFormat).toStdString();
        record.commission = commission->text().toLongLong();
        record.notes = notes->text().trimmed().toStdString();
        string error;
        if (!(creating ? service_.create(record, error) : service_.update(record.id, record, error))) {
            save->setEnabled(true);
            QMessageBox::warning(&dialog, "Không thể lưu", value(error));
            return;
        }
        dialog.accept();
    });
    if (dialog.exec() != QDialog::Accepted) return;
    if (creating) focusContract(record.id);
    else renderTables();
    QString action = creating ? "Đã tạo hợp đồng " : "Đã cập nhật hợp đồng ";
    UiFeedback::notify(this, action + value(record.id) + " cho lớp " + value(record.referenceId) + ".");
}

void ContractPage::recordPayment() {
    auto* c = selected();
    if (!c || !c->active) return;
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
    auto* lesson = label(value(c->referenceId) + " · " + studentLabel(*c));
    lesson->setTextFormat(Qt::PlainText);
    lesson->setWordWrap(true);
    form->addRow("Lớp học", lesson);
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
            QMessageBox::warning(&dialog, "Không thể thanh toán", value(error));
            return;
        }
        dialog.accept();
    });
    if (dialog.exec() != QDialog::Accepted) return;
    renderTables();
    UiFeedback::notify(this, "Đã thu " + money(amount->text().toLongLong()) + " cho " + value(contractId) +
                             ". Còn phải thu " + money(service_.outstanding(contractId)) + ".");
}

QString ContractPage::contractHtml(const ContractRecord& record) {
    // Dùng cùng một nội dung cho cửa sổ chi tiết và bản in.
    auto* lesson = findClass(classes_, record.referenceId);
    QString html =
        "<html><head><style>"
        "body{font-family:'Arial';font-size:10pt;color:#172B4D;}"
        "h1{text-align:center;font-size:16pt;color:#0C338C;}"
        "h2{font-size:12pt;color:#164B9E;}"
        "table{border-collapse:collapse;width:100%;}"
        "td,th{border:1px solid #CBD8EB;padding:5px;}"
        "th{text-align:left;background:#EAF1FF;}"
        "</style></head><body><h1>Hợp đồng lớp học</h1>";
    html += "<p align='center'><b>" + value(record.id).toHtmlEscaped() + "</b> · " +
            value(record.issuedDate).toHtmlEscaped() + " · " + states[record.active ? 1 : 2] + "</p>";

    auto row = [&](QString title, QString text) {
        html += "<tr><th width='34%'>" + title + "</th><td>" + text.toHtmlEscaped() + "</td></tr>";
    };
    html += "<h2>Thông tin lớp học</h2><table>";
    row("Mã lớp", value(record.referenceId));
    row("Học sinh", studentLabel(record));
    row("Gia sư", tutorLabel(record));
    if (lesson) {
        row("Môn học", classSubject(*lesson));
        row("Ngày bắt đầu", value(lesson->getStartDate()));
        auto schedule = ScheduleEditor::summary(value(lesson->getSchedule()));
        row("Lịch học hiện tại", schedule.isEmpty() ? "Chưa xếp lịch" : schedule);
    }
    row("Học phí/giờ", money(record.hourlyRate));
    html += "</table><h2>Phí dịch vụ</h2><table>";
    row("Phí thỏa thuận", money(record.commission));
    row("Đã thu", money(service_.totalPaid(record.id)));
    row("Còn phải thu", record.active ? money(service_.outstanding(record.id)) : "Đã hủy, ngừng thu");
    if (!record.notes.empty()) row("Ghi chú", value(record.notes));
    html += "</table><h2>Lịch sử thanh toán</h2>";

    QString receipts;
    for (auto& payment : service_.payments()) {
        if (payment.contractId != record.id) continue;
        receipts += "<tr><td>" + value(payment.id).toHtmlEscaped() + "</td><td>" +
                    value(payment.paidDate).toHtmlEscaped() + "</td><td>" + money(payment.amount) +
                    "</td><td>" + value(payment.notes).toHtmlEscaped() + "</td></tr>";
    }
    if (receipts.isEmpty()) {
        html += "<p>Chưa ghi nhận khoản thanh toán.</p>";
    } else {
        html += "<table><thead><tr><th>Mã thu</th><th>Ngày thu</th><th>Số tiền</th>"
                "<th>Phương thức / Ghi chú</th></tr></thead>" + receipts + "</table>";
    }

    if (record.active) {
        html += "<h2>Xác nhận</h2><p>Các bên kiểm tra thông tin và thỏa thuận trước khi ký. "
                "Bản in này không thay thế hợp đồng đã ký.</p>"
                "<table><tr><td align='center'>ĐẠI DIỆN TRUNG TÂM<br/>(Ký, ghi rõ họ tên)<br/><br/><br/></td>"
                "<td align='center'>BÊN LIÊN QUAN<br/>(Ký, ghi rõ họ tên)<br/><br/><br/></td></tr></table>";
    } else {
        html += "<p>Hợp đồng đã hủy. Các khoản đã thu được giữ lại trong lịch sử.</p>";
    }
    return html + "</body></html>";
}

void ContractPage::viewDetails() {
    auto* record = selected();
    if (!record) return;

    QDialog dialog(this);
    dialog.setObjectName("contractDetails");
    dialog.setWindowTitle("Chi tiết hợp đồng " + value(record->id));
    dialog.setStyleSheet(editStyle());
    dialog.resize(660, 570);
    auto* layout = new QVBoxLayout(&dialog);
    auto* details = new QTextBrowser(&dialog);
    details->setObjectName("contractSummary");
    details->setStyleSheet("background:white;border:1px solid #CFDBEF;border-radius:8px;padding:10px;");
    details->setHtml(contractHtml(*record));
    layout->addWidget(details);

    auto* actions = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    actions->button(QDialogButtonBox::Close)->setText("Đóng");
    auto* pdf = actions->addButton("Xuất PDF", QDialogButtonBox::ActionRole);
    connect(pdf, &QPushButton::clicked, this, &ContractPage::exportPdf);
    connect(actions, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(actions);
    dialog.exec();
}

void ContractPage::exportPdf() {
    auto* record = selected();
    if (!record) return;
    QString title = "Hợp đồng lớp học " + value(record->id);
    QString html = contractHtml(*record);
    QFileDialog dialog(this, "Xuất hợp đồng PDF");
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setNameFilter("PDF (*.pdf)");
    dialog.setDefaultSuffix("pdf");
    dialog.selectFile("HopDong_" + value(record->id) + ".pdf");
    if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty()) return;
    QString name = dialog.selectedFiles().first();
    if (!name.endsWith(".pdf", Qt::CaseInsensitive)) {
        QMessageBox::warning(this, "Tên tệp không hợp lệ", "Hãy chọn tên tệp có đuôi .pdf.");
        return;
    }

    // Chỉ thay tệp có sẵn sau khi Qt đã ghi xong toàn bộ tài liệu.
    QSaveFile file(name);
    if (!file.open(QIODevice::WriteOnly)) {
        QMessageBox::warning(this, "Không thể tạo PDF", file.errorString());
        return;
    }
    {
        QPdfWriter writer(&file);
        writer.setPageSize(QPageSize(QPageSize::A4));
        writer.setResolution(200);
        writer.setTitle(title);
        QTextDocument document;
        document.setHtml(html);
        document.print(&writer);
    }
    if (file.size() <= 0 || !file.commit()) {
        QMessageBox::warning(this, "Xuất PDF thất bại", "Không thể ghi tệp PDF tại đường dẫn đã chọn.");
        return;
    }
    QMessageBox::information(this, "Đã xuất hợp đồng", "Đã tạo tệp PDF tại\n" + name);
}

void ContractPage::cancelContract() {
    auto* record = selected();
    if (!record || !record->active) return;
    string id = record->id;
    QString message = "Hủy hiệu lực hợp đồng " + value(id) + " của lớp " + value(record->referenceId) +
                      "?\nCác khoản đã thu được giữ nguyên. Hợp đồng không thể kích hoạt lại.";
    if (QMessageBox::question(this, "Hủy hiệu lực", message,
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
        return;
    }
    string error;
    if (!service_.cancel(id, error)) {
        QMessageBox::warning(this, "Không thể hủy hợp đồng", value(error));
        return;
    }
    renderTables();
    UiFeedback::notify(this, "Đã hủy hiệu lực hợp đồng " + value(id) + ".");
}

void ContractPage::deleteContract() {
    auto* record = selected();
    if (!record) return;
    string id = record->id;
    QString message = "Xóa hợp đồng " + value(id) + " của lớp " + value(record->referenceId) +
                      "?\nThao tác này không thể hoàn tác.";
    if (QMessageBox::question(this, "Xác nhận xóa", message,
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
        return;
    }
    string error;
    if (!service_.remove(id, error)) {
        QMessageBox::warning(this, "Không thể xóa hợp đồng", value(error));
        return;
    }
    renderTables();
    UiFeedback::notify(this, "Đã xóa hợp đồng " + value(id) + ".");
}
