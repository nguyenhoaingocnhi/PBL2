#include "GradeUtils.h"
#include "MainWindow.h"
#include "LoginWindow.h"
#include "ManagementUi.h"

#include <QApplication>
#include <QDateEdit>
#include <QDialog>
#include <QSignalBlocker>
#include <QEventLoop>
#include <QFile>
#include <QMessageBox>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>
#include <cstdlib>
#include <iostream>

namespace {
void check(bool condition, const char* step) {
    if (!condition) {
        std::cerr << "FAIL: " << step << std::endl;
        std::exit(1);
    }
}

template<class T>
T* control(QWidget* parent, const char* name) {
    auto* widget = parent->findChild<T*>(name);
    check(widget, name);
    return widget;
}
}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QTemporaryDir data;
    check(data.isValid(), "create test directory");
    app.setOrganizationName("TutorFlowTest");
    app.setApplicationName("AdminUi");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, data.path());
    FileManager::setDataDirectory(data.path().toStdString());
    auto save = [&](QString fileName, QString text) {
        QFile file(data.filePath(fileName));
        check(file.open(QIODevice::WriteOnly), "open fixture");
        const auto bytes = text.toUtf8();
        check(file.write(bytes) == bytes.size(), "write fixture");
    };
    const auto today = QDate::currentDate();
    const int year = GradeUtils::schoolYear(today.year(), today.month());
    save("admin.txt", "test_admin|test-account-123\n");
    save("student.txt",
         QString("SV001|Nguyễn An|0900000001|Đà Nẵng|Nam|01/01/2015|5|Toán,Tiếng Anh|T2 18:00-19:00|Giỏi||100000||false|area=Hải Châu|gradeYear=%1\n"
                 "SV002|Lê Chi|0900000003|Đà Nẵng|Nữ|01/01/2015|5|Toán,Tiếng Anh|T2 19:00-20:00|Giỏi||150000||false|area=Hải Châu|gradeYear=%1\n"
                 "SV003|Hà Mai|0900000004|Đà Nẵng|Nữ|01/01/2015|5||T3 18:00-19:00|Giỏi||100000||false|area=Hải Châu|gradeYear=%1\n"
                 "SV005|Vũ Hà|0900000007|Đà Nẵng|Nữ|01/01/2015|5|Toán|T2 20:00-22:00|Giỏi||150000||false|area=Hải Châu|gradeYear=%1\n"
                 "DELETED|SV004|Phạm Lan|0900000005|Đà Nẵng|Nữ|01/01/2015|5|Toán|T4 18:00-19:00|Giỏi||150000||false|area=Hải Châu|gradeYear=%1\n").arg(year));
    save("tutor.txt",
         "GS001|Trần Bình|0900000002|Đà Nẵng|Nam|01/01/1990|Toán,Tiếng Anh|Đại học|5||120000|T2 18:00-22:00|Hải Châu|true|2|grades=5\n"
         "GS002|Ngô Minh|123|Đà Nẵng|Nam|01/01/1990|Toán|Đại học|5||0|T3 18:00-19:00|Hải Châu|true|0|grades=5\n"
         "GS004|Mai Sơn|0900000008|Đà Nẵng|Nam|01/01/1990|Toán|Đại học|5||145000|T2 20:00-22:00|Hải Châu|true|0|grades=5\n"
         "DELETED|GS003|Lê Tú|0900000006|Đà Nẵng|Nam|01/01/1990|Toán|Đại học|5||120000|T4 18:00-19:00|Hải Châu|true|0|grades=5\n");
    save("class.txt", "LH001|SV001|GS001|5 - Toán|T2 18:00-19:00|05/01/2026|Đang mở|120000|01/01/2026|05/01/2026|5||\n"
                      "LH002|SV002|GS001|5 - Toán|T2 19:00-20:00|31/01/2095|Đang mở|120000|01/01/2026|05/01/2026|5||\n"
                      "LOCKED|LH003|SV004|GS003|5 - Toán|T4 18:00-19:00|07/01/2026|Đang mở|120000|01/01/2026|07/01/2026|5||\n");
    const QString ledger = "C|CTC1|CLASS|LH001|05/01/2026|120000|250000|1|\n"
                           "C|CTC2|CLASS|LH002|05/01/2026|120000|%1|1|\n"
                           "C|CTC3|CLASS|LH003|07/01/2026|120000|%2|0||CLASS\n"
                           "P|PAY1|CTC1|05/01/2026|100000|\n";
    save("contracts.txt", ledger.arg(180000).arg(0));
    const auto readLedger = [&] {
        QFile file(data.filePath("contracts.txt"));
        check(file.open(QIODevice::ReadOnly), "read contract ledger");
        return QString::fromUtf8(file.readAll());
    };
    const QString migrated = ledger.arg(240000).arg(240000);

    QTimer guard;
    QString expectedProfile;
    QObject::connect(&guard, &QTimer::timeout, [&] {
        if (auto* warning = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
            if (!expectedProfile.isEmpty() && warning->icon() == QMessageBox::Question &&
                warning->text().contains(expectedProfile) && warning->button(QMessageBox::Yes)) {
                check(warning->defaultButton() == warning->button(QMessageBox::No), "safe lock default");
                expectedProfile.clear();
                warning->button(QMessageBox::Yes)->click();
                return;
            }
            std::cerr << warning->text().toStdString() << std::endl;
            check(false, "unexpected pop-up");
        }
    });
    guard.start(30);
    {
        LoginWindow login;
        login.show();
        auto* username = control<QLineEdit>(&login, "adminUsername");
        auto* password = control<QLineEdit>(&login, "adminPassword");
        auto* submit = control<QPushButton>(&login, "adminLogin");
        control<QCheckBox>(&login, "rememberAccount")->setChecked(true);
        username->setText("test_admin");
        password->setText("wrong");
        submit->click();
        check(login.isVisible() && !QSettings().contains("login/username"), "reject invalid login");
        password->setText("test-account-123");
        submit->click();
        MainWindow* admin = nullptr;
        for (auto* widget : QApplication::topLevelWidgets())
            if (auto* main = qobject_cast<MainWindow*>(widget)) admin = main;
        check(admin && admin->isVisible() && !login.isVisible(), "open only after successful login");
        check(password->text().isEmpty() && !QSettings().contains("login/password") &&
              QSettings().value("login/username").toString() == "test_admin", "remember username only");

        MainWindow& window = *admin;
        window.resize(1000, 640);
        app.processEvents();
        check(FileManager::storageError().empty(), "read fixtures");
        const auto openingLedger = readLedger();
        check(openingLedger.endsWith(migrated), "recalculate both fees without receipts, preserve paid contract");
        auto* pages = control<QStackedWidget>(&window, "contentStack");
        auto* noSlots = control<QLabel>(&window, "dashboardNoSchedule");
        check(noSlots->isVisible() && noSlots->text().endsWith('2'), "exhausted schedule on dashboard");
        check(!window.findChild<QPushButton*>("reviewClasses") &&
              !window.findChild<QPushButton*>("reviewClassList"), "no separate review buttons");
        control<QPushButton>(&window, "dashboardAllClasses")->click();
        app.processEvents();
        check(pages->currentIndex() == 4, "open all classes directly");
        auto* table = control<QTableWidget>(&window, "classTable");
        check(table->rowCount() == 3, "show open and archived classes");
        check(table->cellWidget(0, 5)->accessibleName().contains("18:00-19:00"),
              "full lesson hours available even in narrow columns");
        auto checkEditor = [&](QString id, bool expectWarning) {
            int row = 0;
            for (; row < table->rowCount(); ++row) {
                auto* code = qobject_cast<QLabel*>(table->cellWidget(row, 0));
                if (code && code->text() == id) break;
            }
            check(row < table->rowCount() && !table->isRowHidden(row), "find class by id");
            auto* actions = table->cellWidget(row, table->columnCount() - 1);
            check(actions, "class actions");
            bool opened = false;
            QTimer::singleShot(0, &window, [&] {
                auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                check(dialog && dialog->findChild<QPushButton*>("saveClass"), "open class editor directly");
                auto* warning = dialog->findChild<QLabel*>("classWarning");
                if (expectWarning)
                    check(warning && warning->isVisible() && warning->text().contains("ngân sách"),
                          "budget warning inside the affected class");
                else
                    check(!warning || !warning->isVisible(), "no warning on the other class");
                if (id == "LH002") {
                    auto* date = control<QDateEdit>(dialog, "classDate");
                    auto* first = control<QLabel>(dialog, "firstLessonHint");
                    const auto next = date->date().addDays(7);
                    date->setDate(next);
                    check(first->text().contains(next.toString("dd/MM/yyyy")), "show first lesson");
                    // Mô phỏng kết quả tính lại khi lưu khác với ngày đang hiển thị.
                    {
                        QSignalBlocker silent(date);
                        date->setDate(next.addDays(7));
                    }
                    control<QPushButton>(dialog, "saveClass")->click();
                    check(dialog->isVisible() && first->text().contains(next.addDays(7).toString("dd/MM/yyyy")) &&
                          first->text().contains("xác nhận"), "review changed first lesson before saving");
                }
                opened = true;
                dialog->reject();
            });
            control<QPushButton>(actions, "classEdit")->click();
            check(opened, "class editor opened synchronously");
        };
        checkEditor("LH001", true);
        checkEditor("LH002", false);

        auto* classPage = pages->currentWidget();
        auto* byStudent = control<QLineEdit>(classPage, "classStudentFilter");
        auto* byClass = control<QComboBox>(classPage, "classIdFilter");
        auto* reset = control<QPushButton>(classPage, "managementClearButton");
        const auto waitForSearch = [] {
            QEventLoop loop;
            QTimer::singleShot(450, &loop, &QEventLoop::quit);
            loop.exec();
        };
        auto* find = control<QPushButton>(classPage, "managementSearchButton");
        byStudent->setFocus();
        app.processEvents();
        byStudent->insert("SV001");
        waitForSearch();
        check(table->rowCount() == 3, "typing does not automatically filter");
        byStudent->returnPressed();
        check(table->rowCount() == 1 && qobject_cast<QLabel*>(table->cellWidget(0, 0))->text() == "LH001",
              "enter applies the search text");
        reset->click();
        check(table->rowCount() == 3 && byStudent->text().isEmpty(), "reset restores the list");
        byClass->setCurrentIndex(byClass->findData("LH002"));
        byClass->activated(byClass->currentIndex());
        waitForSearch();
        check(table->rowCount() == 3, "selecting an ID waits for search");
        find->click();
        check(table->rowCount() == 1 && qobject_cast<QLabel*>(table->cellWidget(0, 0))->text() == "LH002",
              "search button applies the selected ID");
        reset->click();
        // Lớp đã khóa vẫn tra được cả hai tên, nhưng hồ sơ lưu trữ không được ghép lại.
        byStudent->setText("Phạm Lan");
        control<QLineEdit>(classPage, "classTutorFilter")->setText("Lê Tú");
        find->click();
        check(table->rowCount() == 1, "search locked class by both archived names");
        auto rowText = [&](int col) {
            auto* value = qobject_cast<QLabel*>(table->cellWidget(0, col));
            return value ? value->text() : QString();
        };
        check(rowText(0) == "LH003" && rowText(1) == "Phạm Lan" && rowText(2) == "Lê Tú",
              "archived names on locked row");
        auto* archivedActions = table->cellWidget(0, table->columnCount() - 1);
        check(!control<QPushButton>(archivedActions, "toggleClassLock")->isEnabled(),
              "must restore archived profiles before unlocking");
        bool viewed = false;
        QTimer::singleShot(0, &window, [&] {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            check(dialog && !dialog->findChild<QPushButton*>("saveClass"), "read-only class details");
            QString text;
            for (auto* value : dialog->findChildren<QLabel*>()) text += value->text();
            check(text.contains("Phạm Lan") && text.contains("Lê Tú") && text.contains("18:00"),
                  "archived names and saved schedule in class details");
            viewed = true;
            dialog->reject();
        });
        control<QPushButton>(archivedActions, "classEdit")->click();
        check(viewed && control<QComboBox>(&window, "matchStudentCombo")->findData("SV004") < 0 &&
              control<QTableWidget>(&window, "studentTable")->rowCount() == 4 &&
              control<QTableWidget>(&window, "tutorTable")->rowCount() == 3,
              "viewing history leaves active profile lists unchanged");
        reset->click();
        // Các hồ sơ cũ vẫn có thể đổi trạng thái dù thiếu môn hoặc điện thoại sai định dạng.
        auto checkProfileLock = [&](QTableWidget* list, QString id, const char* button, int statusColumn,
                                    QString locked, QString unlocked) {
            for (const auto& expected : {locked, unlocked}) {
                int row = 0;
                for (; row < list->rowCount(); ++row) {
                    auto* code = qobject_cast<QLabel*>(list->cellWidget(row, 0));
                    if (code && code->text() == id) break;
                }
                check(row < list->rowCount(), "find legacy profile");
                auto* actions = list->cellWidget(row, list->columnCount() - 1);
                check(actions, "profile actions");
                expectedProfile = id;
                control<QPushButton>(actions, button)->click();
                check(expectedProfile.isEmpty(), "profile confirmation shown");
                auto* status = list->cellWidget(row, statusColumn);
                auto* badge = status ? status->findChild<QLabel*>() : nullptr;
                check(badge && badge->text().endsWith(expected), "legacy profile state after toggle");
            }
        };
        for (int index = 0; index < 7; ++index) {
            auto name = QString("navPage%1").arg(index).toLatin1();
            control<QPushButton>(&window, name.constData())->click();
            app.processEvents();
            check(pages->currentIndex() == index, "navigation");
            if (index == 1) {
                checkProfileLock(control<QTableWidget>(&window, "studentTable"), "SV003",
                                 "toggleStudentAvailability", 7, ManagementUi::STUDENT_LOCKED,
                                 ManagementUi::STUDENT_NEEDS_TUTOR);
            }
            if (index == 2) {
                auto* tutors = control<QTableWidget>(&window, "tutorTable");
                check(tutors->columnWidth(1) >= 100 && tutors->isColumnHidden(9), "narrow tutor table");
                checkProfileLock(tutors, "GS002", "toggleTutorAvailability", 8,
                                 ManagementUi::TUTOR_LOCKED, ManagementUi::TUTOR_UNAVAILABLE);
                int row = 0;
                while (row < tutors->rowCount() &&
                       qobject_cast<QLabel*>(tutors->cellWidget(row, 0))->text() != "GS002") ++row;
                check(row < tutors->rowCount(), "find tutor with invalid legacy number");
                auto* actions = tutors->cellWidget(row, 10);
                auto* edit = qobject_cast<QPushButton*>(actions->layout()->itemAt(1)->widget());
                check(edit, "edit legacy tutor");
                bool checkedPhone = false;
                QTimer::singleShot(0, &window, [&] {
                    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                    check(dialog, "open tutor profile");
                    auto* phone = control<QLineEdit>(dialog, "profilePhone");
                    control<QPushButton>(dialog, "saveProfile")->click();
                    auto* message = qobject_cast<QLabel*>(phone->property("validationLabel").value<QObject*>());
                    check(dialog->isVisible() && phone->property("invalid").toBool() && message &&
                          message->text().contains("10 chữ số"), "legacy phone error next to field");
                    checkedPhone = true;
                    dialog->reject();
                });
                edit->click();
                check(checkedPhone, "legacy phone feedback");
            }
            if (index == 3) {
                auto* selector = control<QComboBox>(&window, "matchStudentCombo");
                selector->setCurrentIndex(selector->findData("SV001"));
                check(selector->currentText().contains(ManagementUi::STUDENT_NO_SCHEDULE), "match state");
                auto* search = control<QPushButton>(&window, "findTutorButton");
                check(search->isEnabled(), "one subject selected");
                search->click();
                auto* next = control<QPushButton>(&window, "matchNextAction");
                check(next->isVisible() && next->text() == "Sửa hồ sơ", "cannot add subject over budget");
                selector->setCurrentIndex(selector->findData("SV002"));
                search->click();
                check(next->isVisible() && next->text().contains("LH002"), "offer existing class for extra subject");
                QTimer::singleShot(0, &window, [&] {
                    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                    check(dialog, "open class editor");
                    auto* save = control<QPushButton>(dialog, "saveClass");
                    check(!save->isEnabled(), "unchanged class");
                    control<QCheckBox>(dialog, "extraClassSubject")->setChecked(true);
                    check(save->isEnabled(), "enable update after subject selection");
                    dialog->reject();
                });
                next->click();
                auto* subjects = control<QListWidget>(&window, "matchSubjectList");
                subjects->item(0)->setCheckState(Qt::Unchecked);
                check(!next->isVisible() && !search->isEnabled(), "clear obsolete action");

                selector->setCurrentIndex(selector->findData("SV005"));
                search->click();
                auto* candidates = control<QTableWidget>(&window, "matchCandidatesTable");
                auto* preview = control<QLabel>(&window, "candidateServiceFee");
                auto selectTutor = [&](QString id, QString fee) {
                    const auto items = candidates->findItems(id, Qt::MatchContains);
                    check(items.size() == 1, "find matching tutor");
                    candidates->setCurrentItem(items.first());
                    check(preview->isVisible() && preview->text().contains(fee), "show selected tutor service fee");
                };
                selectTutor("GS001", "240.000 đ");
                selectTutor("GS004", "290.000 đ");
                auto* accept = control<QPushButton>(&window, "acceptCandidate");
                check(accept->isEnabled(), "create class with selected tutor");
                QTimer::singleShot(0, &window, [&] {
                    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                    check(dialog, "confirm class creation");
                    auto* fee = control<QLabel>(dialog, "classServiceFee");
                    check(fee->isVisible() && fee->text() == "290.000 đ", "read-only fee in class confirmation");
                    control<QPushButton>(dialog, "saveClass")->click();
                    check(!dialog->isVisible(), "save without entering a service fee");
                });
                accept->click();
                check(pages->currentIndex() == 4 && rowText(0) == "LH004", "show newly created class");
                const auto contract = QString("C|CTC4|CLASS|LH004|%1|145000|290000|1|\n")
                                          .arg(today.toString("dd/MM/yyyy"));
                auto saved = readLedger();
                check(saved.count(contract) == 1 && saved.remove(contract) == openingLedger,
                      "save one contract with twice the hourly rate and preserve previous receipts");
            }
            if (index == 5) {
                auto* contracts = control<QTableWidget>(&window, "contractTable_CLASS");
                check(!contracts->isColumnHidden(3), "show service fees in a narrow window");
                int row = 0;
                while (row < contracts->rowCount() && contracts->item(row, 0)->data(Qt::UserRole) != "CTC4") ++row;
                check(row < contracts->rowCount() &&
                      contracts->cellWidget(row, 3)->findChild<QLabel*>()->text() == "290.000 đ" &&
                      control<QPushButton>(contracts->cellWidget(row, 6), "contractPay")->isEnabled(),
                      "new contract displays its fee and accepts payment immediately");
            }
        }
        control<QPushButton>(&window, "logout")->click();
        check(!window.isVisible(), "close admin on logout");
        bool loginVisible = false;
        for (auto* widget : QApplication::topLevelWidgets()) {
            if (qobject_cast<LoginWindow*>(widget) && widget->isVisible()) {
                loginVisible = true;
                check(control<QLineEdit>(widget, "adminPassword")->text().isEmpty(), "empty password on logout");
                widget->close();
            }
        }
        check(loginVisible, "login after logout");
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
    FileManager::setDataDirectory("");
    std::cout << "Admin UI checks passed\n";
}
