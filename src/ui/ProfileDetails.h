#pragma once

#include "ManagementUi.h"
#include "Person.h"

#include <QDialog>
#include <QGridLayout>
#include <QResizeEvent>
#include <QScreen>
#include <QScrollArea>
#include <QVBoxLayout>

// Cửa sổ chỉ xem. Các giá trị được chép từ hồ sơ để có thể chọn và sao chép.
class ProfileDetails final : public QDialog {
public:
    enum State { Ready, Waiting, Locked };

    ProfileDetails(QWidget* parent, Person& person, bool tutor, QString status, State state)
        : QDialog(parent), tutor_(tutor) {
        setObjectName(tutor ? "tutorDetails" : "studentDetails");
        setWindowTitle(tutor ? "Thông tin chi tiết gia sư" : "Thông tin chi tiết học sinh");
        setStyleSheet("QDialog { background:#F3F6FC; }"
                      "QFrame#detailPanel { background:white; border:1px solid #DEE6F5; border-radius:14px; }");
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(18, 18, 18, 16);
        root->setSpacing(12);
        root->addWidget(header(person, status, state));

        scroll_ = new QScrollArea;
        scroll_->setFrameShape(QFrame::NoFrame);
        scroll_->setWidgetResizable(true);
        scroll_->setStyleSheet("QScrollArea { background:transparent; }");
        auto* body = new QWidget;
        scroll_->setWidget(body);
        body->setAutoFillBackground(false);
        auto* content = new QVBoxLayout(body);
        content->setContentsMargins(0, 0, 0, 0);
        content->setSpacing(12);
        content->setAlignment(Qt::AlignTop);
        root->addWidget(scroll_, 1);

        columns_ = new QHBoxLayout;
        columns_->setSpacing(12);
        content->addLayout(columns_);
        auto* contact = panel("Thông tin cá nhân", "user-round", ManagementUi::BLUE);
        auto* study = panel(tutor ? "Thông tin giảng dạy" : "Thông tin học tập", "book-open", "#6742C8");
        columns_->addWidget(contact->parentWidget());
        columns_->addWidget(study->parentWidget());
        contact_ = fields(contact);
        academic_ = fields(study);
        personal("Số điện thoại", QString::fromStdString(person.getPhone()));
        personal("Ngày sinh", QString::fromStdString(person.getDateOfBirth()));
        personal("Giới tính", QString::fromStdString(person.getGender()));
        personal("Địa chỉ", QString::fromStdString(person.getAddress()));

        auto* lessons = panel(tutor ? "Lớp đang dạy" : "Lớp đang học", "clipboard-list", "#087A62");
        content->addWidget(lessons->parentWidget());
        lessons_ = new QGridLayout;
        lessons_->setHorizontalSpacing(14);
        lessons_->setVerticalSpacing(8);
        lessons_->setColumnMinimumWidth(0, 62);
        lessons_->setColumnStretch(1, 3);
        lessons_->setColumnStretch(2, 4);
        lessons_->setColumnStretch(3, 5);
        lessons->addLayout(lessons_);
        empty_ = ManagementUi::label(tutor ? "Chưa có lớp đang dạy." : "Chưa có lớp đang học.",
                                     13, false, ManagementUi::TEXT_MUTED);
        lessons->addWidget(empty_);

        auto* close = new QPushButton("Đóng");
        close->setObjectName("closeProfileDetails");
        ManagementUi::styleBannerButton(close);
        close->setMinimumWidth(106);
        close->setDefault(true);
        connect(close, &QPushButton::clicked, this, &QDialog::accept);
        root->addWidget(close, 0, Qt::AlignRight);

        const auto available = screen()->availableGeometry().size();
        setMinimumWidth(qMin(510, available.width() - 40));
        resize(qMin(788, available.width() - 40), qMin(560, available.height() - 76));
    }

    void personal(QString title, QString text) {
        field(contact_, title, text, ManagementUi::TEXT_MAIN);
    }

    void academic(QString title, QString text, QString color = ManagementUi::TEXT_MAIN) {
        field(academic_, title, text, color);
    }

