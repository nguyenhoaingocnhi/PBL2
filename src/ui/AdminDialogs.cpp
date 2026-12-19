#include "MainWindow.h"

#include "ClassService.h"
#include "ContractService.h"
#include "ManagementUi.h"
#include "UiFeedback.h"

#include <QDialog>
#include <QFormLayout>
#include <QHeaderView>
#include <QLocale>
#include <QMessageBox>
#include <QScreen>
#include <QVBoxLayout>

using namespace ManagementUi;

// Chỉ những phiên bản cũ mới có hồ sơ bị xóa. Lớp đã khóa luôn nằm ở trang Lớp học.
bool MainWindow::hasLegacyRecords() {
    if (!FileManager::deletedStudents().empty() || !FileManager::deletedTutors().empty()) return true;
    ContractService ledger(students, tutors, classes);
    for (const auto& contract : ledger.deletedContracts())
        if (contract.type != "CLASS") return true;
    return false;
}

void MainWindow::showLegacyRecords() {
    QDialog dialog(this);
    dialog.setObjectName("legacyDialog");
    dialog.setWindowTitle("Khôi phục dữ liệu cũ");
    dialog.resize(QSize(780, 500).boundedTo(dialog.screen()->availableGeometry().size() - QSize(32, 64)));
    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(22, 20, 22, 20);
    layout->setSpacing(12);

    auto* title = new QHBoxLayout;
    title->addWidget(lineIcon("file-text", QColor(BLUE), 24));
    title->addWidget(label("Khôi phục dữ liệu cũ", 21, true), 1);
    auto* count = label("", 13, true, BLUE);
    title->addWidget(count);
    layout->addLayout(title);
    auto* hint = label("Khôi phục hồ sơ và hợp đồng riêng từ phiên bản trước. Để mở khóa lớp, vào mục Lớp học.",
                       13, false, TEXT_SUBTLE);
    hint->setWordWrap(true);
    layout->addWidget(hint);

    enum Category { All, StudentRow, TutorRow, ContractRow };
    auto* filters = new QHBoxLayout;
    auto* kind = new QComboBox;
    kind->setObjectName("legacyCategory");
    kind->setAccessibleName("Lọc theo loại bản ghi");
    kind->addItems({"Tất cả", "Học sinh", "Gia sư", "Hợp đồng"});
    kind->setMinimumSize(148, 38);
    auto* search = searchField("Tìm theo mã, tên hoặc số điện thoại");
    search->setObjectName("legacySearch");
    search->setMinimumHeight(38);
    filters->addWidget(kind);
    filters->addWidget(search, 1);
    layout->addLayout(filters);

    auto* table = new QTableWidget(0, 4);
    table->setObjectName("legacyTable");
    table->setHorizontalHeaderLabels({"LOẠI", "MÃ", "NỘI DUNG", "THÔNG TIN LIÊN QUAN"});
    styleTable(table);
    table->verticalHeader()->setDefaultSectionSize(44);
    table->setColumnWidth(0, 125);
    table->setColumnWidth(1, 106);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    layout->addWidget(table, 1);
    auto* empty = label("", 15, true, TEXT_MUTED);
    empty->setAlignment(Qt::AlignCenter);
    layout->addWidget(empty, 1);

    auto* actions = new QHBoxLayout;
    auto* feedback = label("", 13, true, "#047864");
    actions->addWidget(feedback, 1);
    auto* close = new QPushButton("Đóng");
    close->setMinimumSize(94, 40);
    close->setAutoDefault(false);
    auto* restore = new QPushButton("Khôi phục");
    restore->setObjectName("legacyRestore");
    styleBannerButton(restore);
    restore->setAutoDefault(false);
    actions->addWidget(close);
    actions->addWidget(restore);
    layout->addLayout(actions);

    ClassService service(students, tutors, classes);
    ContractService ledger(students, tutors, classes);
    auto filter = [&] {
        table->clearSelection();
        restore->setEnabled(false);
        feedback->clear();
        int visible = 0;
        for (int row = 0; row < table->rowCount(); ++row) {
            int category = table->item(row, 0)->data(Qt::UserRole).toInt();
            QStringList fields;
            for (int col = 0; col < table->columnCount(); ++col) fields << table->item(row, col)->text();
            bool show = (kind->currentIndex() == All || kind->currentIndex() == category) &&
                        matchesSearch(fields.join(" "), search->text());
            table->setRowHidden(row, !show);
            if (show) ++visible;
        }
        count->setText(QString("%1 bản ghi").arg(visible));
        table->setVisible(visible > 0);
        empty->setText(table->rowCount() ? "Không tìm thấy bản ghi phù hợp." : "Đã khôi phục hết dữ liệu cũ.");
        empty->setVisible(visible == 0);
    };
    auto fill = [&] {
        table->setRowCount(0);
        auto add = [&](Category category, const string& id, QString name, QString details) {
            int row = table->rowCount();
            table->insertRow(row);
            auto* type = new QTableWidgetItem(kind->itemText(category));
            type->setData(Qt::UserRole, int(category));
            table->setItem(row, 0, type);
            auto* code = new QTableWidgetItem(QString::fromStdString(id));
            code->setForeground(QColor(BLUE));
            table->setItem(row, 1, code);
            table->setItem(row, 2, new QTableWidgetItem(name));
            table->setItem(row, 3, new QTableWidgetItem(details));
        };
        for (auto& student : FileManager::deletedStudents())
            add(StudentRow, student.getPersonID(), QString::fromStdString(student.getFullName()),
                QString::fromStdString("Khối " + student.getGrade() + "  ·  " + student.getPhone()));
        for (auto& tutor : FileManager::deletedTutors())
            add(TutorRow, tutor.getPersonID(), QString::fromStdString(tutor.getFullName()),
                QString::fromStdString(tutor.getPhone()));
        for (const auto& contract : ledger.deletedContracts()) {
            if (contract.type == "CLASS") continue;
            add(ContractRow, contract.id, QString::fromStdString("Hợp đồng " + contract.referenceId),
                QString::fromStdString(contract.issuedDate) + (contract.active ? "  ·  Có hiệu lực" : "  ·  Đã hủy"));
        }
        filter();
    };
    connect(close, &QPushButton::clicked, &dialog, &QDialog::reject);
    connect(search, &QLineEdit::textChanged, &dialog, filter);
    connect(kind, &QComboBox::currentIndexChanged, &dialog, filter);
    connect(table, &QTableWidget::itemSelectionChanged, &dialog, [=] {
        restore->setEnabled(!table->selectedItems().isEmpty());
    });
    connect(restore, &QPushButton::clicked, &dialog, [&] {
        auto selected = table->selectedItems();
        if (selected.isEmpty()) return;
        int row = selected.first()->row();
        auto* type = table->item(row, 0);
        auto code = table->item(row, 1)->text();
        string id = code.toStdString(), error;
        QString message = QString("Khôi phục %1 %2 (%3)?")
                              .arg(type->text().toLower(), code, table->item(row, 2)->text());
        if (QMessageBox::question(&dialog, "Xác nhận khôi phục", message,
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
        bool ok = false;
        switch (type->data(Qt::UserRole).toInt()) {
            case StudentRow: ok = service.restoreStudent(id, error); break;
            case TutorRow: ok = service.restoreTutor(id, error); break;
            case ContractRow: ok = ledger.restore(id, error); break;
        }
        if (!ok) {
            QMessageBox::warning(&dialog, "Không thể khôi phục", QString::fromStdString(error));
            return;
        }
        currentMatchedStudent = nullptr;
        currentMatchedTutor = nullptr;
        refreshAll();
        fill();
        legacyRecordsButton->setVisible(hasLegacyRecords());
        feedback->setText("Đã khôi phục " + code + ".");
    });
    fill();
    search->setFocus();
    dialog.exec();
}

void MainWindow::changePassword() {
    QDialog dialog(this);
    dialog.setWindowTitle("Đổi mật khẩu quản trị");
    dialog.setObjectName("adminPasswordDialog");
    dialog.setMinimumWidth(440);
    auto* form = new QFormLayout(&dialog);
    form->setContentsMargins(22, 20, 22, 20);
    form->setVerticalSpacing(12);
    auto* account = label("Tài khoản  ·  " + adminName, 16, true, TEXT_MAIN);
    account->setTextFormat(Qt::PlainText);
    account->setWordWrap(true);
    form->addRow(lineIcon("user-round", QColor(BLUE), 22), account);
    auto password = [&](QString title, QString name) {
        auto* field = new QLineEdit;
        field->setObjectName(name);
        field->setAccessibleName(title);
        field->setEchoMode(QLineEdit::Password);
        field->setMinimumHeight(35);
        form->addRow(title, field);
        return field;
    };
    auto* current = password("Mật khẩu hiện tại", "currentPassword");
    auto* next = password("Mật khẩu mới", "newPassword");
    auto* repeat = password("Nhập lại mật khẩu", "repeatPassword");
    auto* feedback = label("", 12, true, "#BC253E");
    feedback->setWordWrap(true);
    form->addRow(feedback);
    auto* buttons = new QHBoxLayout;
    auto* cancel = new QPushButton("Hủy");
    cancel->setAutoDefault(false);
    cancel->setMinimumSize(90, 42);
    auto* save = new QPushButton("Đổi mật khẩu");
    save->setObjectName("saveAdminPassword");
    styleBannerButton(save);
    save->setDefault(true);
    buttons->addStretch();
    buttons->addWidget(cancel);
    buttons->addWidget(save);
    form->addRow(buttons);
    connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    for (auto* field : {current, next, repeat})
        connect(field, &QLineEdit::textChanged, feedback, &QLabel::clear);
    connect(save, &QPushButton::clicked, &dialog, [&] {
        auto invalid = [feedback](QLineEdit* field, const QString& message) {
            feedback->setText(message);
            field->setFocus();
            field->selectAll();
        };
        const auto value = next->text();
        if (current->text().isEmpty()) {
            invalid(current, "Vui lòng nhập mật khẩu hiện tại.");
        } else if (value.trimmed().toUcs4().size() < 6 || value.contains('|') ||
                   value.contains('\r') || value.contains('\n')) {
            invalid(next, "Mật khẩu mới cần ít nhất 6 ký tự, không có dấu | hoặc xuống dòng.");
        } else if (value == current->text()) {
            invalid(next, "Hãy chọn mật khẩu khác mật khẩu hiện tại.");
        } else if (value != repeat->text()) {
            invalid(repeat, "Hai lần nhập mật khẩu mới chưa khớp.");
        } else if (!FileManager::changeAdminPassword(adminName.toStdString(), current->text().toStdString(),
                                                     value.toStdString())) {
            invalid(current, "Kiểm tra mật khẩu hiện tại và quyền ghi dữ liệu.");
        } else {
            dialog.accept();
        }
    });
    if (dialog.exec() == QDialog::Accepted) UiFeedback::notify(this, "Đã cập nhật mật khẩu quản trị.");
}
