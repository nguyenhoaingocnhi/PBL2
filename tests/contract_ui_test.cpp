#include "ContractPage.h"
#include "FileManager.h"
#include "StatisticsView.h"

#include <QApplication>
#include <QDate>
#include <QDialog>
#include <QFile>
#include <QFileDialog>
#include <QLocale>
#include <QMessageBox>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QTimer>
#include <cstdlib>
#include <iostream>
#include <optional>

namespace {
void check(bool ok, const char* description) {
    if (!ok) {
        std::cerr << "FAIL | " << description << '\n';
        std::exit(1);
    }
}

template<class Widget>
Widget* control(QWidget* parent, const char* name) {
    auto* result = parent->findChild<Widget*>(QString::fromLatin1(name));
    check(result != nullptr, name);
    return result;
}

QWidget* actions(QTableWidget* table, const QString& id) {
    for (int row = 0; row < table->rowCount(); ++row)
        if (table->item(row, 0)->data(Qt::UserRole).toString() == id)
            return table->cellWidget(row, 6);
    check(false, "missing contract row");
    return nullptr;
}

// Kiểm tra chính nội dung dùng chung cho cửa sổ chi tiết và bản in.
QString details(QTableWidget* table, const QString& id, bool canVoid) {
    QString summary;
    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        check(dialog && dialog->objectName() == "contractDetails", "details did not open");
        summary = control<QTextBrowser>(dialog, "contractSummary")->toPlainText();
        check(bool(dialog->findChild<QPushButton*>("voidPayment")) == canVoid, "void action");
        dialog->reject();
    });
    control<QPushButton>(actions(table, id), "contractView")->click();
    check(!summary.isEmpty(), "missing contract summary");
    return summary;
}
} // namespace