    void addClass(QString id, QString subject, QString counterpart, QString schedule) {
        if (lessonCount_ == 0) {
            empty_->hide();
            const QStringList names{"Mã lớp", "Môn học", tutor_ ? "Học sinh" : "Gia sư", "Lịch học"};
            for (int col = 0; col < names.size(); ++col)
                lessons_->addWidget(ManagementUi::label(names[col], 12, false, ManagementUi::TEXT_MUTED), 0, col);
        }
        ++lessonCount_;
        lessons_->addWidget(value(id, ManagementUi::BLUE), lessonCount_, 0, Qt::AlignTop);
        lessons_->addWidget(value(subject), lessonCount_, 1, Qt::AlignTop);
        lessons_->addWidget(value(counterpart), lessonCount_, 2, Qt::AlignTop);
        lessons_->addWidget(value(schedule, "#087A62"), lessonCount_, 3, Qt::AlignTop);
    }

protected:
    void resizeEvent(QResizeEvent* event) override {
        QDialog::resizeEvent(event);
        // Khi thu hẹp cửa sổ, dành cả chiều ngang cho địa chỉ và lịch nhiều ngày.
        const bool narrow = event->size().width() < 670;
        columns_->setDirection(narrow ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        for (int i = 0; i < columns_->count(); ++i) columns_->setStretch(i, narrow ? 0 : 1);
    }

    void showEvent(QShowEvent* event) override {
        QDialog::showEvent(event);
        // Vừa đủ chỗ cho lịch nhiều ngày. Danh sách lớp dài sẽ cuộn trong phần thân.
        auto* content = scroll_->widget()->layout();
        const int bodyHeight = qMax(content->totalHeightForWidth(scroll_->width()),
                                    content->totalMinimumSize().height());
        const int limit = screen()->availableGeometry().height() - 76;
        if (bodyHeight > 0)
            resize(width(), qMin(limit, height() - scroll_->height() + bodyHeight + 6));
    }

private:
    QScrollArea* scroll_;
    QHBoxLayout* columns_;
    bool tutor_;
    QGridLayout *contact_, *academic_, *lessons_;
    QLabel* empty_;
    int lessonCount_ = 0;

    static QLabel* value(QString text, QString color = ManagementUi::TEXT_MAIN, int size = 13) {
        auto* item = ManagementUi::label(text.trimmed().isEmpty() ? "—" : text, size, true, color);
        item->setTextFormat(Qt::PlainText);
        item->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
        item->setWordWrap(true);
        item->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Minimum);
        return item;
    }

    QWidget* header(Person& person, QString status, State state) {
        auto* banner = new QFrame;
        banner->setObjectName("detailHeader");
        banner->setStyleSheet("QFrame#detailHeader { border-radius:14px;"
                              "background:qlineargradient(x1:0,y1:0,x2:1,y2:0,"
                              "stop:0 #1454BD,stop:0.58 #335DDD,stop:1 #5948C7); }");
        auto* row = new QHBoxLayout(banner);
        row->setContentsMargins(19, 15, 19, 15);
        row->setSpacing(14);
        auto* icon = ManagementUi::lineIcon(tutor_ ? "graduation-cap" : "user-round", Qt::white, 26);
        icon->setFixedSize(46, 46);
        icon->setStyleSheet("background:rgba(255,255,255,36); border:1px solid rgba(255,255,255,60); border-radius:12px;");
        row->addWidget(icon);
        auto* identity = new QVBoxLayout;
        identity->setSpacing(2);
        auto* name = value(QString::fromStdString(person.getFullName()), "white", 21);
        name->setObjectName("profileFullName");
        identity->addWidget(name);
        auto role = tutor_ ? QString("Gia sư") : QString("Học sinh");
        identity->addWidget(value(role + "   ·   " + QString::fromStdString(person.getPersonID()), "#E5EEFF"));
        row->addLayout(identity, 1);
        QString bg = state == Locked ? "#FFE7EA" : state == Ready ? "#D9F9ED" : "#FFF1D8";
        QString fg = state == Locked ? "#A72939" : state == Ready ? "#006853" : "#904400";
        row->addWidget(ManagementUi::pillBadge(status, bg, fg, true));
        return banner;
    }

    static QVBoxLayout* panel(QString title, QString icon, QString color) {
        auto* card = new QFrame;
        card->setObjectName("detailPanel");
        auto* section = new QVBoxLayout(card);
        section->setContentsMargins(17, 14, 17, 16);
        section->setSpacing(12);
        section->setAlignment(Qt::AlignTop);
        auto* heading = new QHBoxLayout;
        heading->setSpacing(8);
        heading->addWidget(ManagementUi::lineIcon(icon, QColor(color), 18));
        heading->addWidget(ManagementUi::label(title, 15, true, color), 1);
        section->addLayout(heading);
        auto* rule = new QFrame;
        rule->setFixedHeight(1);
        rule->setStyleSheet("background:#E8EDF7; border:none;");
        section->addWidget(rule);
        return section;
    }

    static QGridLayout* fields(QVBoxLayout* section) {
        auto* grid = new QGridLayout;
        grid->setHorizontalSpacing(12);
        grid->setVerticalSpacing(12);
        grid->setColumnStretch(1, 1);
        section->addLayout(grid);
        return grid;
    }

    static void field(QGridLayout* grid, QString title, QString text, QString color) {
        const int row = grid->count() / 2;
        auto* key = ManagementUi::label(title, 13, false, ManagementUi::TEXT_MUTED);
        auto* content = value(text, color);
        content->setAccessibleName(title + " " + content->text());
        grid->addWidget(key, row, 0, Qt::AlignTop);
        grid->addWidget(content, row, 1, Qt::AlignTop);
    }
};
