#include "MainWindow.h"

#include "ManagementUi.h"
#include "ScheduleUtils.h"
#include "UiFeedback.h"

#include <QDateEdit>
#include <QDialog>
#include <QFormLayout>
#include <QHeaderView>
#include <QLocale>
#include <QTime>
#include <QVBoxLayout>
#include <algorithm>

using namespace std;
using namespace ManagementUi;

namespace {
struct Session {
    int start;
    QString hours;
    TutoringClass* lesson;
};

QString clockTime(int minutes) {
    return QTime(minutes / 60, minutes % 60).toString("HH:mm");
}

// Chỉ có lịch tuần và ngày bắt đầu. Đây là lịch dự kiến, không phải sổ điểm danh.
QVector<Session> sessionsFor(Vector<TutoringClass*>& classes, QDate date) {
    QVector<Session> sessions;
    string weekday = date.dayOfWeek() == 7 ? "cn" : "t" + to_string(date.dayOfWeek() + 1);
    for (auto* lesson : classes) {
        if (lesson->getStatus() != TutoringClass::OPEN) continue;
        auto start = QDate::fromString(QString::fromStdString(lesson->getStartDate()), "dd/MM/yyyy");
        if (!start.isValid() || start > date) continue;

        for (auto& slot : ScheduleUtils::parseSlots(lesson->getSchedule())) {
            if (slot.day != weekday) continue;
            QString time = slot.hasTime ? clockTime(slot.start) + " – " + clockTime(slot.end) : "Chưa đặt giờ";
            sessions.push_back({slot.hasTime ? slot.start : 1440, time, lesson});
        }
    }
    stable_sort(sessions.begin(), sessions.end(), [](auto& a, auto& b) {
        if (a.start != b.start) return a.start < b.start;
        return a.lesson->getClassID() < b.lesson->getClassID();
    });
    return sessions;
}
} // namespace