int main(int argc, char** argv) {
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc, argv);
    QTimer::singleShot(15000, [] { check(false, "unexpected modal dialog"); });
    QTemporaryDir data;
    check(data.isValid(), "temporary directory");
    FileManager::setDataDirectory(data.path().toStdString());
    auto writeLedger = [&](QString text) {
        QFile file(data.filePath("contracts.txt"));
        check(file.open(QIODevice::WriteOnly | QIODevice::Truncate), "open ledger fixture");
        const auto bytes = text.toUtf8();
        check(file.write(bytes) == bytes.size(), "write ledger fixture");
    };
    auto today = QDate::currentDate();
    const QString ledger = QString(
        "C|CTC1|CLASS|LH001|%1|150000|400000|1|\n"
        "C|CTS1|STUDENT|SV001|%1|0|100000|1|\n"
        "C|CTT1|TUTOR|GS001|%1|0|200000|0|\n"
        "P|PAY1|CTC1|%1|150000|\n"
        "P|PAY2|CTS1|%1|50000|\n"
        "P|PAY3|CTT1|%1|60000|\n").arg(today.toString("dd/MM/yyyy"));
    writeLedger(ledger);

    Student student;
    student.setPersonID("SV001");
    student.setFullName("Minh Anh");
    Tutor tutor;
    tutor.setPersonID("GS001");
    tutor.setFullName("Gia Bảo");
    TutoringClass lesson("LH001", "SV001", "GS001", "10 - Toán", "T2 18:00-19:00", "05/01/2026",
                         TutoringClass::OPEN, "150000", "01/01/2026", "01/01/2026", "10");
    Vector<Student*> students{&student};
    Vector<Tutor*> tutors{&tutor};
    Vector<TutoringClass*> classes{&lesson};
    ContractPage page(students, tutors, classes);
    StatisticsView stats;
    auto refreshStats = [&] { stats.refresh(students, tutors, classes, 0, 0, &page); };
    QObject::connect(&page, &ContractPage::ledgerChanged, &stats, refreshStats);
    refreshStats();

    auto* table = control<QTableWidget>(&page, "contractTable_CLASS");
    auto* count = control<QLabel>(&stats, "statContractsCount");
    auto* monthly = control<QLabel>(&stats, "statMonthlyRevenue");
    auto amount = [](qint64 x) { return QLocale(QLocale::Vietnamese).toString(x) + " đ"; };
    check(page.ledgerAvailable() && page.ledgerNotice().isEmpty(), "ledger should be writable");
    check(table->rowCount() == 3 && count->text() == "3", "all contract types in both views");
    for (int row = 0; row < table->rowCount(); ++row) {
        const auto labels = table->cellWidget(row, 0)->findChildren<QLabel*>();
        check(labels.size() == 1 && labels.first()->text() == table->item(row, 0)->data(Qt::UserRole).toString(),
              "contract column shows only the contract ID");
    }
    check(page.activeContractCount() == 2 && page.totalPaid() == 260000, "active and paid totals");
    check(control<QLabel>(&page, "contractCollected")->text() == amount(260000) &&
          monthly->text() == amount(260000), "monthly revenue includes individual receipts");
    check(control<QLabel>(&page, "contractOutstanding")->text() == amount(300000), "unpaid total");
    check(actions(table, "CTC1")->findChild<QPushButton*>("toggleContractLock") &&
          !actions(table, "CTS1")->findChild<QPushButton*>("toggleContractLock") &&
          !actions(table, "CTT1")->findChild<QPushButton*>("toggleContractLock"), "class-only lock");
    check(!control<QPushButton>(actions(table, "CTT1"), "contractPay")->isEnabled(), "cancelled payment");
    const auto studentText = details(table, "CTS1", true);
    const auto tutorText = details(table, "CTT1", true);
    check(studentText.contains("Minh Anh") && studentText.contains("Hợp đồng riêng") &&
          !studentText.contains("Mã lớp") && !studentText.contains("Gia Bảo"), "student agreement");
    check(tutorText.contains("Gia Bảo") && !tutorText.contains("mở khóa lớp") &&
          !tutorText.contains("Minh Anh"), "cancelled tutor agreement");
    const auto classText = details(table, "CTC1", true);
    check(classText.contains(today.toString("dd/MM/yyyy")), "issue date remains in contract details");
    check(classText.contains("LH001") && classText.contains(amount(400000)) && !classText.contains("2 ×"),
          "existing class fee is shown without a misleading calculation");

    QTimer::singleShot(0, [] {
        auto* modal = QApplication::activeModalWidget();
        check(modal && !modal->findChild<QLabel*>("contractClass"), "legacy edit without class");
        auto* fee = control<QLineEdit>(modal, "contractCommission");
        auto* save = control<QPushButton>(modal, "saveContract");
        fee->setText("49999");
        check(!save->isEnabled(), "fee cannot be below paid amount");
        fee->setText("100000");
        control<QLineEdit>(modal, "contractNotes")->setText("Biên nhận <cũ>");
        save->click();
    });
    control<QPushButton>(actions(table, "CTS1"), "contractEdit")->click();
    check(details(table, "CTS1", true).contains("Biên nhận <cũ>"), "edit and escape legacy notes");

    const QString pdfPath = data.filePath("student.pdf");
    QTimer::singleShot(0, [&] {
        auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
        check(dialog != nullptr, "PDF save dialog");
        dialog->selectFile(pdfPath);
        QTimer::singleShot(0, [] {
            auto* confirmation = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            check(confirmation && confirmation->icon() == QMessageBox::Information, "PDF saved");
            confirmation->accept();
        });
        static_cast<QDialog*>(dialog)->accept();
    });
    control<QPushButton>(actions(table, "CTS1"), "contractPdf")->click();
    QFile pdf(pdfPath);
    check(pdf.open(QIODevice::ReadOnly) && pdf.size() > 1000 && pdf.read(5) == "%PDF-", "valid PDF output");
    pdf.close();

    auto* type = control<QComboBox>(&page, "contractTypeFilter");
    type->setCurrentIndex(type->findData("TUTOR"));
    check(table->rowCount() == 1 && actions(table, "CTT1"), "filter by contract type");
    type->setCurrentIndex(0);
    auto* byClass = control<QComboBox>(&page, "contractClassFilter");
    byClass->setCurrentIndex(byClass->findData("LH001"));
    control<QPushButton>(&page, "managementSearchButton")->click();
    check(table->rowCount() == 1 && actions(table, "CTC1"), "class filter excludes individuals");
    control<QPushButton>(&page, "managementClearButton")->click();

    // Thu phần còn lại trên hợp đồng riêng, đối chiếu sổ thật trong thư mục tạm.
    QTimer::singleShot(0, [] {
        auto* modal = QApplication::activeModalWidget();
        check(modal != nullptr, "payment dialog");
        control<QPushButton>(modal, "savePayment")->click();
    });
    control<QPushButton>(actions(table, "CTS1"), "contractPay")->click();
    check(monthly->text() == amount(310000) && page.totalPaid() == 310000, "refresh after payment");
    ContractService stored(students, tutors, classes);
    check(stored.totalPaid("CTS1") == 100000 && stored.totalPaid("CTC1") == 150000, "correct receipt link");

    // Hủy phiếu cũ trên hợp đồng đã hủy chỉ điều chỉnh doanh thu, không mở lại công nợ.
    QTimer::singleShot(0, [] {
        QTimer::singleShot(0, [] {
            auto* modal = QApplication::activeModalWidget();
            auto* save = control<QPushButton>(modal, "confirmVoidPayment");
            check(!save->isEnabled(), "a cancellation requires a reason");
            control<QLineEdit>(modal, "voidPaymentReason")->setText("Nhập nhầm");
            QTimer::singleShot(0, [] {
                auto* alert = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
                check(alert && alert->defaultButton() == alert->button(QMessageBox::No), "safe void default");
                alert->button(QMessageBox::Yes)->click();
            });
            save->click();
        });
        control<QPushButton>(QApplication::activeModalWidget(), "voidPayment")->click();
    });
    control<QPushButton>(actions(table, "CTT1"), "contractView")->click();
    check(monthly->text() == amount(250000) && page.totalPaid() == 250000 &&
          control<QLabel>(&page, "contractOutstanding")->text() == amount(250000), "void totals");
    check(details(table, "CTT1", false).contains("Nhập nhầm"), "void history");

    auto* refresh = control<QPushButton>(&page, "contractRefresh");
    writeLedger(ledger + "DELETED|C|CTC2|CLASS|LH001|01/01/2026|150000|100000|1|\n");
    refresh->click();
    check(page.ledgerAvailable() && !page.ledgerNotice().isEmpty(), "readable, conflicting ledger");
    auto* row = actions(table, "CTC1");
    for (auto name : {"contractPay", "contractEdit", "toggleContractLock"})
        check(!control<QPushButton>(row, name)->isEnabled(), "read-only actions");
    check(details(table, "CTC1", false).contains("LH001"), "read-only details");

    writeLedger("invalid\n");
    refresh->click();
    check(!page.ledgerAvailable() && table->rowCount() == 0, "clear stale rows");
    check(count->text() == "—" && monthly->text() == "—" && !page.totalPaid(), "clear stale totals");
    check(!control<QLabel>(&stats, "statsLedgerNotice")->isHidden(), "show data error");
    writeLedger(ledger);
    refresh->click();
    check(page.ledgerAvailable() && table->rowCount() == 3 && monthly->text() == amount(260000) &&
          control<QLabel>(&stats, "statsLedgerNotice")->isHidden(), "reload after repairing ledger");

    writeLedger(ledger + "DELETED|C|CTT2|TUTOR|GS001|01/01/2026|0|20000|1|Đã khôi phục\n");
    ContractService recovery(students, tutors, classes);
    std::string error;
    check(recovery.restore("CTT2", error), "restore individual agreement");
    refresh->click();
    check(count->text() == "4" && table->rowCount() == 4 &&
          details(table, "CTT2", false).contains("Đã khôi phục"), "show restored agreement");

    // Một tiến trình khác thay sổ khi cửa sổ thu tiền đang mở.
    QTimer::singleShot(0, [&] {
        writeLedger("invalid\n");
        QTimer::singleShot(0, [] {
            auto* alert = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            check(alert != nullptr, "refuse payment on stale ledger");
            alert->accept();
        });
        control<QPushButton>(QApplication::activeModalWidget(), "savePayment")->click();
    });
    control<QPushButton>(actions(table, "CTC1"), "contractPay")->click();
    check(!page.ledgerAvailable() && table->rowCount() == 0 && monthly->text() == "—", "stale payment");

    // Bộ lọc phí 0 chỉ cần khi còn dữ liệu cũ tương ứng.
    writeLedger("C|CTS1|STUDENT|SV001|01/01/2026|0|0|1|\n");
    refresh->click();
    auto* paymentFilter = control<QComboBox>(&page, "contractPaymentFilter");
    paymentFilter->setCurrentIndex(paymentFilter->findText("Phí 0 đ"));
    check(paymentFilter->currentIndex() > 0 &&
          !control<QPushButton>(actions(table, "CTS1"), "contractPay")->isEnabled(), "legacy zero fee");

    // Dùng cùng cách lập hợp đồng với luồng tạo lớp, chưa nhập hoặc sửa phí.
    writeLedger({});
    ContractService fresh(students, tutors, classes);
    std::optional<std::string> content;
    check(fresh.prepareClassContract("LH001", false, content, error) && content, "create class contract");
    writeLedger(QString::fromStdString(*content));
    refresh->click();
    check(paymentFilter->currentIndex() == 0 && paymentFilter->findText("Phí 0 đ") < 0, "class fee filter");
    const auto feeText = amount(300000) + " (2 × " + amount(150000) + ")";
    check(table->rowCount() == 1 && table->cellWidget(0, 3)->findChild<QLabel*>()->text() == amount(300000)
          && control<QLabel>(&page, "contractOutstanding")->text() == amount(300000)
          && details(table, "CTC1", false).contains(feeText), "fixed fee on list, details and PDF");
    auto* pay = control<QPushButton>(actions(table, "CTC1"), "contractPay");
    check(pay->isEnabled(), "payment available immediately");
    QTimer::singleShot(0, [] {
        auto* modal = QApplication::activeModalWidget();
        check(modal && control<QLineEdit>(modal, "paymentAmount")->text() == "300000", "full payment preset");
        control<QPushButton>(modal, "savePayment")->click();
    });
    pay->click();
    check(page.totalPaid() == 300000 && !control<QPushButton>(actions(table, "CTC1"), "contractPay")->isEnabled(),
          "full fixed fee collected");
    QTimer::singleShot(0, [&] {
        auto* modal = QApplication::activeModalWidget();
        check(modal && control<QLabel>(modal, "contractCommission")->text() == feeText &&
              !modal->findChild<QLineEdit*>("contractCommission") && !modal->findChild<QComboBox*>("contractFees"),
              "class fee is read-only");
        control<QLineEdit>(modal, "contractNotes")->setText("Đã đối chiếu");
        control<QPushButton>(modal, "saveContract")->click();
    });
    control<QPushButton>(actions(table, "CTC1"), "contractEdit")->click();
    refresh->click();
    const auto edited = details(table, "CTC1", true);
    check(edited.contains(feeText) && edited.contains("Đã đối chiếu"), "notes editable with fixed class fee");
    FileManager::setDataDirectory("");
}
