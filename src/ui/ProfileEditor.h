#pragma once

#include "GradeUtils.h"

#include <QLocale>
#include <QScreen>
#include <QSignalBlocker>
#include <functional>
#include <type_traits>

using namespace std;

// Học sinh và gia sư dùng chung các ô nhập thông tin cá nhân.
namespace ProfileEditor {

inline QString addressError(QString address) {
    if (address.isEmpty()) return "Vui lòng nhập địa chỉ.";
    if (address.contains('|')) return "Địa chỉ không được chứa ký tự |.";
    if (!address.contains(QRegularExpression("\\p{L}")) ||
        !AreaUtils::canonical(address.toStdString()).empty()) {
        return "Nhập tên đường, thôn hoặc địa chỉ cụ thể.";
    }
    return {};
}

using SubjectUtils::fitsGrade;

inline bool fitsAnyGrade(string subject, Vector<string>& grades) {
    for (auto& grade : grades) {
        if (fitsGrade(subject, TextUtils::toInt(grade))) return true;
    }
    return false;
}

// Số liên hệ có thể là của phụ huynh có nhiều con cùng học tại trung tâm.
template <class Profile>
bool confirmContact(QDialog& dialog, Vector<Profile*>& records, Profile& draft,
                    QString name, string phone, string birthDate) {
    QString sharedWith;
    for (auto* person : records) {
        if (!person || person->getPersonID() == draft.getPersonID()) continue;
        if (Validator::phoneDigits(person->getPhone()) != phone) continue;

        QString otherName = toQ(person->getFullName()).simplified().normalized(QString::NormalizationForm_C);
        if (otherName.compare(name, Qt::CaseInsensitive) == 0 && person->getDateOfBirth() == birthDate) {
            QMessageBox::warning(&dialog, "Hồ sơ đã tồn tại",
                "Họ tên, ngày sinh và số điện thoại trùng với hồ sơ " + toQ(person->getPersonID()) + ".");
            return false;
        }
        if (sharedWith.isEmpty()) sharedWith = toQ(person->getPersonID()) + " · " + otherName;
    }

    if (sharedWith.isEmpty() || Validator::phoneDigits(draft.getPhone()) == phone) return true;
    return QMessageBox::question(&dialog, "Số điện thoại đã được dùng",
        "Số điện thoại này đã có trong hồ sơ " + sharedWith + ".\nDùng chung số liên hệ này?",
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
}

class ChoiceButton : public QPushButton {
public:
    enum Kind { Subjects, Grades, Areas };

    ChoiceButton(Kind kind, Vector<string> initial, QWidget* parent)
        : QPushButton(parent), kind_(kind) {
        if (kind == Subjects) {
            setObjectName("profileSubjects");
            title_ = "môn học";
            options_ = {"Toán", "Ngữ văn", "Tiếng Việt", "Tiếng Anh", "Vật lý", "Hóa học",
                        "Sinh học", "Lịch sử", "Địa lý", "Tin học", "Khoa học tự nhiên",
                        "Công nghệ", "Giáo dục công dân", "Âm nhạc", "Mỹ thuật"};
        } else if (kind == Grades) {
            setObjectName("teachingGrades");
            title_ = "khối dạy";
            for (int i = 1; i <= 12; ++i) options_ << QString::number(i);
        } else {
            setObjectName("teachingAreas");
            title_ = "quận, huyện Đà Nẵng";
            options_ = areaNames(AreaUtils::names());
        }
        // Hiển thị tên có dấu, giữ nguyên cách ghi của dữ liệu cũ.
        for (auto& value : initial) {
            QString name = toQ(value);
            if (kind == Areas) {
                auto district = AreaUtils::canonical(value);
                if (!district.empty()) name = toQ(district);
            } else if (kind == Subjects) {
                for (auto& option : options_) {
                    if (SubjectUtils::equals(value, option.toStdString())) {
                        name = option;
                        break;
                    }
                }
            }
            if (!options_.contains(name)) options_ << name;
            if (!selected_.contains(name)) selected_ << name;
            stored_[name] = value;
        }
        setCursor(Qt::PointingHandCursor);
        setAutoDefault(false);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setStyleSheet("QPushButton { background:white; color:#2458E6; border:1px solid #D9E1F6;"
                      "border-radius:8px; padding:7px 10px; text-align:left; }"
                      "QPushButton:hover, QPushButton:focus { background:#E6EEFF; border-color:#8AA9FF; }");
        setLucide(this, kind == Grades ? "graduation-cap" : kind == Areas ? "map-pin" : "book-open",
                  QColor(BLUE), 16);
        refresh();
        connect(this, &QPushButton::clicked, this, [this] { choose(); });
    }

    Vector<string> values() {
        Vector<string> result;
        for (auto& name : selected_) result.push_back(stored_.value(name, name.toStdString()));
        return result;
    }

    void filterByGrade(QComboBox* grade) {
        grade_ = grade;
    }

private:
    Kind kind_;
    QComboBox* grade_ = nullptr;
    QString title_;
    QStringList options_, selected_;
    QMap<QString, string> stored_;

    void refresh() {
        auto names = selected_.join(", ");
        setText(names.isEmpty() ? "Chọn " + title_ : names.size() <= 30 ? names :
                QString("Đã chọn %1 %2").arg(selected_.size()).arg(title_));
        setAccessibleDescription(names.isEmpty() ? "Chọn một hoặc nhiều " + title_ : names);
    }

    void choose() {
        QDialog dialog(this);
        dialog.setWindowTitle("Chọn " + title_);
        auto* layout = new QVBoxLayout(&dialog);
        layout->setContentsMargins(22, 20, 22, 20);
        layout->setSpacing(16);
        layout->addWidget(label(kind_ == Areas ? "Chọn một hoặc nhiều quận, huyện Đà Nẵng"
                                               : "Chọn một hoặc nhiều " + title_, 13, true));
        auto* scroll = new QScrollArea;
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setStyleSheet("QScrollArea { background:transparent; }");
        scroll->setWidgetResizable(true);
        layout->addWidget(scroll, 1);
        auto* body = new QWidget;
        auto* grid = new QGridLayout(body);
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setSpacing(14);
        grid->setAlignment(Qt::AlignTop);
        QVector<QCheckBox*> boxes;
        int columns = kind_ == Grades ? 4 : 2;
        for (int i = 0; i < options_.size(); ++i) {
            auto* box = new QCheckBox(kind_ == Grades ? "Khối " + options_[i] : options_[i], body);
            box->setChecked(selected_.contains(options_[i]));
            int grade = grade_ ? grade_->currentText().toInt() : 0;
            if (grade && !fitsGrade(options_[i].toStdString(), grade)) {
                box->setEnabled(box->isChecked());
                box->setAccessibleDescription("Môn này không phù hợp với khối đã chọn.");
            }
            box->setStyleSheet("QCheckBox { color:#0F1E4A; font-size:13px; }"
                               "QCheckBox:disabled { color:#8690A9; }"
                               "QCheckBox::indicator { width:15px; height:15px; background:white;"
                               "border:1px solid #AFC3FF; border-radius:4px; }"
                               "QCheckBox::indicator:checked { image:url(:/lucide/check.png); background:#C9D8FF; }");
            grid->addWidget(box, i / columns, i % columns);
            boxes << box;
        }
        scroll->setWidget(body);
        body->setAutoFillBackground(false);
        auto* actions = new QHBoxLayout;
        auto* cancel = button("Hủy", false);
        auto* apply = button("Áp dụng");
        cancel->setAutoDefault(false);
        apply->setDefault(true);
        actions->addStretch();
        actions->addWidget(cancel);
        actions->addWidget(apply);
        layout->addLayout(actions);
        connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
        connect(apply, &QPushButton::clicked, &dialog, &QDialog::accept);
        dialog.ensurePolished();
        const auto available = dialog.screen()->availableGeometry().size() - QSize(32, 64);
        const auto extra = layout->sizeHint() - scroll->sizeHint();
        dialog.resize(QSize(qMax(414, grid->sizeHint().width() + extra.width() + 12),
                            grid->sizeHint().height() + extra.height() + 6).boundedTo(available));
        if (dialog.exec() != QDialog::Accepted) return;
        // Giữ thứ tự môn và khu vực cũ khi người dùng chỉ mở lại danh sách để xem.
        for (int i = 0; i < boxes.size(); ++i) {
            if (!boxes[i]->isChecked()) selected_.removeAll(options_[i]);
            else if (!selected_.contains(options_[i])) selected_ << options_[i];
        }
        refresh();
    }
};

inline QComboBox* choices(QWidget* parent, QString name, QStringList options,
                          string current = {}, QString placeholder = "Chưa chọn") {
    auto* combo = new QComboBox(parent);
    combo->setObjectName(name);
    combo->setPlaceholderText(placeholder);
    combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    combo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    combo->setMaxVisibleItems(12);
    for (auto& option : options) {
        bool same = !current.empty() && TextUtils::normalize(current) == TextUtils::normalize(option.toStdString());
        combo->addItem(option, same ? toQ(current) : option);
    }
    if (!current.empty() && combo->findData(toQ(current)) < 0)
        combo->addItem(toQ(current), toQ(current));
    combo->setCurrentIndex(current.empty() ? -1 : combo->findData(toQ(current)));
    return combo;
}

class BirthDatePicker : public QWidget {
    QComboBox *day_, *month_, *year_;
    int selectedDay_ = 0;

    void updateDays() {
        // Không thay ngày 29/02 bằng một ngày khác khi chuyển sang năm không nhuận.
        const QSignalBlocker block(day_);
        int month = month_->currentData().toInt();
        int year = year_->currentData().toInt();
        // Khi chưa chọn năm vẫn cho phép chọn ngày 29 tháng 2.
        int days = month ? QDate(year ? year : 2000, month, 1).daysInMonth() : 31;
        day_->clear();
        for (int i = 1; i <= days; ++i) day_->addItem(QString::number(i), i);
        day_->setCurrentIndex(day_->findData(selectedDay_));
    }

public:
    BirthDatePicker(QWidget* parent, string initial, int minAge, int maxAge) : QWidget(parent) {
        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        QDate date = QDate::fromString(toQ(initial), "dd/MM/yyyy");
        day_ = choices(this, "birthDay", {}, {}, "Ngày");
        month_ = choices(this, "birthMonth", {}, {}, "Tháng");
        year_ = choices(this, "birthYear", {}, {}, "Năm");
        for (int i = 1; i <= 12; ++i) month_->addItem(QString::number(i), i);
        const auto today = QDate::currentDate();
        const int oldest = today.addYears(-maxAge - 1).addDays(1).year();
        for (int i = today.year() - minAge; i >= oldest; --i) year_->addItem(QString::number(i), i);
        if (date.isValid() && year_->findData(date.year()) < 0)
            year_->addItem(QString::number(date.year()), date.year());
        year_->setCurrentIndex(year_->findData(date.year()));
        month_->setCurrentIndex(month_->findData(date.month()));
        selectedDay_ = date.day();
        updateDays();
        for (auto* field : {day_, month_, year_}) {
            field->setAccessibleName(field->placeholderText() + " sinh");
            layout->addWidget(field, 1);
        }
        connect(day_, &QComboBox::currentIndexChanged, this, [this] { selectedDay_ = day_->currentData().toInt(); });
        connect(month_, &QComboBox::currentIndexChanged, this, [this] { updateDays(); });
        connect(year_, &QComboBox::currentIndexChanged, this, [this] { updateDays(); });
        setFocusProxy(day_);
    }

    QComboBox* yearSelector() const { return year_; }

    QComboBox* missingField() const {
        for (auto* field : {day_, month_, year_}) if (field->currentIndex() < 0) return field;
        return nullptr;
    }

    QString text() {
        return QDate(year_->currentData().toInt(), month_->currentData().toInt(),
                     day_->currentData().toInt()).toString("dd/MM/yyyy");
    }
};

class HourlyAmount : public QWidget {
    QComboBox* amount_;

    int insertAmount(qint64 value) {
        auto raw = QString::number(value);
        int i = 0;
        while (i < amount_->count() && amount_->itemData(i).toLongLong() < value) ++i;
        if (amount_->itemData(i).toString() != raw)
            amount_->insertItem(i, QLocale(QLocale::Vietnamese).toString(value) + " đ", raw);
        return i;
    }

public:
    HourlyAmount(QWidget* parent, string initial, bool tutor) : QWidget(parent) {
        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        amount_ = choices(this, "hourlyAmount", {});
        for (int i = tutor ? 10000 : 0; i <= 500000; i += 10000) insertAmount(i);
        for (int i = 550000; i <= 2000000; i += 50000) insertAmount(i);
        amount_->setCurrentIndex(insertAmount(toQ(initial).toLongLong()));
        if (amount_->itemData(0).toString() == "0")
            amount_->setItemText(0, tutor ? "Chưa đặt học phí" : "Không giới hạn");
        layout->addWidget(amount_, 1);
        setFocusProxy(amount_);
        for (int step : {-5000, 5000}) {
            auto* adjust = new QPushButton(step < 0 ? "−" : "+", this);
            adjust->setAutoDefault(false);
            adjust->setFixedSize(34, 34);
            adjust->setCursor(Qt::PointingHandCursor);
            adjust->setAccessibleName(step < 0 ? "Giảm 5.000 đ" : "Tăng 5.000 đ");
            adjust->setStyleSheet("QPushButton { background:white; color:#2458E6; font-size:18px;"
                                  "border:1px solid #D9E1F6; border-radius:8px; }"
                                  "QPushButton:hover { background:#E6EEFF; }");
            connect(adjust, &QPushButton::clicked, this, [this, step, tutor] {
                auto value = text().toLongLong() + step;
                if (value >= (tutor ? 1 : 0) && value <= 999999999999LL) amount_->setCurrentIndex(insertAmount(value));
            });
            layout->addWidget(adjust);
        }
    }

    QString text() { return amount_->currentData().toString(); }
};

inline QFormLayout* section(QHBoxLayout* columns, QString title) {
    auto* panel = new QFrame;
    panel->setObjectName("profileSection");
    panel->setStyleSheet("QFrame#profileSection { background:#F8FAFF; border-radius:12px; }");
    auto* form = new QFormLayout(panel);
    form->setRowWrapPolicy(QFormLayout::WrapAllRows);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setContentsMargins(16, 14, 16, 14);
    form->setVerticalSpacing(5);
    form->addRow(label(title, 15, true, BLUE));
    columns->addWidget(panel, 1);
    return form;
}

template <class Profile>
bool edit(QWidget* parent, Profile& draft, bool editing, Vector<Profile*>& records,
          function<bool(string&)> save) {
    constexpr bool tutor = is_same_v<Profile, Tutor>;
    QString role = tutor ? "gia sư" : "học sinh";
    int minAge = tutor ? 16 : 5, maxAge = tutor ? 70 : 25;
    QDialog dialog(parent);
    dialog.setWindowTitle((editing ? "Chỉnh sửa " : "Thêm ") + role + "  ·  " + toQ(draft.getPersonID()));
    dialog.setStyleSheet(dialogStyle());
    auto screen = dialog.screen()->availableGeometry();
    dialog.resize(qMin(790, screen.width() - 32), qMin(tutor && editing ? 625 : 588, screen.height() - 64));
    auto* root = new QVBoxLayout(&dialog);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(12);
    root->addWidget(dialogHeader(dialog.windowTitle(), tutor ? "graduation-cap" : "users"));
    auto* scroll = new QScrollArea(&dialog);
    scroll->setWidgetResizable(true);
    scroll->setStyleSheet("QScrollArea { border:none; background:transparent; }");
    auto* content = new QWidget;
    auto* columns = new QHBoxLayout(content);
    columns->setContentsMargins(0, 0, 0, 0);
    columns->setSpacing(12);
    scroll->setWidget(content);
    content->setAutoFillBackground(false);
    root->addWidget(scroll, 1);
    auto* left = section(columns, "Thông tin cá nhân");
    auto* right = section(columns, tutor ? "Thông tin giảng dạy" : "Nhu cầu học tập");
    if (dialog.width() < 690) {
        columns->setDirection(QBoxLayout::TopToBottom);
        columns->setStretch(0, 0);
        columns->setStretch(1, 0);
    }
    auto* personal = left->parentWidget();
    auto* details = right->parentWidget();
    auto* name = new QLineEdit(toQ(draft.getFullName()), personal);
    auto* phone = new QLineEdit(toQ(draft.getPhone()), personal);
    auto* address = streetAddress(personal, draft.getAddress());
    name->setObjectName("profileName");
    phone->setObjectName("profilePhone");
    name->setPlaceholderText("Họ và tên đầy đủ");
    phone->setPlaceholderText(tutor ? "Ví dụ 0905123456" : "Số của học sinh hoặc phụ huynh");
    phone->setInputMethodHints(Qt::ImhDialableCharactersOnly);
    auto* dob = new BirthDatePicker(personal, draft.getDateOfBirth(), minAge, maxAge);
    auto* gender = choices(personal, "gender", {"Nam", "Nữ"}, draft.getGender());
    left->addRow(label("Họ và tên *"), name);
    left->addRow(label("Số điện thoại *"), phone);
    left->addRow(label("Ngày sinh *"), dob);
    left->addRow(label("Giới tính"), gender);
    left->addRow(label("Địa chỉ *"), address);
    // Cho phép giữ thông tin cũ khi chỉ sửa phần khác của hồ sơ.
    auto checkPhone = [editing, old = phone->text()](QString text) {
        if (editing && old == text && Validator::isValidPhone(old.toStdString())) return QString();
        return phoneError(text);
    };
    auto checkAddress = [editing, old = address->text()](QString text) {
        if (editing && old == text) return QString();
        return addressError(text);
    };
    attachLive(name, nameError);
    attachLive(phone, checkPhone);
    attachLive(address, checkAddress);

    QComboBox *area = nullptr, *grade = nullptr, *academic = nullptr;
    QComboBox *degree = nullptr, *experience = nullptr;
    QCheckBox* tutorLocked = nullptr;
    ChoiceButton *grades = nullptr, *areas = nullptr, *subjects = nullptr;
    string initialSchedule, initialAmount;
    if constexpr (tutor) {
        areas = new ChoiceButton(ChoiceButton::Areas, draft.getTeachingAreas(), personal);
        left->addRow(label("Khu vực dạy *"), areas);
        subjects = new ChoiceButton(ChoiceButton::Subjects, draft.getSubjects(), details);
        grades = new ChoiceButton(ChoiceButton::Grades, draft.getTeachingGrades(), details);
        degree = choices(details, "degree", {"Sinh viên", "Cao đẳng", "Đại học", "Thạc sĩ", "Tiến sĩ",
            "Đại học Đà Nẵng", "ĐH Sư phạm Đà Nẵng", "ĐH Bách khoa Đà Nẵng", "ĐH Kinh tế Đà Nẵng",
            "ĐH Ngoại ngữ Đà Nẵng", "ĐH Duy Tân", "ĐH Y Dược Đà Nẵng", "Cao đẳng Công nghệ"}, draft.getDegrees());
        experience = choices(details, "experience", {});
        for (int i = 0; i <= 70; ++i) experience->addItem(QString("%1 năm").arg(i), i);
        int years = draft.getYearsOfExperience();
        if (years > 70) experience->addItem(QString("%1 năm").arg(years), years);
        experience->setCurrentIndex(experience->findData(years));
        if (editing) {
            tutorLocked = new QCheckBox("Khóa nhận lớp mới", personal);
            tutorLocked->setObjectName("tutorLocked");
            tutorLocked->setChecked(!draft.getIsAvailable());
            tutorLocked->setCursor(Qt::PointingHandCursor);
            tutorLocked->setStyleSheet(
                "QCheckBox{color:#14274B;font-size:13px;font-weight:600;spacing:8px;padding-top:5px;}"
                "QCheckBox::indicator{width:17px;height:17px;border:1px solid #91A9D2;border-radius:4px;background:white;}"
                "QCheckBox::indicator:checked{image:url(:/lucide/check.png);background:#DDE8FF;border-color:#2959DA;}"
                "QCheckBox:focus{color:#2458E6;}");
            left->addRow(tutorLocked);
            left->addRow(label("Các lớp đang dạy vẫn được giữ nguyên.", 12, false, TEXT_MUTED));
        }
        right->addRow(label("Môn dạy *"), subjects);
        right->addRow(label("Khối muốn dạy *"), grades);
        right->addRow(label("Trình độ / Trường"), degree);
        right->addRow(label("Kinh nghiệm"), experience);
        initialSchedule = draft.getAvailability();
        initialAmount = editing ? draft.getRatePerHour() : "180000";
    } else {
        area = areaCombo("Chọn quận, huyện Đà Nẵng", personal);
        area->setObjectName("studentArea");
        area->setCurrentIndex(area->findData(toQ(draft.getArea())));
        left->addRow(label("Khu vực học *"), area);
        QStringList options;
        for (int i = 1; i <= 12; ++i) options << QString::number(i);
        grade = choices(details, "grade", options, draft.getGrade(), "Chọn khối lớp");
        // Chỉ gợi ý khi đổi năm sinh, giữ khối đã lưu khi mở hồ sơ hoặc sửa ngày, tháng.
        auto* birthYear = dob->yearSelector();
        QObject::connect(birthYear, &QComboBox::currentIndexChanged, grade, [birthYear, grade] {
            const auto today = QDate::currentDate();
            const int schoolYear = GradeUtils::schoolYear(today.year(), today.month());
            const int level = schoolYear - birthYear->currentData().toInt() - 5;
            grade->setCurrentIndex(level >= 1 && level <= 12 ? grade->findText(QString::number(level)) : -1);
        });
        subjects = new ChoiceButton(ChoiceButton::Subjects, draft.getNeedSubjects(), details);
        subjects->filterByGrade(grade);
        academic = choices(details, "academicPerformance", {"Yếu", "Trung bình", "Khá", "Giỏi", "Xuất sắc"},
                           draft.getLearningLevel());
        right->addRow(label("Khối lớp * (có thể điều chỉnh)"), grade);
        right->addRow(label("Môn cần học *"), subjects);
        right->addRow(label("Học lực"), academic);
        initialSchedule = draft.getAvailableSchedule();
        initialAmount = editing ? draft.getBudgetPerHour() : "200000";
    }
    auto* amount = new HourlyAmount(details, initialAmount, tutor);
    auto* schedule = new ScheduleEditor(toQ(initialSchedule), details, !tutor);
    schedule->setObjectName("profileSchedule");
    schedule->preview()->setPlaceholderText("Chọn lịch để có thể ghép lớp");
    auto* amountLabel = label(tutor ? "Học phí / giờ *" : "Ngân sách / giờ");
    right->addRow(amountLabel, amount);
    auto* scheduleLabel = label("Ngày và giờ rảnh *");
    right->addRow(scheduleLabel, schedule);
    if (tutorLocked) {
        auto updateLabel = [scheduleLabel, amountLabel](bool locked) {
            scheduleLabel->setText(locked ? "Ngày và giờ rảnh" : "Ngày và giờ rảnh *");
            amountLabel->setText(locked ? "Học phí / giờ" : "Học phí / giờ *");
        };
        QObject::connect(tutorLocked, &QCheckBox::toggled, &dialog, updateLabel);
        updateLabel(tutorLocked->isChecked());
    }

    auto* feedback = label("Các mục có dấu * là bắt buộc.", 12, false, TEXT_SUBTLE);
    feedback->setObjectName("profileFeedback");
    feedback->setTextFormat(Qt::PlainText);
    feedback->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    feedback->setWordWrap(true);
    auto* actions = new QHBoxLayout;
    auto* cancel = button("Hủy", false);
    auto* btnSave = button(editing ? QString("Cập nhật") : "Lưu " + role);
    btnSave->setObjectName("saveProfile");
    btnSave->setDefault(true);
    actions->addWidget(feedback, 1);
    actions->addWidget(cancel);
    actions->addWidget(btnSave);
    root->addLayout(actions);
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    QObject::connect(btnSave, &QPushButton::clicked, &dialog, [&] {
        QString fullName = name->text().simplified().normalized(QString::NormalizationForm_C);
        QString contact = phone->text().trimmed();
        QString street = address->text().simplified();
        FormCheck fc;
        fc.check(name, nameError(fullName));
        fc.check(phone, checkPhone(contact));
        fc.check(address, checkAddress(street));
        if (!fc.report(&dialog)) {
            feedback->setText("Kiểm tra các ô báo lỗi trong thông tin cá nhân.");
            feedback->setStyleSheet("color:#C62848;");
            if (dialog.focusWidget()) scroll->ensureWidgetVisible(dialog.focusWidget());
            return;
        }
        auto invalid = [&](QWidget* field, QString message) {
            if (message.isEmpty()) return false;
            feedback->setStyleSheet("color:#C62848; font-size:12px;");
            feedback->setText(message);
            field->setFocus();
            scroll->ensureWidgetVisible(field);
            return true;
        };
        if (auto* missing = dob->missingField()) {
            invalid(missing, "Chọn đủ ngày, tháng và năm sinh.");
            return;
        }
        if (invalid(dob->yearSelector(), dobError(dob->text(), minAge, maxAge, role))) return;
        QDate birth = QDate::fromString(dob->text(), "dd/MM/yyyy");
        QDate today = QDate::currentDate();
        bool changedBirth = !editing || draft.getDateOfBirth() != dob->text().toStdString();
        if constexpr (tutor) {
            if (areas->values().empty() && (!editing || !draft.getTeachingAreas().empty())) {
                invalid(areas, "Chọn ít nhất một quận, huyện có thể dạy.");
                return;
            }
        } else {
            if (area->currentData().toString().isEmpty() && (!editing || !draft.getArea().empty())) {
                invalid(area, "Chọn quận, huyện nơi học sinh học.");
                return;
            }
        }
        if (grade && !GradeUtils::valid(grade->currentText().toStdString())) {
            invalid(grade, "Vui lòng chọn khối lớp.");
            return;
        }
        auto selected = subjects->values();
        if (selected.empty()) { invalid(subjects, "Vui lòng chọn ít nhất một môn."); return; }
        if (grades && grades->values().empty()) { invalid(grades, "Vui lòng chọn ít nhất một khối dạy."); return; }
        if constexpr (tutor) {
            int age = today.year() - birth.year();
            if (today.month() < birth.month() ||
                (today.month() == birth.month() && today.day() < birth.day())) --age;
            int years = experience->currentData().toInt();
            if ((changedBirth || draft.getYearsOfExperience() != years) && years > age - 15) {
                invalid(experience, QString("Gia sư %1 tuổi. Chọn tối đa %2 năm kinh nghiệm.").arg(age).arg(age - 15));
                return;
            }
            auto teachingGrades = grades->values();
            for (auto& subject : selected) {
                if (!fitsAnyGrade(subject, teachingGrades)) {
                    invalid(grades, "Chọn khối dạy phù hợp với môn " + toQ(subject) + ".");
                    return;
                }
            }
        } else {
            int level = grade->currentText().toInt();
            for (auto& subject : selected) {
                // Giữ môn đã đăng ký từ cấp học trước khi chỉ sửa thông tin liên hệ.
                if (editing && draft.getGrade() == to_string(level) &&
                    SubjectUtils::contains(draft.getNeedSubjects(), subject)) continue;
                if (!fitsGrade(subject, level)) {
                    invalid(subjects, QString("Môn %1 không phù hợp với khối %2.").arg(toQ(subject)).arg(level));
                    return;
                }
            }
        }
        QString scheduleError = tutor
            ? scheduleInputError(schedule->text())
            : ScheduleUtils::validAvailability(schedule->text().toStdString())
                ? QString() : "Lịch rảnh có khung giờ sai định dạng hoặc bị trùng.";
        if (invalid(amount, moneyError(amount->text(), tutor ? "Học phí" : "Ngân sách")) ||
            invalid(schedule, scheduleError)) return;
        const bool canAcceptClasses = !tutorLocked || !tutorLocked->isChecked();
        if (!editing) {
            const auto windows = ScheduleUtils::parseWindows(schedule->text().toStdString());
            const auto usable = ScheduleUtils::freeSlots(windows, {}).size();
            if constexpr (!tutor) {
                const auto minimumWindows = SubjectUtils::minimumAvailabilityWindows(selected);
                if (usable < minimumWindows) {
                    invalid(schedule, QString("Chọn tối thiểu %1 khung rảnh cho %2 môn (2 khung/môn, mỗi khung ít nhất 60 phút).")
                        .arg(minimumWindows).arg(minimumWindows / 2));
                    return;
                }
            } else if (canAcceptClasses && !usable) {
                invalid(schedule, "Chọn ít nhất một khung rảnh từ 60 phút để nhận lớp.");
                return;
            }
        }
        if constexpr (tutor) {
            if (canAcceptClasses &&
                (invalid(amount, amount->text().toLongLong() > 0 ? QString() : "Học phí phải lớn hơn 0 để nhận lớp.") ||
                 invalid(schedule, schedule->text().isEmpty() ? "Chọn ngày và giờ rảnh để nhận lớp." : QString()))) return;
        } else if (invalid(schedule, schedule->text().isEmpty() ? "Chọn ngày học để tìm gia sư." : QString())) {
            return;
        }
        string digits = Validator::phoneDigits(contact.toStdString());
        if (!confirmContact(dialog, records, draft, fullName, digits, dob->text().toStdString())) {
            phone->setFocus();
            return;
        }
        btnSave->setEnabled(false);
        Profile original = draft;
        if (!editing || name->text() != toQ(original.getFullName())) draft.setFullName(fullName.toStdString());
        if (!editing || contact.toStdString() != original.getPhone()) draft.setPhone(digits);
        if (!editing || address->text() != toQ(original.getAddress())) draft.setAddress(street.toStdString());
        draft.setGender(gender->currentData().toString().toStdString());
        draft.setDateOfBirth(dob->text().toStdString());
        if constexpr (tutor) {
            draft.setSubjects(selected);
            draft.setTeachingGrades(grades->values());
            draft.setDegrees(degree->currentData().toString().toStdString());
            draft.setYearsOfExperience(experience->currentData().toInt());
            draft.setRatePerHour(amount->text().toStdString());
            draft.setAvailability(schedule->text().toStdString());
            draft.setTeachingAreas(areas->values());
            draft.setIsAvailable(canAcceptClasses);
        } else {
            draft.setArea(area->currentData().toString().toStdString());
            draft.setGrade(grade->currentText().toStdString());
            if (!editing) {
                const auto today = QDate::currentDate();
                draft.setGradeYear(GradeUtils::schoolYear(today.year(), today.month()));
            }
            draft.setNeedSubjects(selected);
            draft.setAvailableSchedule(schedule->text().toStdString());
            draft.setLearningLevel(academic->currentData().toString().toStdString());
            draft.setBudgetPerHour(amount->text().toStdString());
        }
        string error;
        if (!save(error)) {
            draft = original;
            btnSave->setEnabled(true);
            QMessageBox::warning(&dialog, "Không thể lưu " + role, toQ(error));
            return;
        }
        dialog.accept();
    });
    name->setFocus();
    return dialog.exec() == QDialog::Accepted;
}

template <class Profile>
QString add(QWidget* parent, Vector<Profile*>& records, function<string()> nextId,
            function<bool()> persist, function<void()> refresh) {
    constexpr bool tutor = is_same_v<Profile, Tutor>;
    string prefix = tutor ? "GS" : "SV";
    QString role = tutor ? "gia sư" : "học sinh";
    QString lastSaved;
    for (;;) {
        Profile draft;
        string id = nextId();
        if (id.empty() || !FileManager::storageError().empty()) {
            QMessageBox::warning(parent, "Không thể tạo hồ sơ", FileManager::storageError().empty()
                ? "Không đọc được sổ hợp đồng để kiểm tra mã đã sử dụng." : toQ(FileManager::storageError()));
            return lastSaved;
        }
        auto error = idError(toQ(id), toQ(prefix), "Mã " + role, [&](string key) {
            for (auto* item : records) if (item && item->getPersonID() == key) return true;
            return false;
        });
        if (!error.isEmpty()) { QMessageBox::warning(parent, "Không thể tạo mã", error); return lastSaved; }
        draft.setPersonID(id);
        if constexpr (!tutor) draft.setPreferredTutorGender("Khong");
        if (!edit(parent, draft, false, records, [&](string& message) {
            auto* item = new Profile(draft);
            records.push_back(item);
            if (persist()) return true;
            records.pop_back();
            delete item;
            message = FileManager::storageError();
            if (message.empty()) message = "Không thể lưu dữ liệu. Dữ liệu cũ không bị thay đổi.";
            return false;
        })) return lastSaved;
        lastSaved = toQ(id);
        refresh();
        UiFeedback::notify(parent, "Đã lưu bản ghi thành công.");
        if (QMessageBox::question(parent, "Nhập thêm bản ghi",
            "Đã lưu " + role + ". Bạn có muốn nhập tiếp không?",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return lastSaved;
    }
}

} // namespace ProfileEditor