void MainWindow::showDailySchedule() {
    QDialog dialog(this);
    dialog.setObjectName("dailyDialog");
    dialog.setWindowTitle("Lịch theo ngày");
    dialog.resize(qMin(width() - 40, 1080), qMin(height() - 48, 610));
    dialog.setStyleSheet("QDialog{background:#F4F7FF;} QDateEdit{background:white;border:1px solid #C8D4FA;"
                         "border-radius:8px;padding:7px;color:#132553;}");
    auto* root = new QVBoxLayout(&dialog);
    root->setContentsMargins(20, 18, 20, 18);
    root->setSpacing(12);
    auto* bar = new QHBoxLayout;
    bar->addWidget(lineIcon("book-open", QColor(BLUE), 22));
    auto* title = label("", 19, true, TEXT_MAIN);
    bar->addWidget(title, 1);
    auto* previous = new QPushButton("‹  Hôm trước");
    auto* date = new QDateEdit(QDate::currentDate());
    date->setObjectName("scheduleDate");
    date->setDisplayFormat("dd/MM/yyyy");
    date->setCalendarPopup(true);
    date->setLocale(QLocale(QLocale::Vietnamese));
    date->setMinimumWidth(158);
    auto* next = new QPushButton("Hôm sau  ›");
    auto* today = new QPushButton("Hôm nay");
    for (auto* button : {previous, next, today}) {
        styleBannerButton(button);
        button->setFixedHeight(36);
    }
    bar->addWidget(previous);
    bar->addWidget(date);
    bar->addWidget(next);
    bar->addWidget(today);
    root->addLayout(bar);
    root->addWidget(label("Lịch dự kiến của các lớp đang mở. Chọn một dòng để xem thông tin lớp.", 13, false, TEXT_SUBTLE));

    auto* table = new QTableWidget(0, 6);
    table->setObjectName("sessions");
    table->setHorizontalHeaderLabels({"Giờ học", "Mã lớp", "Khối và môn", "Học sinh", "Gia sư", "Địa chỉ học"});
    styleTable(table);
    table->setWordWrap(true);
    auto* header = table->horizontalHeader();
    header->setMinimumSectionSize(72);
    header->setSectionResizeMode(QHeaderView::Stretch);
    header->setSectionResizeMode(0, QHeaderView::Fixed);
    header->setSectionResizeMode(1, QHeaderView::Fixed);
    header->resizeSection(0, 120);
    header->resizeSection(1, 80);
    root->addWidget(table, 1);

    auto* footer = new QHBoxLayout;
    auto* empty = label("", 13, true, TEXT_SUBTLE);
    auto* view = new QPushButton("Mở lớp đã chọn");
    styleBannerButton(view);
    auto* close = new QPushButton("Đóng");
    close->setMinimumSize(96, 40);
    footer->addWidget(empty, 1);
    footer->addWidget(view);
    footer->addWidget(close);
    root->addLayout(footer);

    auto refresh = [&] {
        auto day = date->date();
        auto sessions = sessionsFor(classes, day);
        auto weekday = QLocale(QLocale::Vietnamese).dayName(day.dayOfWeek());
        title->setText(weekday + "  ·  " + QString::number(sessions.size()) + " buổi");
        empty->setText(sessions.empty() ? "Không có buổi học trong ngày đã chọn." : "");
        table->setRowCount(0);
        for (auto& session : sessions) {
            auto* lesson = session.lesson;
            auto* student = findStudent(lesson->getStudentID());
            auto* tutor = findTutor(lesson->getTutorID());
            auto contact = [](Person* person) {
                return person ? QString::fromStdString(person->getFullName() + "\n" + person->getPhone())
                              : QString("Thiếu hồ sơ");
            };
            QStringList address;
            if (student) {
                if (!student->getAddress().empty()) address << QString::fromStdString(student->getAddress());
                if (!student->getArea().empty()) address << QString::fromStdString(student->getArea());
            }
            QStringList values{session.hours, QString::fromStdString(lesson->getClassID()),
                               classSubject(*lesson),
                               contact(student), contact(tutor),
                               address.isEmpty() ? "Chưa có địa chỉ" : address.join(", ")};
            int row = table->rowCount();
            table->insertRow(row);
            for (int col = 0; col < values.size(); ++col) {
                auto* item = new QTableWidgetItem(values[col]);
                item->setToolTip(values[col]);
                if (col < 2) item->setForeground(QColor(BLUE));
                table->setItem(row, col, item);
            }
        }
        if (!sessions.empty()) table->selectRow(0);
        view->setEnabled(!sessions.empty());
    };
    auto openClass = [&] {
        auto* code = table->item(table->currentRow(), 1);
        if (!code) return;
        onEditClass(findClass(code->text().toStdString()));
        refresh();
    };
    connect(previous, &QPushButton::clicked, &dialog, [date] { date->setDate(date->date().addDays(-1)); });
    connect(next, &QPushButton::clicked, &dialog, [date] { date->setDate(date->date().addDays(1)); });
    connect(today, &QPushButton::clicked, &dialog, [date] { date->setDate(QDate::currentDate()); });
    connect(date, &QDateEdit::dateChanged, &dialog, refresh);
    connect(view, &QPushButton::clicked, &dialog, openClass);
    connect(table, &QTableWidget::cellDoubleClicked, &dialog, openClass);
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    refresh();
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
    form->addRow(label("Tài khoản  ·  " + adminName, 18, true, TEXT_MAIN));
    auto password = [&](QString title, QString name) {
        auto* field = new QLineEdit;
        field->setObjectName(name);
        field->setEchoMode(QLineEdit::Password);
        field->setMinimumHeight(35);
        form->addRow(title, field);
        return field;
    };
    form->addRow(lineIcon("user-round", QColor(BLUE), 22), label("Tài khoản " + adminName, 16, true));
    auto* current = password("Mật khẩu hiện tại", "currentPassword");
    auto* next = password("Mật khẩu mới", "newPassword");
    auto* repeat = password("Nhập lại mật khẩu", "repeatPassword");
    auto* feedback = label("", 12, true, "#BC253E");
    feedback->setWordWrap(true);
    form->addRow(feedback);
    auto* buttons = new QHBoxLayout;
    auto* cancel = new QPushButton("Hủy");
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
    connect(save, &QPushButton::clicked, &dialog, [&] {
        auto value = next->text();
        if (current->text().isEmpty()) {
            feedback->setText("Vui lòng nhập mật khẩu hiện tại.");
        } else if (value.trimmed().size() < 6 || value.contains('|')) {
            feedback->setText("Mật khẩu mới cần ít nhất 6 ký tự và không chứa dấu |.");
        } else if (value == current->text()) {
            feedback->setText("Hãy chọn mật khẩu khác mật khẩu hiện tại.");
        } else if (value != repeat->text()) {
            feedback->setText("Hai lần nhập mật khẩu mới chưa khớp.");
        } else if (!FileManager::changeAdminPassword(adminName.toStdString(), current->text().toStdString(),
                                                     value.toStdString())) {
            feedback->setText("Kiểm tra mật khẩu hiện tại và quyền ghi dữ liệu.");
        } else {
            dialog.accept();
        }
    });
    if (dialog.exec() == QDialog::Accepted) UiFeedback::notify(this, "Đã cập nhật mật khẩu quản trị.");
}
