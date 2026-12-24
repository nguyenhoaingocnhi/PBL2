#include "MainWindow.h"
#include "ManagementUi.h"
#include "LoginWindow.h"
#include "StatisticsView.h"
#include "SubjectCounts.h"
#include "ClassService.h"
#include "GradeUtils.h"
#include "ContractService.h"
#include "ContractPage.h"
#include "ProfileDetails.h"
#include "TextUtils.h"
#include "Validator.h"
#include "ScheduleUtils.h"
#include "ScheduleEditor.h"
#include "AreaUtils.h"
#include "SubjectUtils.h"
#include "UiFeedback.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QColor>
#include <QDate>
#include <QDateTime>
#include <QGuiApplication>
#include <QDateEdit>
#include <QLocale>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QIcon>
#include <QPixmap>
#include <QSize>
#include <QCoreApplication>
#include <QStyle>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QPaintEvent>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QScreen>
#include <QSizePolicy>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStringList>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QWidget>
#include <QVector>
#include <QMap>
#include <QPainterPath>
#include <QGraphicsDropShadowEffect>
#include <QRadialGradient>
#include <QLinearGradient>
#include <QPolygonF>
#include <QFontMetrics>

#include <algorithm>
#include <cmath>
#include <QResizeEvent>
#include <functional>
#include <set>
#include <utility>
#include <QTime>
#include <QTimer>

using namespace std;
using namespace ManagementUi;

namespace {

bool phoneMatches(string phone, QString query) {
    string digits = Validator::phoneDigits(query.toStdString());
    if (digits.empty()) return false;
    return Validator::phoneDigits(phone).find(digits) != string::npos;
}

// ---------------------------------------------------------------------------
// Kiểm tra dữ liệu nhập: mỗi hàm trả về thông báo lỗi (rỗng nếu hợp lệ).
// Ô nhập sai được tô đỏ, con trỏ nhảy vào ô sai đầu tiên để người dùng nhập lại.
// ---------------------------------------------------------------------------
void markInvalid(QLineEdit* e, bool bad) {
    if (!e || e->property("invalid").toBool() == bad) return;
    e->setProperty("invalid", bad);
    e->style()->unpolish(e);
    e->style()->polish(e);
    e->update();
}

QString idError(QString id, QString prefix, QString what,
                function<bool(string)> exists) {
    if (id.isEmpty()) return what + QString::fromUtf8(" không được để trống.");
    if (!QRegularExpression("^" + prefix + "\\d{3,}$").match(id).hasMatch()) {
        return what + QString::fromUtf8(" phải có dạng %2 (%1 cộng ít nhất 3 chữ số).").arg(prefix, prefix + "001");
    }
    if (exists(id.toStdString())) {
        return what + " " + id + QString::fromUtf8(" đã tồn tại, vui lòng nhập mã khác.");
    }
    return QString();
}

QString nameError(QString name) {
    name = name.simplified();
    if (name.isEmpty()) return "Vui lòng nhập họ tên.";
    static QRegularExpression validName(R"(^\p{L}[\p{L}\p{M}]*(?:[ .’'-]+\p{L}[\p{L}\p{M}]*)*$)");
    if (!validName.match(name).hasMatch() || name.size() < 2) {
        return "Họ tên cần ít nhất hai chữ cái, không chứa số hoặc ký hiệu lạ.";
    }
    return {};
}

QString phoneError(QString phone) {
    if (!Validator::isMobilePhone(phone.toStdString())) {
        return "Nhập số di động 10 chữ số, ví dụ 0905 123 456.";
    }
    return {};
}

QString dateError(QString d, QString what) {
    if (d.isEmpty()) return what + QString::fromUtf8(" không được để trống.");
    if (!Validator::isValidDate(d.toStdString())) {
        return what + QString::fromUtf8(" không hợp lệ (định dạng dd/MM/yyyy, ví dụ 25/12/2008).");
    }
    return QString();
}

QString dobError(QString d, int minAge, int maxAge, QString who) {
    QString e = dateError(d, QString::fromUtf8("Ngày sinh"));
    if (!e.isEmpty()) return e;
    QDate dt = QDate::fromString(d, "dd/MM/yyyy");
    QDate today = QDate::currentDate();
    if (dt > today) return QString::fromUtf8("Ngày sinh không được ở tương lai.");
    int age = today.year() - dt.year();
    if (today.month() < dt.month() || (today.month() == dt.month() && today.day() < dt.day())) --age;
    if (age < minAge || age > maxAge) {
        return QString::fromUtf8("Tuổi của %1 phải từ %2 đến %3 (ngày sinh nhập vào cho %4 tuổi).")
            .arg(who).arg(minAge).arg(maxAge).arg(age);
    }
    return QString();
}

QString gradeText(Tutor& tutor) {
    QStringList names;
    for (auto& grade : tutor.getTeachingGrades()) names << QString::fromStdString(grade);
    return names.isEmpty() ? QString::fromUtf8("Chưa khai báo") : names.join(", ");
}

QString scheduleInputError(QString text) {
    return ScheduleUtils::valid(text.toStdString()) ? QString() :
        QString::fromUtf8("Chọn lại lịch. Mỗi ngày có một khung giờ, giờ kết thúc phải sau giờ bắt đầu.");
}

QString moneyError(QString m, QString what) {
    if (!Validator::isNonNegativeNumber(m.toStdString())) {
        return what + QString::fromUtf8(" phải là số nguyên không âm (ví dụ 200000).");
    }
    return QString();
}

// Gom lỗi của cả form: tô đỏ mọi ô sai, đưa con trỏ vào ô sai đầu tiên, báo tất cả lỗi một lần.
class FormCheck {
    QVector<QLineEdit*> bad_;
public:
    void check(QLineEdit* f, QString err) {
        markInvalid(f, !err.isEmpty());
        // Each field owns its error label; place it immediately beneath the input.
        auto* error = qobject_cast<QLabel*>(f->property("validationLabel").value<QObject*>());
        if (!error && err.isEmpty()) return;
        if (!error) {
            error = new QLabel(f->parentWidget());
            error->setObjectName("inlineValidationError");
            error->setStyleSheet("color:#dc324f;font-size:11px;background:transparent;");
            error->setWordWrap(true);
            if (auto* form = qobject_cast<QFormLayout*>(f->parentWidget()->layout())) {
                // Position the error in its own row, immediately after the corresponding field row.
                int row = -1; QFormLayout::ItemRole role;
                form->getWidgetPosition(f, &row, &role);
                if (row >= 0) form->insertRow(row + 1, error);
            }
            error->setProperty("field", QVariant::fromValue(static_cast<QObject*>(f)));
            error->setParent(f->parentWidget());
            f->setProperty("validationLabel", QVariant::fromValue(static_cast<QObject*>(error)));
        }
        error->setText(err); error->setVisible(!err.isEmpty());
        if (!err.isEmpty()) bad_.push_back(f);
    }
    bool report(QWidget*) {
        if (bad_.isEmpty()) return true;
        bad_[0]->setFocus(); bad_[0]->selectAll(); return false;
    }
};

// Kiểm tra ngay khi gõ: ô chuyển đỏ nếu nội dung sai định dạng.
void attachLive(QLineEdit* e, function<QString(QString)> fn) {
    QObject::connect(e, &QLineEdit::textChanged, e, [e, fn](QString t) {
        QString v = t.trimmed();
        QString error = fn(v);
        markInvalid(e, !error.isEmpty());
        // Keep the message local to its input, without interrupting the form.
        auto* label = qobject_cast<QLabel*>(e->property("validationLabel").value<QObject*>());
        if (!label && error.isEmpty()) return;
        if (!label) {
            if (auto* form = qobject_cast<QFormLayout*>(e->parentWidget()->layout())) {
                label = new QLabel(e->parentWidget());
                label->setStyleSheet("color:#dc324f;font-size:11px;background:transparent;");
                label->setWordWrap(true);
                int row = -1; QFormLayout::ItemRole role;
                form->getWidgetPosition(e, &row, &role);
                if (row >= 0) form->insertRow(row + 1, label);
                e->setProperty("validationLabel", QVariant::fromValue(static_cast<QObject*>(label)));
            }
        }
        if (label) { label->setText(error); label->setVisible(!error.isEmpty()); }
    });
}

}  // namespace

namespace {
// Dùng chung màu chữ và màu nút với các trang quản lý.
const QString GRADIENT = "qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #204CBD,stop:1 #346BDE)";
const QString ON_ACCENT = "#FFFFFF";

// Style chung cho các hộp thoại thêm/sửa
QString dialogStyle() {
    return "QDialog { background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 #E7F5FF,stop:1 #F3EBFF); } QLabel { background:transparent; color:#4A587F; } "
           "QLineEdit, QComboBox, QSpinBox, QDateEdit { background:#FFFFFF; border:1px solid #D9E1F6; border-radius:8px; "
           "padding:7px 10px; color:#0F1E4A; } "
           "QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDateEdit:focus { border:1px solid #2959DA; } "
           "QLineEdit[invalid=\"true\"] { border:1px solid #D64545; background:#FEF2F2; }";
}

using StudentState = ClassService::StudentState;
const QStringList STUDENT_FILTERS{
    "Tất cả", STUDENT_MATCHED, STUDENT_NEEDS_TUTOR, STUDENT_LOCKED, STUDENT_NO_SCHEDULE
};
const QStringList TUTOR_FILTERS{
    "Tất cả", TUTOR_READY, TUTOR_LOCKED, TUTOR_UNAVAILABLE
};

// Chỉ quản trị viên thay đổi khóa. Hết giờ trống hoặc đủ học sinh không tự khóa gia sư.
enum TutorState { Ready = 1, Locked, Blocked };

TutorState tutorState(Tutor& tutor, const QMap<QString, QString>& restrictions) {
    if (!tutor.getIsAvailable()) return Locked;
    return restrictions.contains(QString::fromStdString(tutor.getPersonID())) ? Blocked : Ready;
}

QString tutorStateLabel(TutorState state) {
    if (state == Locked) return TUTOR_LOCKED;
    return state == Ready ? TUTOR_READY : TUTOR_UNAVAILABLE;
}

const QString BG = "transparent";
const QString CARD_BG = "#FFFFFF";
const QString BORDER = "#E1E8F8";


const QString DARK_BTN = "#2F8CFF";
const QString DARK_HOVER = "#1E4FD0";

const QString RED = "#B54745";
const QString RED_BG = "#FDEDEC";
const QString GREEN = "#087A62";
const QString GREEN_BG = "#E0F7EE";
const QString PEACH_BG = "#FFEDD5";
const QString PEACH_TEXT = "#C2410C";
const QString CLASS_OPEN = QString::fromUtf8(TutoringClass::OPEN);
const QStringList CLASS_FILTERS{"Tất cả", CLASS_OPEN, CLASS_LOCKED};

QWidget* classBadge(bool locked) {
    if (locked) return pillBadge(CLASS_LOCKED, RED_BG, RED, true);
    return pillBadge(CLASS_OPEN, GREEN_BG, GREEN, true);
}

// Khóa hoặc mở lại lớp không làm thay đổi thứ tự theo mã.
QVector<TutoringClass*> classesByDescendingId(const Vector<TutoringClass*>& classes,
                                              std::map<string, TutoringClass>& lockedClasses) {
    QVector<TutoringClass*> ordered;
    ordered.reserve(static_cast<int>(classes.size() + lockedClasses.size()));
    for (auto* item : classes) ordered.append(item);
    for (auto& entry : lockedClasses) ordered.append(&entry.second);
    auto number = [](TutoringClass* item) {
        const string id = item->getClassID();
        return id.rfind("LH", 0) == 0 ? TextUtils::toLongLong(id.substr(2), -1) : -1LL;
    };
    stable_sort(ordered.begin(), ordered.end(), [number](auto* a, auto* b) {
        return number(a) > number(b);
    });
    return ordered;
}

// Chừa đủ chỗ cho cả ba nút. Tên, môn và lịch chia phần còn lại khi đổi cỡ cửa sổ.
void fitClassColumns(QTableWidget* table) {
    fitColumns(table);
    auto* header = table->horizontalHeader();
    header->setStretchLastSection(false);
    header->setMinimumSectionSize(50);
    header->setSectionResizeMode(QHeaderView::Stretch);
    auto fixed = [header](int column, int width) {
        header->setSectionResizeMode(column, QHeaderView::Fixed);
        header->resizeSection(column, width);
    };
    int actions = table->columnCount() - 1;
    fixed(0, 68);
    fixed(3, 64);
    table->horizontalHeaderItem(3)->setTextAlignment(Qt::AlignCenter);
    if (table->columnCount() == 9) fixed(6, 114); // Học phí chỉ có ở trang quản lý lớp.
    fixed(actions - 1, 110);
    fixed(actions, 116);
}

// Tiêu đề hộp thoại thêm và sửa.
QWidget* dialogHeader(QString title, QString iconName) {
    auto* h = new QFrame;
    h->setObjectName("dialogHeader");
    h->setFixedHeight(56);
    h->setStyleSheet(QString("QFrame#dialogHeader { background:%1; border:none; border-radius:12px; }").arg(GRADIENT));
    auto* l = new QHBoxLayout(h);
    l->setContentsMargins(18, 0, 18, 0);
    auto* t = new QLabel(title, h);
    l->addWidget(lineIcon(iconName, Qt::white, 22));
    t->setStyleSheet(QString("background:transparent; color:%1; font-size:16px; font-weight:800;").arg(ON_ACCENT));
    l->addWidget(t);
    l->addStretch();
    return h;
}

QPushButton* button(QString text, bool primary = true, QWidget* parent = nullptr) {
    auto* b = new QPushButton(text, parent);
    b->setCursor(Qt::PointingHandCursor);
    if (primary) {
        styleBannerButton(b);
    } else {
        b->setFixedHeight(40);
        b->setStyleSheet(
            "QPushButton{background:white;color:#274672;border:1px solid #D4DFEF;"
            "border-radius:9px;padding:0 15px;font-size:13px;font-weight:600;}"
            "QPushButton:hover{background:#F0F5FF;border-color:#97B4EA;color:#204CBF;}"
            "QPushButton:pressed{background:#DEE9FF;}"
            "QPushButton:disabled{background:#EFF2F8;color:#8F9AB1;}");
    }
    return b;
}

QLineEdit* streetAddress(QWidget* parent, string value = {}) {
    auto* field = new QLineEdit(QString::fromStdString(value), parent);
    field->setObjectName("streetAddress");
    field->setPlaceholderText("Số nhà, tên đường, phường/xã");
    return field;
}

QComboBox* areaCombo(QString placeholder, QWidget* parent = nullptr) {
    auto* box = new QComboBox(parent);
    box->addItem(placeholder, QString());
    for (auto& area : AreaUtils::names()) {
        auto name = QString::fromStdString(area);
        box->addItem(name, name);
    }
    box->setAccessibleDescription("Chọn quận, huyện Đà Nẵng");
    return box;
}

QStringList areaNames(Vector<string> areas) {
    QStringList names;
    for (auto& area : areas) {
        auto name = AreaUtils::canonical(area);
        names << QString::fromStdString(name.empty() ? area : name);
    }
    names.removeDuplicates();
    return names;
}

QString hourlyLabel(string amount, bool budget = false) {
    auto value = TextUtils::toLongLong(amount, -1);
    if (budget && value == 0) return "Không giới hạn";
    if (value < 0) return "Chưa đặt";
    return QLocale(QLocale::Vietnamese).toString(qlonglong(value)) + " đ/giờ";
}

QString classServiceFeeLabel(const string& hourlyRate) {
    const auto fee = ContractService::classServiceFee(TextUtils::toLongLong(hourlyRate));
    return QLocale(QLocale::Vietnamese).toString(qlonglong(fee)) + " đ";
}

QString scheduleSummary(string value) {
    return value.empty() ? QString("Chưa xếp lịch") : ScheduleEditor::summary(QString::fromStdString(value));
}

QString freeScheduleSummary(Vector<string> windows) {
    if (windows.empty()) return "Không còn khung trống";
    string value;
    for (const auto& window : windows) {
        if (!value.empty()) value += ",";
        value += window;
    }
    return scheduleSummary(value);
}

QPushButton* blueButton(QString text, QWidget* parent = nullptr) {
    return button(text, true, parent);
}

QProgressBar* progress(int value, QString color = BLUE, int height = 6) {
    auto* p = new QProgressBar;
    p->setRange(0, 100);
    p->setValue(value);
    p->setTextVisible(false);
    p->setFixedHeight(height);
    p->setStyleSheet(QString(
        "QProgressBar { background:#E1E8F8; border:none; border-radius:%2px; }"
        "QProgressBar::chunk { background:%1; border-radius:%2px; }")
        .arg(color).arg(height / 2));
    return p;
}

// Avatar tròn vẽ bằng QPainter (khử răng cưa) nên không bao giờ bị cắt méo như khi dùng
// border-radius của stylesheet trong ô bảng.
class AvatarCircle : public QWidget {
    QString text_;
    QColor bg_;
    QColor fg_;
public:
    AvatarCircle(QString text, QColor bg, QColor fg, int size, QWidget* parent = nullptr)
        : QWidget(parent), text_(text), bg_(bg), fg_(fg) {
        setFixedSize(size, size);
        setAttribute(Qt::WA_TranslucentBackground, true);
    }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        p.setBrush(bg_);
        p.drawEllipse(QRectF(0.5, 0.5, width() - 1.0, height() - 1.0));
        QFont f = font();
        f.setPixelSize(13);
        f.setBold(true);
        p.setFont(f);
        p.setPen(fg_);
        p.drawText(rect(), Qt::AlignCenter, text_);
    }
};

QString toQ(string v) { return QString::fromStdString(v); }

// Custom reusable Donut Chart Widget
class DonutChartWidget : public QWidget {
    Q_OBJECT
    int percent;
    QColor arcColor;
    QColor bgColor;
    QString centerMain;
    QString centerSub;
    bool isDark;
public:
    DonutChartWidget(int percent, QColor arcColor, QColor bgColor,
                     QString centerMain, QString centerSub,
                     bool isDark = false, QWidget* parent = nullptr)
        : QWidget(parent), percent(percent), arcColor(arcColor), bgColor(bgColor),
          centerMain(centerMain), centerSub(centerSub), isDark(isDark) {
        setFixedSize(140, 140);
    }

    void setPercent(int p, QString mainText) {
        percent = p;
        centerMain = mainText;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        QRectF r(12, 12, width() - 24, height() - 24);
        int penWidth = 14;

        QPen bgPen(bgColor, penWidth, Qt::SolidLine, Qt::RoundCap);
        p.setPen(bgPen);
        p.drawArc(r, 0, 360 * 16);

        QPen arcPen(arcColor, penWidth, Qt::SolidLine, Qt::RoundCap);
        p.setPen(arcPen);
        p.drawArc(r, 90 * 16, -int((percent / 100.0) * 360 * 16));

        p.setPen(isDark ? QColor("#FFFFFF") : QColor("#0F1E4A"));
        QFont fMain = p.font();
        fMain.setPointSize(16);
        fMain.setBold(true);
        p.setFont(fMain);
        p.drawText(QRectF(0, height() / 2 - 20, width(), 24), Qt::AlignCenter, centerMain);

        p.setPen(isDark ? QColor("#4AA8FF") : QColor("#7F8BB0"));
        QFont fSub = p.font();
        fSub.setPointSize(8);
        fSub.setBold(true);
        p.setFont(fSub);
        p.drawText(QRectF(0, height() / 2 + 5, width(), 16), Qt::AlignCenter, centerSub);
    }
};


// Sáu môn phổ biến nhất. Chiều dài mỗi thanh tỉ lệ với số gia sư của môn đó.
class BarChartWidget : public QWidget {
    QStringList names;
    QVector<double> counts;

public:
    BarChartWidget() {
        setMinimumHeight(145);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    void setData(QStringList subjects, QVector<double> totals) {
        names = subjects;
        counts = totals;
        update();
    }

    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        auto font = painter.font();
        font.setPixelSize(12);
        painter.setFont(font);
        if (counts.empty()) {
            painter.setPen(QColor(TEXT_MUTED));
            painter.drawText(rect(), Qt::AlignCenter, "Chưa có dữ liệu");
            return;
        }
        double largest = *max_element(counts.begin(), counts.end());
        int row = height() / counts.size();
        int left = qMin(width() / 3, 86);
        int span = width() - left - 30;
        for (int i = 0; i < counts.size(); ++i) {
            int y = row * i;
            painter.setPen(QColor(TEXT_SUBTLE));
            painter.drawText(QRect(0, y, left - 5, row), Qt::AlignLeft | Qt::AlignVCenter,
                             painter.fontMetrics().elidedText(names[i], Qt::ElideRight, left - 5));
            painter.setPen(QColor(TEXT_MAIN));
            painter.drawText(QRect(width() - 26, y, 26, row), Qt::AlignRight | Qt::AlignVCenter,
                             QString::number(counts[i]));
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor("#E6EBFA"));
            QRectF bar(left, y + row / 2 - 4, span, 8);
            painter.drawRoundedRect(bar, 4, 4);
            bar.setWidth(span * counts[i] / qMax(1.0, largest));
            QLinearGradient gradient(bar.topLeft(), bar.topRight());
            gradient.setColorAt(0, QColor::fromHsv(190 + i * 12, 214, 229));
            gradient.setColorAt(1, QColor::fromHsv(212 + i * 12, 170, 245));
            painter.setBrush(gradient);
            painter.drawRoundedRect(bar, 4, 4);
        }
    }
};

void avatarPalette(QString seed, QString& bg, QString& fg) {
    static const char* pal[][2] = {{"#E6EEFF", "#0B7A68"}, {"#FCE7F3", "#9D174D"}, {"#D3F4E3", "#2A7556"},
                                   {"#FEF3C7", "#92400E"}, {"#E8EBFD", "#3F4AA8"}, {"#CFFAFE", "#155E75"}};
    uint h = 0;
    for (QChar ch : seed) h = h * 31 + ch.unicode();
    bg = QString(pal[h % 6][0]);
    fg = QString(pal[h % 6][1]);
}

QString initialsOf(QString name) {
    QStringList parts = name.trimmed().split(' ', Qt::SkipEmptyParts);
    if (parts.isEmpty()) return QString("?");
    return parts.last().left(1).toUpper();
}

class ProfileNameCell final : public QWidget {
    AvatarCircle* avatar = nullptr;
    QLabel* fullName = nullptr;
    QLabel* phoneIcon = nullptr;

    int nameHeight(int width) const {
        return fullName->fontMetrics().boundingRect(
            QRect(0, 0, qMax(width, 1), 1000), Qt::TextWordWrap, fullName->text()).height() + 2;
    }

public:
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override {
        const int reserved = avatar && width >= 148 ? 40 : 4;
        return nameHeight(width - reserved) + (phoneIcon ? 20 : 0);
    }

    ProfileNameCell(QString name, QString phone, bool showAvatar = false) {
        setAccessibleName(name);
        auto* l = new QHBoxLayout(this);
        l->setContentsMargins(2, 0, 2, 0);
        l->setSpacing(6);
        if (showAvatar) {
            QString bg, fg;
            avatarPalette(name, bg, fg);
            avatar = new AvatarCircle(initialsOf(name), QColor(bg), QColor(fg), 30, this);
            l->addWidget(avatar, 0, Qt::AlignVCenter);
        }
        auto* col = new QVBoxLayout;
        col->setContentsMargins(0, 0, 0, 0);
        col->setSpacing(3);
        col->addStretch();
        fullName = label(name, 12, true, TEXT_MAIN);
        fullName->setWordWrap(true);
        fullName->setTextFormat(Qt::PlainText);
        col->addWidget(fullName);
        if (!phone.isEmpty()) {
            auto* phoneRow = new QWidget(this);
            phoneRow->setFixedHeight(17);
            auto* subRow = new QHBoxLayout(phoneRow);
            subRow->setContentsMargins(0, 0, 0, 0);
            subRow->setSpacing(4);
            phoneIcon = new QLabel(this);
            setLucide(phoneIcon, "phone", QColor(TEXT_MUTED), 12);
            subRow->addWidget(phoneIcon);
            subRow->addWidget(label(phone, 12, false, TEXT_MUTED));
            subRow->addStretch();
            col->addWidget(phoneRow);
        }
        col->addStretch();
        l->addLayout(col, 1);
    }

protected:
    void resizeEvent(QResizeEvent* event) override {
        const bool showAvatar = avatar && width() >= 148;
        if (avatar) avatar->setVisible(showAvatar);
        int textWidth = width() - 4 - (showAvatar ? 36 : 0);
        if (phoneIcon) phoneIcon->setVisible(textWidth >= 96);
        if (textWidth > 0) fullName->setFixedHeight(nameHeight(textWidth));
        QWidget::resizeEvent(event);
    }
};

QLabel* profileText(QString text, QString color, bool bold = false) {
    auto* cell = label(text, 12, bold, color);
    cell->setWordWrap(true);
    cell->setTextFormat(Qt::PlainText);
    cell->setContentsMargins(2, 0, 4, 0);
    return cell;
}

// Dành đủ chỗ cho các thao tác. Tên, môn và giờ rảnh chia phần chiều rộng còn lại.
void fitProfileColumns(QTableWidget* table, bool isTutor) {
    auto* header = table->horizontalHeader();
    header->setMinimumSectionSize(50);
    header->setStretchLastSection(false);
    header->setSectionResizeMode(QHeaderView::Stretch);
    auto fix = [header](int index, int width) {
        header->setSectionResizeMode(index, QHeaderView::Fixed);
        header->resizeSection(index, width);
    };
    fix(0, 66);
    if (isTutor) {
        fix(2, 82);
        fix(4, 70);
        fix(5, 112);
        fix(7, 105);
        fix(8, 130);
        fix(9, 146);
        fix(10, 116);
    } else {
        fix(2, 52);
        table->horizontalHeaderItem(2)->setTextAlignment(Qt::AlignCenter);
        fix(5, 105);
        fix(6, 112);
        fix(7, 110);
        fix(8, 152);
    }
    table->verticalHeader()->setDefaultSectionSize(64);
}

QComboBox* combo(QStringList items, int width = 150) {
    auto* c = new QComboBox;
    c->addItems(items);
    c->setFixedSize(width, 42);
    c->setStyleSheet(
        "QComboBox { background:white; border:1px solid #D9E1F6; border-radius:10px; "
        "padding:0 10px; font-size:12px; color:#4A587F; }"
        "QComboBox::drop-down { border:none; width:24px; }");
    return c;
}


QWidget* header(QWidget* parent, QString username) {
    auto* h = new QFrame(parent);
    h->setObjectName("workspaceHeader");
    h->setFixedHeight(56);
    h->setStyleSheet("QFrame#workspaceHeader{background:transparent;border:none;}");
    auto* row = new QHBoxLayout(h);
    row->setContentsMargins(24, 0, 24, 0);
    row->setSpacing(12);

    auto* today = label("", 13, true, "#304C7C");
    today->setObjectName("adminToday");
    row->addWidget(today);
    row->addStretch();

    auto* avatar = label(username.left(1).toUpper(), 15, true, BLUE);
    avatar->setAlignment(Qt::AlignCenter);
    avatar->setFixedSize(34, 34);
    avatar->setStyleSheet("background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 #149CFF,stop:1 #8642EE);border:2px solid white;border-radius:17px;color:white;font-size:15px;font-weight:700;");
    row->addWidget(avatar);
    auto* account = new QVBoxLayout;
    account->setSpacing(0);
    account->setAlignment(Qt::AlignVCenter);
    account->addWidget(label(username, 13, true));
    account->addWidget(label("Quản trị viên", 11, false, "#45557C"));
    row->addLayout(account);
    return h;
}

QFrame* metricCard(QString title, QLabel*& value, QString iconName, QString background, QString ink) {
    auto* f = card();
    f->setStyleSheet(QString("QFrame#appCard{background:qlineargradient(x1:0,y1:0,x2:1,y2:1,"
                            "stop:0 white,stop:1 %1);border:2px solid white;border-radius:16px;}")
                     .arg(background));
    auto* row = new QHBoxLayout(f);
    row->setContentsMargins(15, 11, 14, 11);
    row->setSpacing(4);
    auto* numbers = new QVBoxLayout;
    numbers->setSpacing(3);
    auto* caption = label(title, 13, true, "#354979");
    caption->setWordWrap(true);
    numbers->addWidget(caption);
    value = label("0", 29, true, ink);
    value->setAccessibleName(title);
    numbers->addWidget(value);
    row->addLayout(numbers, 1);
    row->addWidget(lineIcon(iconName, QColor(ink), 26));
    return f;
}

void drawSparkle(QPainter& p, QPointF c, qreal r, QColor col) {
    QRadialGradient halo(c, r * 2.4);
    QColor h = col;
    h.setAlpha(col.alpha() / 3);
    QColor h0 = col;
    h0.setAlpha(0);
    halo.setColorAt(0, h);
    halo.setColorAt(1, h0);
    p.setPen(Qt::NoPen);
    p.setBrush(halo);
    p.drawEllipse(c, r * 2.4, r * 2.4);

    QPainterPath star;
    qreal k = r * 0.22;
    star.moveTo(c.x(), c.y() - r);
    star.quadTo(c.x() + k, c.y() - k, c.x() + r, c.y());
    star.quadTo(c.x() + k, c.y() + k, c.x(), c.y() + r);
    star.quadTo(c.x() - k, c.y() + k, c.x() - r, c.y());
    star.quadTo(c.x() - k, c.y() - k, c.x(), c.y() - r);
    p.setBrush(col);
    p.drawPath(star);
}

// Nền "vũ trụ pastel công nghệ": tinh vân màu, dải sáng cong, sao lấp lánh, hành tinh có viền sáng
class CosmicBackdrop : public QWidget {
public:
    explicit CosmicBackdrop(QWidget* parent = nullptr) : QWidget(parent) {}
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        qreal W = width(), H = height();
        QLinearGradient base(0, 0, W, H);
        base.setColorAt(0.0, QColor("#E3EFFF"));
        base.setColorAt(0.5, QColor("#E4E8FF"));
        base.setColorAt(1.0, QColor("#F3E6FF"));
        p.fillRect(rect(), base);

        auto glow = [&](QPointF c, qreal r, QColor col) {
            QRadialGradient g(c, r);
            QColor c1 = col;
            c1.setAlpha(0);
            g.setColorAt(0, col);
            g.setColorAt(1, c1);
            p.setPen(Qt::NoPen);
            p.setBrush(g);
            p.drawEllipse(c, r, r);
        };
        // tinh vân: xanh lơ - tím - hồng
        glow(QPointF(W * 0.30, H * 0.05), W * 0.42, QColor(90, 200, 255, 120));
        glow(QPointF(W * 0.88, H * 0.38), W * 0.34, QColor(170, 130, 255, 110));
        glow(QPointF(W * 0.55, H * 1.02), W * 0.40, QColor(255, 150, 215, 105));
        glow(QPointF(W * 0.05, H * 0.85), W * 0.30, QColor(120, 150, 255, 90));

        // dải ánh sáng cong (light ribbons) ở nửa dưới
        for (int i = 0; i < 4; ++i) {
            QPainterPath ribbon;
            qreal y0 = H * (0.70 + 0.07 * i);
            ribbon.moveTo(-20, y0);
            ribbon.cubicTo(W * 0.30, y0 - H * 0.16, W * 0.60, y0 + H * 0.12, W + 20, y0 - H * 0.10 - i * 6);
            QLinearGradient lg(0, 0, W, 0);
            lg.setColorAt(0.0, QColor(255, 255, 255, 0));
            lg.setColorAt(0.5, QColor(255, 255, 255, 120 - i * 18));
            lg.setColorAt(1.0, QColor(190, 160, 255, 140 - i * 20));
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QBrush(lg), 2.2 - i * 0.4));
            p.drawPath(ribbon);
        }

        // hành tinh góc phải dưới: thân + viền sáng + khí quyển
        QPointF pc(W * 0.99, H * 1.04);
        qreal pr = qMin(W, H) * 0.30;
        QRadialGradient atm(pc, pr * 1.35);
        atm.setColorAt(0.70, QColor(200, 170, 255, 0));
        atm.setColorAt(0.78, QColor(200, 190, 255, 120));
        atm.setColorAt(1.0, QColor(200, 190, 255, 0));
        p.setPen(Qt::NoPen);
        p.setBrush(atm);
        p.drawEllipse(pc, pr * 1.35, pr * 1.35);
        QRadialGradient pg(pc + QPointF(-pr * 0.35, -pr * 0.4), pr * 1.3);
        pg.setColorAt(0, QColor(255, 255, 255, 235));
        pg.setColorAt(0.45, QColor(190, 205, 255, 170));
        pg.setColorAt(1, QColor(150, 130, 255, 120));
        p.setBrush(pg);
        p.setPen(QPen(QColor(255, 255, 255, 230), 2.4));
        p.drawEllipse(pc, pr, pr);

        // sao lấp lánh (vị trí cố định theo tỉ lệ cửa sổ)
        struct S { double x, y, r; int tint; };
        static constexpr S stars[] = {{0.34, 0.07, 7, 0}, {0.66, 0.04, 5, 1}, {0.94, 0.17, 8, 2}, {0.47, 0.36, 4, 0},
                                  {0.78, 0.70, 6, 1}, {0.24, 0.90, 5, 2}, {0.71, 0.93, 7, 0}, {0.54, 0.60, 4, 1},
                                  {0.12, 0.30, 5, 2}, {0.87, 0.88, 4, 1}, {0.40, 0.78, 3, 0}, {0.58, 0.22, 3, 2}};
        for (auto& st : stars) {
            QColor col = st.tint == 0 ? QColor(255, 255, 255, 245)
                       : st.tint == 1 ? QColor(160, 225, 255, 240) : QColor(255, 190, 235, 240);
            drawSparkle(p, QPointF(W * st.x, H * st.y), st.r, col);
        }
    }
};

// Thanh menu trái: xanh sapphire sâu, tinh vân phát sáng, sao lấp lánh, viền phải sáng
class StarrySidebar : public QFrame {
public:
    explicit StarrySidebar(QWidget* parent = nullptr) : QFrame(parent) {}
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        qreal W = width(), H = height();
        QLinearGradient base(0, 0, 0, H);
        base.setColorAt(0.0, QColor("#0A36C4"));
        base.setColorAt(0.5, QColor("#0A2793"));
        base.setColorAt(1.0, QColor("#07185F"));
        p.fillRect(rect(), base);
        auto glow = [&](QPointF c, qreal r, QColor col) {
            QRadialGradient g(c, r);
            QColor c1 = col;
            c1.setAlpha(0);
            g.setColorAt(0, col);
            g.setColorAt(1, c1);
            p.setPen(Qt::NoPen);
            p.setBrush(g);
            p.drawEllipse(c, r, r);
        };
        glow(QPointF(W * 0.1, H * 0.05), W * 1.2, QColor(60, 190, 255, 110));
        glow(QPointF(W * 1.0, H * 0.45), W * 1.1, QColor(140, 90, 255, 100));
        glow(QPointF(W * 0.2, H * 0.98), W * 1.2, QColor(255, 120, 210, 80));
        // sao
        struct S { double x, y, r; };
        static constexpr S stars[] = {{0.88, 0.07, 3.2}, {0.55, 0.20, 2.2}, {0.92, 0.33, 3.0}, {0.10, 0.47, 2.2},
                                  {0.85, 0.58, 2.6}, {0.30, 0.70, 2.0}, {0.93, 0.80, 3.2}, {0.06, 0.92, 2.4},
                                  {0.62, 0.95, 2.0}, {0.42, 0.12, 1.8}};
        for (auto& st : stars) drawSparkle(p, QPointF(W * st.x, H * st.y), st.r, QColor(255, 255, 255, 230));
        // viền phải phát sáng
        QLinearGradient edge(0, 0, 0, H);
        edge.setColorAt(0, QColor(120, 220, 255, 220));
        edge.setColorAt(0.5, QColor(160, 140, 255, 200));
        edge.setColorAt(1, QColor(255, 150, 220, 200));
        p.setPen(QPen(QBrush(edge), 2));
        p.drawLine(QPointF(W - 1, 0), QPointF(W - 1, H));
    }
};

} // namespace

MainWindow::MainWindow(QWidget* parent, QString username)
    : QMainWindow(parent), adminName(username) {
    // Đăng nhập lại sau khi đăng xuất phải mở phiên đọc mới trong cùng thư mục.
    FileManager::setDataDirectory(FileManager::dataPath(""));
    students = FileManager::loadStudents();
    tutors = FileManager::loadTutors();
    classes = FileManager::loadClasses();
    FileManager::protectLoadedFiles();
    ClassService classService(students, tutors, classes);
    classService.synchronize();
    int brokenReferences = classService.countBrokenReferences();
    int invalidClasses = classService.countInvalidClasses(false);
    if (!FileManager::storageError().empty()) {
        QString issue = QString::fromStdString(FileManager::storageError());
        QTimer::singleShot(0, this, [this, issue]() {
            QMessageBox::critical(this, QString::fromUtf8("Lỗi đọc dữ liệu — đã khóa lưu"),
                issue + QString::fromUtf8("\nDữ liệu gốc được giữ nguyên. Hãy sao lưu và sửa file TXT trước khi mở lại ứng dụng."));
        });
    }
    if (!FileManager::recoveryError().empty()) {
        QString issue = QString::fromStdString(FileManager::recoveryError());
        QTimer::singleShot(0, this, [this, issue]() {
            QMessageBox::critical(this, QString::fromUtf8("Không thể khôi phục dữ liệu"),
                issue + QString::fromUtf8("\nĐã khóa lưu trong phiên này. Hãy kiểm tra dữ liệu và mở lại ứng dụng."));
        });
    }
    if (brokenReferences > 0 || invalidClasses > 0) {
        QTimer::singleShot(0, this, [this, brokenReferences, invalidClasses]() {
            QMessageBox::warning(this, "Cảnh báo dữ liệu lớp học",
                QString("Có %1 lớp thiếu hồ sơ học sinh hoặc gia sư và %2 lớp có dữ liệu không hợp lệ. "
                        "Hãy kiểm tra dữ liệu lớp học trước khi đồng bộ hợp đồng và năm học.")
                    .arg(brokenReferences).arg(invalidClasses));
        });
    }

    // Chỉ tự cập nhật hợp đồng và năm học khi dữ liệu đã được kiểm tra đầy đủ.
    bool readyForSchoolYear = false;
    if (FileManager::storageError().empty() && FileManager::recoveryError().empty() &&
        !brokenReferences && !invalidClasses) {
        ContractService ledger(students, tutors, classes);
        string error;
        readyForSchoolYear = ledger.ensureClassContracts(error);
        if (!readyForSchoolYear) {
            QTimer::singleShot(0, this, [this, error]() {
                QMessageBox::warning(this, "Không thể đồng bộ hợp đồng lớp", QString::fromStdString(error));
            });
        }
    }

    setWindowTitle("TutorFlow | Quản lý gia sư và học sinh");
    setMinimumSize(940, 510);
    resize(1360, 830);
    if (screen()) {
        QSize desktop = screen()->availableGeometry().size();
        resize(size().boundedTo(desktop - QSize(20, 48)));
    }

    auto* central = new CosmicBackdrop(this);
    central->setObjectName("centralWidget");
    auto* mainLayout = new QHBoxLayout(central);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    mainLayout->addWidget(createSidebar(), 0);

    stackedWidget = new QStackedWidget(central);
    stackedWidget->setObjectName("contentStack");
    stackedWidget->setStyleSheet(QString("QStackedWidget#contentStack { background:%1; border:none; }").arg(BG));

    stackedWidget->addWidget(createDashboardPage());     // 0
    stackedWidget->addWidget(createStudentPage());       // 1
    stackedWidget->addWidget(createTutorPage());         // 2
    stackedWidget->addWidget(createMatchingPage());      // 3
    stackedWidget->addWidget(createClassPage());         // 4
    auto* contracts = new QWidget(stackedWidget);
    auto* contractLayout = new QVBoxLayout(contracts);
    contractLayout->setContentsMargins(0, 0, 0, 0);
    contractLayout->setSpacing(0);
    contractLayout->addWidget(header(contracts, adminName));
    contractPage = new ContractPage(students, tutors, classes, contracts);
    connect(contractPage, &ContractPage::classLockRequested, this,
            [this](const QString& classId) { toggleClassLock(classId.toStdString()); });
    connect(contractPage, &ContractPage::ledgerChanged, this, &MainWindow::refreshStatisticsMetrics);
    contractLayout->addWidget(contractPage, 1);
    stackedWidget->addWidget(contracts);                 // 5
    stackedWidget->addWidget(createStatisticsPage());    // 6

    mainLayout->addWidget(stackedWidget, 1);
    setCentralWidget(central);
    auto* clock = new QTimer(this);
    clock->setSingleShot(true);
    clock->setTimerType(Qt::PreciseTimer);
    auto refreshDate = [this, clock, readyForSchoolYear] {
        const auto now = QDateTime::currentDateTime();
        const auto today = now.date();
        // Hẹn đúng đầu ngày mới. Kiểm tra mỗi phút để theo kịp thay đổi giờ hệ thống.
        const auto untilMidnight = now.msecsTo(today.addDays(1).startOfDay());
        clock->start(untilMidnight > 0 && untilMidnight < 60000 ? int(untilMidnight) : 60000);
        if (displayedDate == today) return;

        const bool dayChanged = displayedDate.isValid();
        const int year = GradeUtils::schoolYear(today.year(), today.month());
        const bool pending = readyForSchoolYear &&
            any_of(students.begin(), students.end(), [year](Student* s) { return s->getGradeYear() < year; });
        // Để người dùng hoàn tất biểu mẫu đang mở trước khi cập nhật hồ sơ và các bảng.
        if (dayChanged && pending && QApplication::activeModalWidget()) {
            clock->start(1000);
            return;
        }
        displayedDate = today;
        const auto text = QLocale(QLocale::Vietnamese).toString(today, "dddd, dd/MM/yyyy");
        for (auto* date : findChildren<QLabel*>("adminToday")) date->setText(text);
        if (pending) {
            string error;
            if (!ClassService(students, tutors, classes).advanceSchoolYear(year, error)) {
                QTimer::singleShot(0, this, [this, error]() {
                    QMessageBox::warning(this, "Không thể cập nhật năm học", toQ(error));
                });
            } else if (dayChanged) {
                refreshAll();
                return;
            }
        }
        if (dayChanged) refreshStatisticsMetrics();
    };
    connect(clock, &QTimer::timeout, this, refreshDate);
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this,
            [refreshDate](Qt::ApplicationState state) {
                if (state == Qt::ApplicationActive) refreshDate();
            });
    refreshDate();

    refreshAll();
}

MainWindow::~MainWindow() {
    for (size_t i = 0; i < students.size(); ++i) delete students[i];
    for (size_t i = 0; i < tutors.size(); ++i) delete tutors[i];
    for (size_t i = 0; i < classes.size(); ++i) delete classes[i];
}

QString MainWindow::joinStrings(Vector<string> items) {
    QStringList parts;
    for (auto& item : items) {
        if (!item.empty()) {
            parts << toQ(item);
        }
    }
    return parts.join(", ");
}

Student* MainWindow::findStudent(string id) {
    for (Student* student : students) {
        if (student->getPersonID() == id) {
            return student;
        }
    }
    return nullptr;
}

Tutor* MainWindow::findTutor(string id) {
    for (Tutor* tutor : tutors) {
        if (tutor->getPersonID() == id) {
            return tutor;
        }
    }
    return nullptr;
}

std::pair<Student*, Tutor*> MainWindow::classProfilesForDisplay(TutoringClass& lesson) {
    auto* student = findStudent(lesson.getStudentID());
    auto* tutor = findTutor(lesson.getTutorID());
    if (lockedClasses.count(lesson.getClassID())) {
        auto s = archivedStudents.find(lesson.getStudentID());
        auto t = archivedTutors.find(lesson.getTutorID());
        if (!student && s != archivedStudents.end()) student = &s->second;
        if (!tutor && t != archivedTutors.end()) tutor = &t->second;
    }
    return {student, tutor};
}

TutoringClass* MainWindow::findClass(string id) {
    auto locked = lockedClasses.find(id);
    if (locked != lockedClasses.end()) return &locked->second;
    for (TutoringClass* lesson : classes) {
        if (lesson->getClassID() == id) {
            return lesson;
        }
    }
    return nullptr;
}

void MainWindow::switchPage(int index) {
    if (stackedWidget) {
        stackedWidget->setCurrentIndex(index);
        if (index == 5 && contractPage) contractPage->refresh();
        if (index == 6 && contractPage) {
            contractPage->refresh();
            refreshStatisticsMetrics();
        }
    }
    // Giữ nút trên thanh điều hướng đồng bộ với trang đang mở.
    if (navGroup && navGroup->button(index)) navGroup->button(index)->setChecked(true);
}

void MainWindow::resetStudentFilters() {
    if (studentIdCombo) studentIdCombo->setCurrentIndex(0);
    if (studentAreaCombo) studentAreaCombo->setCurrentIndex(0);
    for (auto* e : {studentNameEdit, studentPhoneEdit, studentSubjectEdit, studentAddressEdit}) if (e) e->clear();
    if (studentStatusCombo && studentStatusCombo->currentIndex() != 0) studentStatusCombo->setCurrentIndex(0);
    else {
        populateStudentTable();
        jumpToRow(studentTable, 0);
    }
}

void MainWindow::resetTutorFilters() {
    if (tutorIdCombo) tutorIdCombo->setCurrentIndex(0);
    if (tutorAreaCombo) tutorAreaCombo->setCurrentIndex(0);
    for (auto* e : {tutorNameEdit, tutorPhoneEdit, tutorSubjectEdit, tutorAddressEdit}) if (e) e->clear();
    if (tutorExperienceCombo) tutorExperienceCombo->setCurrentIndex(0);
    if (tutorStatusCombo && tutorStatusCombo->currentIndex() != 0) tutorStatusCombo->setCurrentIndex(0);
    else {
        populateTutorTable();
        jumpToRow(tutorTable, 0);
    }
}

void MainWindow::resetClassFilters() {
    if (classIdCombo) classIdCombo->setCurrentIndex(0);
    for (auto* e : {classStudentEdit, classTutorEdit, classSubjectEdit, classScheduleEdit}) if (e) e->clear();
    if (classStatusCombo && classStatusCombo->currentIndex() != 0) classStatusCombo->setCurrentIndex(0);
    else {
        populateClassTable();
        jumpToRow(classTable, 0);
    }
}

void MainWindow::focusNewRecord(int pageIndex, QTableWidget* table, QString id) {
    // Khôi phục bộ lọc để bản ghi mới không bị ẩn.
    if (table == studentTable) resetStudentFilters();
    else if (table == tutorTable) resetTutorFilters();
    else if (table == classTable) resetClassFilters();

    switchPage(pageIndex);
    if (!table) return;

    for (int r = 0; r < table->rowCount(); ++r) {
        auto* lb = qobject_cast<QLabel*>(table->cellWidget(r, 0));
        if (!lb || lb->text() != id) continue;
        jumpToRow(table, r);
        table->selectRow(r);
        table->scrollTo(table->model()->index(r, 0), QAbstractItemView::PositionAtCenter);
        break;
    }
}

QWidget* MainWindow::createSidebar() {
    auto* panel = new StarrySidebar;
    panel->setObjectName("appSidebar");
    panel->setFixedWidth(screen() && screen()->availableGeometry().width() < 1100 ? 188 : 212);
    panel->setStyleSheet(
        "QFrame#appSidebar{background:transparent;border:none;}"
        "QPushButton{text-align:left;padding-left:14px;background:transparent;"
        "color:#F0F5FF;border:none;border-radius:9px;font-size:14px;font-weight:500;}"
        "QPushButton:hover{background:rgba(255,255,255,45);color:white;}"
        "QPushButton:checked{background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #058FE6,stop:1 #644DF2);"
        "border:1px solid #91E7FF;color:white;font-weight:700;}"
        "QPushButton:focus:checked{border:1px solid white;}"
        "QPushButton#logout{font-weight:700;color:white;}"
        "QPushButton#logout:hover{background:#553848;color:#FFE2DA;}");
    auto* layout = new QVBoxLayout(panel);
    const bool compact = screen() && screen()->availableGeometry().height() < 680;
    layout->setContentsMargins(14, compact ? 8 : 17, 14, compact ? 8 : 16);
    layout->setSpacing(compact ? 2 : 5);

    auto* brand = new QHBoxLayout;
    brand->setContentsMargins(8, 0, 0, 8);
    brand->setSpacing(10);
    auto* icon = new QLabel;
    setLucide(icon, "graduation-cap", QColor("#2F57D5"), 25);
    icon->setAlignment(Qt::AlignCenter);
    icon->setFixedSize(40, 40);
    icon->setStyleSheet("background:white;border-radius:12px;");
    brand->addWidget(icon);
    auto* names = new QVBoxLayout;
    names->setSpacing(0);
    names->addWidget(label("TutorFlow", 20, true, "#FFFFFF"));
    names->addWidget(label("Quản lý gia sư", 11, false, "#D5EBFF"));
    brand->addLayout(names, 1);
    layout->addLayout(brand);

    auto divider = [layout] {
        auto* line = new QFrame;
        line->setFixedHeight(1);
        line->setStyleSheet("background:rgba(235,245,255,60);border:none;");
        layout->addWidget(line);
    };
    auto menuButton = [&](QString text, QString name, QColor iconColor = QColor("#DFEAFF")) {
        auto* b = new QPushButton("   " + text, panel);
        setLucide(b, name, iconColor, 18);
        b->setMinimumHeight(compact ? 29 : 34);
        b->setMaximumHeight(42);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        b->setCursor(Qt::PointingHandCursor);
        layout->addWidget(b);
        return b;
    };

    divider();
    navGroup = new QButtonGroup(panel);
    navGroup->setExclusive(true);
    struct NavItem { QString icon, text, section; };
    QVector<NavItem> items = {
        {"layout-dashboard", "Tổng quan", "ĐIỀU HÀNH"},
        {"users", "Học sinh", "QUẢN LÝ"},
        {"graduation-cap", "Gia sư", ""},
        {"search", "Tìm gia sư", ""},
        {"book-open", "Lớp học", ""},
        {"file-text", "Hợp đồng", ""},
        {"chart-column", "Thống kê", "BÁO CÁO"}
    };
    for (int i = 0; i < items.size(); ++i) {
        auto item = items[i];
        if (!item.section.isEmpty()) {
            auto* section = label(item.section, 10, true, "#C5DEFF");
            section->setContentsMargins(14, compact ? 3 : 11, 0, 3);
            layout->addWidget(section);
        }
        auto* b = menuButton(item.text, item.icon);
        b->setCheckable(true);
        b->setChecked(i == 0);
        b->setObjectName(QString("navPage%1").arg(i));
        navGroup->addButton(b, i);
        connect(b, &QPushButton::clicked, this, [this, i] { switchPage(i); });
    }
    layout->addStretch();
    divider();
    // Chỉ hiện đường dẫn khôi phục nếu còn hồ sơ từ phiên bản cũ.
    legacyRecordsButton = menuButton("Dữ liệu cũ", "file-text");
    legacyRecordsButton->setObjectName("legacyRecords");
    legacyRecordsButton->setVisible(hasLegacyRecords());
    connect(legacyRecordsButton, &QPushButton::clicked, this, &MainWindow::showLegacyRecords);
    auto* passwordButton = menuButton("Đổi mật khẩu", "user-round");
    passwordButton->setObjectName("changeAdminPassword");
    connect(passwordButton, &QPushButton::clicked, this, &MainWindow::changePassword);
    auto* logoutBtn = menuButton("Đăng xuất", "log-out", Qt::white);
    logoutBtn->setObjectName("logout");
    connect(logoutBtn, &QPushButton::clicked, this, [this]() {
        auto* login = new LoginWindow();
        login->setAttribute(Qt::WA_DeleteOnClose, true);
        login->show();
        close();
    });

    return panel;
}

// -------------------------------------------------------------
// 0. DASHBOARD PAGE
// -------------------------------------------------------------
// Khi cửa sổ hẹp, dành cả chiều ngang cho bảng lớp và đặt hai biểu đồ bên dưới.
class DashboardPanels final : public QWidget {
public:
    QBoxLayout* body = new QHBoxLayout(this);
    QBoxLayout* side = new QVBoxLayout;

protected:
    void resizeEvent(QResizeEvent* event) override {
        QWidget::resizeEvent(event);
        bool narrow = width() < 946;
        body->setDirection(narrow ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        side->setDirection(narrow ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
        side->setStretch(0, narrow ? 1 : 0);
    }
};

QWidget* MainWindow::createDashboardPage() {
    auto* page = new QWidget;
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    root->addWidget(header(page, adminName));

    auto* scroll = new QScrollArea(page);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->viewport()->setAutoFillBackground(false);
    scroll->setStyleSheet(QString("QScrollArea { background:%1; border:none; }").arg(BG));

    auto* content = new QWidget;
    content->setObjectName("pageContent");
    content->setStyleSheet(QString("QWidget#pageContent { background:%1; }").arg(BG));
    auto* l = new QVBoxLayout(content);
    l->setContentsMargins(24, 12, 24, 18);
    l->setSpacing(16);

    auto* headerRow = new QHBoxLayout;
    headerRow->setSpacing(10);
    headerRow->addWidget(pageIcon("layout-dashboard"));
    auto* overviewTitle = label("Tổng quan hệ thống", 24, true);
    overviewTitle->setWordWrap(true);
    headerRow->addWidget(overviewTitle, 1);
    auto* btnAddStudent = button(" Thêm học sinh");
    auto* btnAddTutor = button(" Thêm gia sư");
    auto* btnFindTutor = button(" Tìm gia sư", false);
    btnAddStudent->setStyleSheet(btnAddStudent->styleSheet().replace("#1768EE", "#078ECD").replace("#6241DF", "#245AEC"));
    btnAddTutor->setStyleSheet(btnAddTutor->styleSheet().replace("#1768EE", "#6454DF").replace("#6241DF", "#9A38D0"));
    setLucide(btnAddStudent, "user-round-plus", Qt::white);
    setLucide(btnAddTutor, "graduation-cap", Qt::white);
    setLucide(btnFindTutor, "search", QColor(BLUE));
    headerRow->addWidget(btnAddStudent);
    headerRow->addWidget(btnAddTutor);
    headerRow->addWidget(btnFindTutor);

    connect(btnAddStudent, &QPushButton::clicked, this, &MainWindow::onAddStudent);
    connect(btnAddTutor, &QPushButton::clicked, this, &MainWindow::onAddTutor);
    connect(btnFindTutor, &QPushButton::clicked, this, [this]() { switchPage(3); });

    l->addLayout(headerRow);

    auto* metrics = new QHBoxLayout;
    metrics->setSpacing(14);
    metrics->addWidget(metricCard("Tổng học sinh", dashTotalStudentsLabel, "users", "#E0EEFF", "#2457CF"), 1);
    metrics->addWidget(metricCard("Tổng gia sư", dashTotalTutorsLabel, "graduation-cap", "#EDE4FF", "#6B39C2"), 1);
    metrics->addWidget(metricCard("Lớp đang mở", dashActiveClassesLabel, "book-open", "#D1F9F3", "#087965"), 1);
    metrics->addWidget(metricCard("Tỷ lệ ghép đủ môn", dashMatchRateLabel, "handshake", "#FFECD9", "#B25808"), 1);
    l->addLayout(metrics);

    auto* panels = new DashboardPanels;
    auto* body = panels->body;
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(16);
    auto* recentCard = card();
    auto* rcLayout = new QVBoxLayout(recentCard);
    rcLayout->setContentsMargins(15, 14, 15, 10);
    rcLayout->setSpacing(12);

    auto* rHead = new QHBoxLayout;
    rHead->setSpacing(8);
    rHead->addWidget(lineIcon("book-open", QColor(BLUE)));
    rHead->addWidget(label("Lớp học gần đây", 17, true));
    rHead->addStretch();
    auto* seeAll = new QPushButton(QString::fromUtf8("Xem tất cả"), recentCard);
    seeAll->setObjectName("dashboardAllClasses");
    seeAll->setCursor(Qt::PointingHandCursor);
    seeAll->setStyleSheet(
        "QPushButton { background:transparent; color:#2458E6; border:none; "
        "font-size:13px; font-weight:600; padding:4px; } QPushButton:hover { color:#1E4FD0; }");
    connect(seeAll, &QPushButton::clicked, this, [this]() {
        resetClassFilters();
        jumpToRow(classTable, 0);
        switchPage(4);
        classTable->scrollToTop();
    });
    rHead->addWidget(seeAll);
    rcLayout->addLayout(rHead);

    dashboardRecentTable = new QTableWidget(0, 7, recentCard);
    dashboardRecentTable->setObjectName("recentClasses");
    dashboardRecentTable->setHorizontalHeaderLabels({
        QString::fromUtf8("MÃ LỚP"),
        QString::fromUtf8("HỌC SINH"),
        QString::fromUtf8("GIA SƯ"),
        QString::fromUtf8("KHỐI"),
        QString::fromUtf8("MÔN HỌC"),
        QString::fromUtf8("TRẠNG THÁI"),
        QString::fromUtf8("THAO TÁC")
    });
    styleTable(dashboardRecentTable);
    dashboardRecentTable->setMinimumHeight(338);
    dashboardRecentTable->verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    rcLayout->addWidget(dashboardRecentTable, 1);
    body->addWidget(recentCard, 7);

    auto* side = panels->side;
    side->setSpacing(14);
    auto* status = card();
    auto* summary = new QVBoxLayout(status);
    summary->setContentsMargins(17, 14, 17, 16);
    summary->setSpacing(8);
    auto addGroup = [&](QString title, QString first, QString second, QString color,
                        QLabel*& firstCount, QLabel*& secondCount) {
        summary->addWidget(label(title, 15, true));
        auto* counts = new QHBoxLayout;
        counts->setSpacing(5);
        counts->addWidget(label(first, 12, false, TEXT_SUBTLE));
        firstCount = label("0", 13, true, color);
        counts->addWidget(firstCount);
        counts->addStretch();
        counts->addWidget(label(second, 12, false, TEXT_SUBTLE));
        secondCount = label("0", 13, true);
        counts->addWidget(secondCount);
        summary->addLayout(counts);
        auto* bar = progress(0, color, 8);
        bar->setAccessibleName(title);
        summary->addWidget(bar);
        return bar;
    };
    matchedBar = addGroup("Trạng thái học sinh", STUDENT_MATCHED, STUDENT_NEEDS_TUTOR, BLUE,
                          dashMatchedStudentsLabel, dashUnmatchedStudentsLabel);
    dashNoScheduleLabel = label("", 12, false, "#7E22CE");
    dashNoScheduleLabel->setObjectName("dashboardNoSchedule");
    summary->addWidget(dashNoScheduleLabel);
    dashLockedStudentsLabel = label("", 12, false, RED);
    summary->addWidget(dashLockedStudentsLabel);
    summary->addSpacing(4);
    availableBar = addGroup("Trạng thái gia sư", TUTOR_READY, TUTOR_LOCKED, "#0D9488",
                            dashAvailTutorsLabel, dashLockedTutorsLabel);
    dashUnavailableTutorsLabel = label("", 12, false, PEACH_TEXT);
    summary->addWidget(dashUnavailableTutorsLabel);
    side->addWidget(status);
    auto* subjects = card();
    auto* chart = new QVBoxLayout(subjects);
    chart->setContentsMargins(17, 14, 17, 12);
    chart->setSpacing(4);
    auto* chartHeading = new QHBoxLayout;
    chartHeading->setSpacing(8);
    chartHeading->addWidget(lineIcon("chart-column", QColor(BLUE)));
    chartHeading->addWidget(label("Gia sư theo môn dạy", 15, true), 1);
    chart->addLayout(chartHeading);
    dashChartTutorSubject = new BarChartWidget;
    dashChartTutorSubject->setAccessibleDescription("Sáu môn có nhiều gia sư nhất");
    chart->addWidget(dashChartTutorSubject, 1);
    side->addWidget(subjects, 1);
    body->addLayout(side, 3);
    l->addWidget(panels, 1);

    scroll->setWidget(content);
    content->setAutoFillBackground(false);
    root->addWidget(scroll, 1);
    return page;
}

void MainWindow::populateDashboardRecentTable() {
    if (!dashboardRecentTable) return;
    const auto recent = classesByDescendingId(classes, lockedClasses);
    int count = min(5, static_cast<int>(recent.size()));
    dashboardRecentTable->setRowCount(0);
    dashboardRecentTable->setRowCount(count);

    for (int i = 0; i < count; ++i) setClassRow(dashboardRecentTable, i, *recent[i]);
    fitClassColumns(dashboardRecentTable);
}

// -------------------------------------------------------------
// 1. QUẢN LÝ HỌC SINH
// -------------------------------------------------------------
QWidget* MainWindow::createStudentPage() {
    auto* page = new QWidget;
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(header(page, adminName));

    auto* scroll = new QScrollArea(page);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->viewport()->setAutoFillBackground(false);
    scroll->setStyleSheet(QString("QScrollArea { background:%1; border:none; }").arg(BG));

    auto* content = new QWidget;
    content->setObjectName("pageContent");
    content->setStyleSheet(QString("QWidget#pageContent { background:%1; }").arg(BG));
    auto* l = new QVBoxLayout(content);
    l->setContentsMargins(24, 10, 24, 14);
    l->setSpacing(12);

    auto* topCard = new QFrame(content);
    applyBanner(topCard, "#4AA8FF", "#7C8CF0");
    auto* topLayout = new QHBoxLayout(topCard);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(12);

    topLayout->addWidget(pageIcon("users"));
    topLayout->addWidget(label("Quản lý học sinh", 24, true, TEXT_MAIN), 1);

    auto* btnAddStudent = button(" Thêm học sinh", true, topCard);
    setLucide(btnAddStudent, "user-round-plus", Qt::white);
    connect(btnAddStudent, &QPushButton::clicked, this, &MainWindow::onAddStudent);
    styleBannerButton(btnAddStudent);
    topLayout->addWidget(btnAddStudent);
    l->addWidget(topCard);

    auto* stuSummary = new QHBoxLayout;
    stuSummary->setSpacing(14);
    stuSummary->addWidget(infoTileWithLabel(QString::fromUtf8("Tổng học sinh"), stuSumTotal, "0", "#4AA8FF"), 1);
    stuSummary->addWidget(infoTileWithLabel(STUDENT_MATCHED, stuSumMatched, "0", GREEN), 1);
    stuSummary->addWidget(infoTileWithLabel(STUDENT_NEEDS_TUTOR, stuSumUnmatched, "0", "#F59E0B"), 1);
    stuSummary->addWidget(infoTileWithLabel(STUDENT_NO_SCHEDULE, stuSumNoSchedule, "0", "#7E22CE"), 1);
    stuSummary->addWidget(infoTileWithLabel(STUDENT_LOCKED, stuSumLocked, "0", RED), 1);
    stuSummary->addWidget(infoTileWithLabel(QString::fromUtf8("Ngân sách TB/giờ"), stuSumAvgBudget, "0đ", "#7C8CF0"), 1);
    l->addLayout(stuSummary);

    // Khu vực và địa chỉ có bộ lọc riêng.
    studentIdCombo = new QComboBox;
    studentNameEdit = searchField(QString::fromUtf8("Họ tên"));
    studentPhoneEdit = searchField(QString::fromUtf8("SĐT"));
    studentSubjectEdit = searchField(QString::fromUtf8("Môn học"));
    studentAddressEdit = searchField(QString::fromUtf8("Địa chỉ"));
    studentAreaCombo = areaCombo("Tất cả");
    studentStatusCombo = combo(STUDENT_FILTERS);
    connect(studentStatusCombo, &QComboBox::currentTextChanged, this, [this]() { populateStudentTable(); jumpToRow(studentTable, 0); });
    studentStatusCombo->setParent(content);
    studentStatusCombo->hide();  // trạng thái dùng bộ tab phía dưới
    l->addWidget(createSearchPanel({
        {"Mã HS", studentIdCombo}, {QString::fromUtf8("Họ và tên"), studentNameEdit},
        {QString::fromUtf8("Số điện thoại"), studentPhoneEdit},
        {QString::fromUtf8("Môn học"), studentSubjectEdit},
        {"Khu vực", studentAreaCombo}, {"Địa chỉ", studentAddressEdit}
    }, [this]() { populateStudentTable(); jumpToRow(studentTable, 0); }, [this]() { resetStudentFilters(); }));

    {
        auto* tabRow = new QHBoxLayout;
        tabRow->setSpacing(10);
        stuTabs = statusTabs(tabRow, studentStatusCombo, STUDENT_FILTERS);
        tabRow->addStretch();
        l->addLayout(tabRow);
    }

    // Table Card
    auto* tableCard = card();
    auto* tl = new QVBoxLayout(tableCard);
    tl->setContentsMargins(13, 12, 13, 10);

    studentTable = new AdaptiveTable(9, tableCard, {{5, 1020}, {6, 910}, {4, 790}});
    studentTable->setObjectName("studentTable");
    studentTable->setHorizontalHeaderLabels({
        QString::fromUtf8("Mã HS"),
        QString::fromUtf8("Học sinh"),
        QString::fromUtf8("Khối"),
        QString::fromUtf8("Môn học"),
        QString::fromUtf8("Giờ còn trống"),
        QString::fromUtf8("Khu vực"),
        QString::fromUtf8("Ngân sách"),
        QString::fromUtf8("Trạng thái"),
        QString::fromUtf8("Thao tác")
    });
    styleTable(studentTable, "#4AA8FF");
    studentTable->setMinimumHeight(251);

    tl->addWidget(studentTable);
    tl->addWidget(pager(studentTable, QString::fromUtf8("học sinh"), tableCard));
    l->addWidget(tableCard, 1);
    scroll->setWidget(content);
    content->setAutoFillBackground(false);
    root->addWidget(scroll, 1);
    return page;
}

void MainWindow::populateStudentTable() {
    if (!studentTable) return;
    QStringList ids;
    for (size_t i = 0; i < students.size(); ++i) ids << toQ(students[i]->getPersonID());
    syncIdFilter(studentIdCombo, ids);
    QString idFilter = studentIdCombo ? studentIdCombo->currentData().toString() : QString();
    QString nameFilter = studentNameEdit ? studentNameEdit->text().trimmed() : QString();
    QString phoneFilter = studentPhoneEdit ? studentPhoneEdit->text().trimmed() : QString();
    QString subjectFilter = studentSubjectEdit ? studentSubjectEdit->text().trimmed() : QString();
    QString addressFilter = studentAddressEdit ? studentAddressEdit->text().trimmed() : QString();
    string areaFilter = studentAreaCombo->currentData().toString().toStdString();
    int statusFilter = studentStatusCombo->currentIndex();

    ClassService assignmentService(students, tutors, classes);
    Vector<Student*> filtered;
    for (size_t i = 0; i < students.size(); ++i) {
        Student* s = students[i];
        if (!idFilter.isEmpty() && toQ(s->getPersonID()) != idFilter) continue;
        if (!nameFilter.isEmpty() && !matchesSearch(toQ(s->getFullName()), nameFilter)) continue;
        if (!phoneFilter.isEmpty() && !phoneMatches(s->getPhone(), phoneFilter)) continue;
        if (!addressFilter.isEmpty() && !matchesSearch(toQ(s->getAddress()), addressFilter)) continue;
        if (!areaFilter.empty() && s->getArea() != areaFilter) continue;
        const auto remaining = assignmentService.unmatchedSubjects(*s);
        const auto state = studentStates.value(s);
        if (statusFilter > 0 && static_cast<int>(state) != statusFilter) continue;
        const QString subjects = (state == StudentState::NeedsTutor || state == StudentState::NoSchedule)
            ? joinStrings(remaining) : joinStrings(s->getNeedSubjects());
        if (!subjectFilter.isEmpty() && !matchesSearch(subjects, subjectFilter)) continue;
        filtered.push_back(s);
    }

    studentTable->setRowCount(0);
    studentTable->setRowCount(static_cast<int>(filtered.size()));
    for (size_t i = 0; i < filtered.size(); ++i) {
        Student* s = filtered[i];
        int row = static_cast<int>(i);

        studentTable->setCellWidget(row, 0, label(QString::fromStdString(s->getPersonID()), 12, true, BLUE));

        studentTable->setCellWidget(row, 1, new ProfileNameCell(toQ(s->getFullName()), toQ(s->getPhone())));
        auto* grade = profileText(toQ(s->getGrade()), TEXT_MAIN, true);
        grade->setAlignment(Qt::AlignCenter);
        studentTable->setCellWidget(row, 2, grade);
        const auto remaining = assignmentService.unmatchedSubjects(*s);
        const auto state = studentStates.value(s);
        const bool noSchedule = state == StudentState::NoSchedule;
        const bool needsTutor = state == StudentState::NeedsTutor || noSchedule;
        const QString subjects = joinStrings(needsTutor ? remaining : s->getNeedSubjects());
        studentTable->setCellWidget(row, 3, profileText(subjects, BLUE, true));
        studentTable->setCellWidget(row, 4,
            profileText(freeScheduleSummary(assignmentService.studentFreeSlots(*s)).replace(" · ", "\n"), GREEN, true));
        studentTable->setCellWidget(row, 5, label(s->getArea().empty() ? QString("—") : toQ(s->getArea()), 12));

        // Budget
        studentTable->setCellWidget(row, 6, profileText(hourlyLabel(s->getBudgetPerHour(), true), BLUE, true));

        // Status
        const bool covered = state == StudentState::Matched;
        const bool locked = state == StudentState::Locked;
        const QString statusText = STUDENT_FILTERS.at(static_cast<int>(state));
        const QString statusBg = locked ? RED_BG : covered ? GREEN_BG :
            noSchedule ? "#F3E8FF" : PEACH_BG;
        const QString statusFg = locked ? RED : covered ? GREEN :
            noSchedule ? "#7E22CE" : PEACH_TEXT;
        auto* status = pillBadge(statusText, statusBg, statusFg, true);
        status->setAccessibleDescription(locked ? "Đã khóa ghép lớp mới." : covered ? "Tất cả môn đã có gia sư." :
            noSchedule ? "Còn môn chưa ghép nhưng đã hết khung giờ rảnh." :
            (remaining.empty() ? "Chưa đăng ký môn học." : "Môn cần ghép · " + joinStrings(remaining)));
        studentTable->setCellWidget(row, 7, status);

        // Action buttons
        auto* actW = new QWidget;
        auto* actL = new QHBoxLayout(actW);
        actL->setContentsMargins(4, 2, 4, 2);
        actL->setSpacing(4);

        auto* btnView = new QPushButton(actW);
        setLucide(btnView, "eye", QColor("#2F8CFF"), 18);
        UiFeedback::describeAction(btnView, QString::fromUtf8("Xem chi tiết"));
        btnView->setFixedSize(32, 32);
        btnView->setStyleSheet("QPushButton { background:#E6EEFF; border:none; border-radius:16px; color:#2F8CFF; font-size:12px; } QPushButton:hover { background:#E1E8F8; }");

        auto* btnEdit = new QPushButton(actW);
        setLucide(btnEdit, "pencil", QColor("#2458E6"), 18);
        UiFeedback::describeAction(btnEdit, QString::fromUtf8("Chỉnh sửa"));
        btnEdit->setFixedSize(32, 32);
        btnEdit->setStyleSheet("QPushButton { background:#F3F6FF; border:none; border-radius:16px; color:#2458E6; font-size:12px; } QPushButton:hover { background:#E6EEFF; }");

        actL->addWidget(btnView);
        if (needsTutor && !remaining.empty()) {
            auto* search = new QPushButton(actW);
            search->setObjectName("studentFindTutor");
            search->setFixedSize(32, 32);
            search->setStyleSheet("QPushButton { background:#DDF8F1; border:none; border-radius:16px; } QPushButton:hover { background:#B7F0E1; }");
            setLucide(search, "search", QColor("#008674"), 18);
            UiFeedback::describeAction(search, noSchedule ? "Kiểm tra khả năng bổ sung môn" : "Tìm gia sư cho học sinh");
            connect(search, &QPushButton::clicked, this, [this, s] { openMatchingFor(s); });
            actL->addWidget(search);
        }
        actL->addWidget(btnEdit);
        auto* lockButton = profileLockButton(actW, locked, "toggleStudentAvailability",
                                             " ghép lớp mới cho " + toQ(s->getFullName()));
        actL->addWidget(lockButton);
        connect(lockButton, &QPushButton::clicked, this, [this, s]() {
            const bool locking = !s->getIsLocked();
            const size_t openCount = s->getEnrolledClasses().size();
            const QString title = locking ? "Xác nhận khóa học sinh" : "Xác nhận mở khóa học sinh";
            QString message = locking
                ? QString("Khóa ghép lớp mới cho học sinh %1 (%2)?\n"
                          "Tạm dừng tìm gia sư và thêm môn. Học sinh được loại khỏi tỷ lệ ghép.")
                      .arg(toQ(s->getFullName()), toQ(s->getPersonID()))
                : QString("Mở khóa ghép lớp cho học sinh %1 (%2)?\n"
                          "Có thể tìm gia sư cho các môn còn thiếu.")
                      .arg(toQ(s->getFullName()), toQ(s->getPersonID()));
            if (locking && openCount > 0) {
                message += QString("\n%1 lớp hiện tại và hợp đồng vẫn có hiệu lực.")
                               .arg(openCount);
            }
            if (QMessageBox::question(this, title, message, QMessageBox::Yes | QMessageBox::No,
                                      QMessageBox::No) != QMessageBox::Yes) return;
            string error;
            if (!ClassService(students, tutors, classes).setStudentLocked(*s, locking, error)) {
                QMessageBox::warning(this, "Không thể đổi trạng thái học sinh", toQ(error));
                return;
            }
            currentMatchedStudent = nullptr;
            currentMatchedTutor = nullptr;
            refreshAll();
            UiFeedback::notify(this, QString(s->getIsLocked() ? "Đã khóa ghép lớp mới cho %1."
                                                            : "Đã mở khóa ghép lớp cho %1.")
                                         .arg(toQ(s->getFullName())));
        });
        actL->addStretch();
        studentTable->setCellWidget(row, 8, actW);

        connect(btnView, &QPushButton::clicked, this, [this, s]() { onViewStudent(s); });
        connect(btnEdit, &QPushButton::clicked, this, [this, s]() { onEditStudent(s); });
    }
    fitColumns(studentTable);
    fitProfileColumns(studentTable, false);
}

// -------------------------------------------------------------
// 2. QUẢN LÝ GIA SƯ
// -------------------------------------------------------------
QWidget* MainWindow::createTutorPage() {
    auto* page = new QWidget;
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(header(page, adminName));

    auto* scroll = new QScrollArea(page);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->viewport()->setAutoFillBackground(false);
    scroll->setStyleSheet(QString("QScrollArea { background:%1; border:none; }").arg(BG));

    auto* content = new QWidget;
    content->setObjectName("pageContent");
    content->setStyleSheet(QString("QWidget#pageContent { background:%1; }").arg(BG));
    auto* l = new QVBoxLayout(content);
    l->setContentsMargins(24, 10, 24, 14);
    l->setSpacing(12);

    auto* topCard = new QFrame(content);
    applyBanner(topCard, "#6572E3", "#DB2777");
    auto* topLayout = new QHBoxLayout(topCard);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(12);

    topLayout->addWidget(pageIcon("graduation-cap"));
    topLayout->addWidget(label("Quản lý gia sư", 24, true, TEXT_MAIN), 1);

    auto* btnAddTutor = blueButton(QString::fromUtf8(" Thêm gia sư"), topCard);
    setLucide(btnAddTutor, "graduation-cap", QColor("#FFFFFF"));
    connect(btnAddTutor, &QPushButton::clicked, this, &MainWindow::onAddTutor);
    styleBannerButton(btnAddTutor);
    topLayout->addWidget(btnAddTutor);
    l->addWidget(topCard);

    auto* summary = new QHBoxLayout;
    summary->setSpacing(14);
    summary->addWidget(infoTileWithLabel(QString::fromUtf8("Tổng gia sư"), tutorSumTotal, "0", BLUE), 1);
    summary->addWidget(infoTileWithLabel(TUTOR_READY, tutorSumAvail, "0", GREEN), 1);
    summary->addWidget(infoTileWithLabel(TUTOR_LOCKED, tutorSumLocked, "0", RED), 1);
    unavailableTutorTile = infoTileWithLabel(TUTOR_UNAVAILABLE, tutorSumUnavailable, "0", PEACH_TEXT);
    summary->addWidget(unavailableTutorTile, 1);
    summary->addWidget(infoTileWithLabel(QString::fromUtf8("Học phí TB/giờ"), tutorSumAvgRate, "0đ", BLUE), 1);
    l->addLayout(summary);

    tutorIdCombo = new QComboBox;
    tutorNameEdit = searchField(QString::fromUtf8("Họ tên"));
    tutorPhoneEdit = searchField(QString::fromUtf8("SĐT"));
    tutorSubjectEdit = searchField(QString::fromUtf8("Môn"));
    tutorExperienceCombo = new QComboBox;
    tutorExperienceCombo->addItems({QString::fromUtf8("Tất cả"), QString::fromUtf8("Dưới 1 năm"),
                                     QString::fromUtf8("1–2 năm"), QString::fromUtf8("3–4 năm"),
                                     QString::fromUtf8("5–9 năm"), QString::fromUtf8("Từ 10 năm")});
    tutorAddressEdit = searchField(QString::fromUtf8("Địa chỉ"));
    tutorAreaCombo = areaCombo("Tất cả");
    tutorStatusCombo = combo(TUTOR_FILTERS);
    connect(tutorStatusCombo, &QComboBox::currentTextChanged, this, [this]() { populateTutorTable(); jumpToRow(tutorTable, 0); });
    tutorStatusCombo->setParent(content);
    tutorStatusCombo->hide();
    l->addWidget(createSearchPanel({
        {"Mã GS", tutorIdCombo}, {QString::fromUtf8("Họ và tên"), tutorNameEdit},
        {QString::fromUtf8("Số điện thoại"), tutorPhoneEdit},
        {QString::fromUtf8("Môn dạy"), tutorSubjectEdit},
        {QString::fromUtf8("Kinh nghiệm"), tutorExperienceCombo},
        {"Khu vực", tutorAreaCombo}, {"Địa chỉ", tutorAddressEdit}
    }, [this]() { populateTutorTable(); jumpToRow(tutorTable, 0); }, [this]() { resetTutorFilters(); }));

    {
        auto* tabRow = new QHBoxLayout;
        tabRow->setSpacing(10);
        tutorTabs = statusTabs(tabRow, tutorStatusCombo, TUTOR_FILTERS);
        tabRow->addStretch();
        l->addLayout(tabRow);
    }

    auto* tableCard = card();
    auto* tl = new QVBoxLayout(tableCard);
    tl->setContentsMargins(13, 12, 13, 10);

    tutorTable = new AdaptiveTable(11, tableCard, {{4, 1280}, {7, 1180}, {5, 1080}, {9, 1010}, {6, 815}});
    tutorTable->setObjectName("tutorTable");
    tutorTable->setHorizontalHeaderLabels({
        QString::fromUtf8("MÃ GS"),
        QString::fromUtf8("GIA SƯ"),
        QString::fromUtf8("KHỐI"),
        QString::fromUtf8("MÔN DẠY"),
        QString::fromUtf8("SỐ NĂM"),
        QString::fromUtf8("HỌC PHÍ"),
        QString::fromUtf8("GIỜ CÒN TRỐNG"),
        QString::fromUtf8("KHU VỰC"),
        QString::fromUtf8("TRẠNG THÁI"),
        QString::fromUtf8("LÝ DO"),
        QString::fromUtf8("THAO TÁC")
    });
    styleTable(tutorTable, "#6572E3");
    tutorTable->setMinimumHeight(251);

    tl->addWidget(tutorTable);
    tl->addWidget(pager(tutorTable, QString::fromUtf8("gia sư"), tableCard));
    l->addWidget(tableCard, 1);

    l->addStretch();
    scroll->setWidget(content);
    content->setAutoFillBackground(false);
    root->addWidget(scroll, 1);
    return page;
}

void MainWindow::populateTutorTable() {
    if (!tutorTable) return;
    ClassService assignmentService(students, tutors, classes);
    QStringList ids;
    for (size_t i = 0; i < tutors.size(); ++i) ids << toQ(tutors[i]->getPersonID());
    syncIdFilter(tutorIdCombo, ids);
    QString idFilter = tutorIdCombo ? tutorIdCombo->currentData().toString() : QString();
    QString nameFilter = tutorNameEdit ? tutorNameEdit->text().trimmed() : QString();
    QString phoneFilter = tutorPhoneEdit ? tutorPhoneEdit->text().trimmed() : QString();
    QString subjFilter = tutorSubjectEdit ? tutorSubjectEdit->text().trimmed() : QString();
    QString addressFilter = tutorAddressEdit ? tutorAddressEdit->text().trimmed() : QString();
    QString areaFilter = tutorAreaCombo->currentData().toString();
    int expFilter = tutorExperienceCombo ? tutorExperienceCombo->currentIndex() : 0;
    int statusFilter = tutorStatusCombo->currentIndex();

    Vector<Tutor*> filtered;
    for (size_t i = 0; i < tutors.size(); ++i) {
        Tutor* t = tutors[i];
        if (!idFilter.isEmpty() && toQ(t->getPersonID()) != idFilter) continue;
        if (!nameFilter.isEmpty() && !matchesSearch(toQ(t->getFullName()), nameFilter)) continue;
        if (!phoneFilter.isEmpty() && !phoneMatches(t->getPhone(), phoneFilter)) continue;
        if (!subjFilter.isEmpty() && !matchesSearch(joinStrings(t->getSubjects()), subjFilter)) continue;
        if (!addressFilter.isEmpty() && !matchesSearch(toQ(t->getAddress()), addressFilter)) continue;
        if (!areaFilter.isEmpty() && !areaNames(t->getTeachingAreas()).contains(areaFilter)) continue;
        int years = t->getYearsOfExperience();
        if ((expFilter == 1 && years >= 1) || (expFilter == 2 && (years < 1 || years > 2)) ||
            (expFilter == 3 && (years < 3 || years > 4)) ||
            (expFilter == 4 && (years < 5 || years > 9)) ||
            (expFilter == 5 && years < 10)) continue;
        if (statusFilter > 0 && tutorState(*t, tutorRestrictions) != statusFilter) continue;
        filtered.push_back(t);
    }

    bool hasBlocked = false;
    tutorTable->setRowCount(0);
    tutorTable->setRowCount(static_cast<int>(filtered.size()));
    for (size_t i = 0; i < filtered.size(); ++i) {
        Tutor* t = filtered[i];
        int row = static_cast<int>(i);

        tutorTable->setCellWidget(row, 0, label(QString::fromStdString(t->getPersonID()), 12, true, BLUE));
        tutorTable->setCellWidget(row, 1, new ProfileNameCell(toQ(t->getFullName()), toQ(t->getPhone()), true));
        tutorTable->setCellWidget(row, 2, profileText(gradeText(*t), TEXT_SUBTLE));
        tutorTable->setCellWidget(row, 3, profileText(joinStrings(t->getSubjects()), BLUE, true));
        tutorTable->setCellWidget(row, 4, label(QString::number(t->getYearsOfExperience()) + QString::fromUtf8(" năm"), 12, false, TEXT_MUTED));
        tutorTable->setCellWidget(row, 5, profileText(hourlyLabel(t->getRatePerHour()), BLUE, true));
        tutorTable->setCellWidget(row, 6,
            profileText(freeScheduleSummary(assignmentService.tutorFreeSlots(*t)).replace(" · ", "\n"), TEXT_MAIN));
        tutorTable->setCellWidget(row, 7, profileText(areaNames(t->getTeachingAreas()).join(", "), TEXT_SUBTLE));

        auto state = tutorState(*t, tutorRestrictions);
        bool locked = state == Locked;
        auto* status = pillBadge(tutorStateLabel(state),
                                 locked ? RED_BG : state == Ready ? GREEN_BG : PEACH_BG,
                                 locked ? RED : state == Ready ? GREEN : PEACH_TEXT, true);
        status->setAccessibleDescription(tutorRestrictions.value(
            toQ(t->getPersonID()), "Còn giờ trống và có thể nhận thêm học sinh."));
        tutorTable->setCellWidget(row, 8, status);
        if (state == Blocked) {
            hasBlocked = true;
            tutorTable->setCellWidget(row, 9,
                profileText(tutorRestrictions.value(toQ(t->getPersonID())), PEACH_TEXT, true));
        } else {
            auto* dash = label("—", 12, false, TEXT_MUTED);
            dash->setAlignment(Qt::AlignCenter);
            tutorTable->setCellWidget(row, 9, dash);
        }

        auto* actW = new QWidget;
        auto* actL = new QHBoxLayout(actW);
        actL->setContentsMargins(4, 2, 4, 2);
        actL->setSpacing(4);

        auto* btnView = new QPushButton(actW);
        setLucide(btnView, "eye", QColor("#2F8CFF"), 18);
        UiFeedback::describeAction(btnView, QString::fromUtf8("Xem chi tiết"));
        btnView->setFixedSize(32, 32);
        btnView->setStyleSheet("QPushButton { background:#E6EEFF; border:none; border-radius:16px; color:#2F8CFF; font-size:12px; } QPushButton:hover { background:#E1E8F8; }");

        auto* btnEdit = new QPushButton(actW);
        setLucide(btnEdit, "pencil", QColor("#2458E6"), 18);
        UiFeedback::describeAction(btnEdit, QString::fromUtf8("Chỉnh sửa"));
        btnEdit->setFixedSize(32, 32);
        btnEdit->setStyleSheet("QPushButton { background:#F3F6FF; border:none; border-radius:16px; color:#2458E6; font-size:12px; } QPushButton:hover { background:#E6EEFF; }");

        auto* lockButton = profileLockButton(actW, locked, "toggleTutorAvailability",
                                             " nhận lớp mới cho " + toQ(t->getFullName()));
        actL->addWidget(btnView);
        actL->addWidget(btnEdit);
        actL->addWidget(lockButton);
        actL->addStretch();
        tutorTable->setCellWidget(row, 10, actW);
        connect(lockButton, &QPushButton::clicked, this, [this, t]() {
            const bool locking = t->getIsAvailable();
            const size_t openCount = t->getTeachingClasses().size();
            const QString title = locking ? "Xác nhận khóa gia sư" : "Xác nhận mở khóa gia sư";
            QString message = locking
                ? QString("Khóa nhận lớp mới cho gia sư %1 (%2)?\n"
                          "Gia sư tạm ngừng nhận lớp và môn mới.")
                      .arg(toQ(t->getFullName()), toQ(t->getPersonID()))
                : QString("Mở khóa nhận lớp mới cho gia sư %1 (%2)?\n"
                          "Gia sư có thể nhận lớp khi đủ điều kiện.")
                      .arg(toQ(t->getFullName()), toQ(t->getPersonID()));
            if (locking && openCount > 0) {
                message += QString("\n%1 lớp đang dạy và hợp đồng vẫn có hiệu lực.")
                               .arg(openCount);
            }
            if (QMessageBox::question(this, title, message, QMessageBox::Yes | QMessageBox::No,
                                      QMessageBox::No) != QMessageBox::Yes) return;
            string error;
            if (!ClassService(students, tutors, classes).setTutorLocked(*t, locking, error)) {
                QMessageBox::warning(this, locking ? "Không thể khóa gia sư" : "Không thể mở khóa gia sư",
                                     toQ(error));
                return;
            }
            currentMatchedStudent = nullptr;
            currentMatchedTutor = nullptr;
            refreshAll();
            auto name = toQ(t->getFullName());
            auto reason = tutorRestrictions.value(toQ(t->getPersonID()));
            if (locking) UiFeedback::notify(this, "Đã khóa nhận lớp mới cho " + name + ".");
            else if (reason.isEmpty()) UiFeedback::notify(this, "Đã mở khóa cho " + name + ".");
            else UiFeedback::notify(this, "Đã mở khóa cho " + name + ". " + reason, false);
        });
        connect(btnView, &QPushButton::clicked, this, [this, t]() { onViewTutor(t); });
        connect(btnEdit, &QPushButton::clicked, this, [this, t]() { onEditTutor(t); });
    }
    static_cast<AdaptiveTable*>(tutorTable)->setColumnAvailable(9, hasBlocked);
    fitColumns(tutorTable);
    fitProfileColumns(tutorTable, true);
}

// -------------------------------------------------------------
// 3. TÌM GIA SƯ THÔNG MINH (SMART MATCHING)
// -------------------------------------------------------------
QWidget* MainWindow::createMatchingPage() {
    auto* page = new QWidget;
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(header(page, adminName));

    auto* scroll = new QScrollArea(page);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->viewport()->setAutoFillBackground(false);
    scroll->setStyleSheet(QString("QScrollArea { background:%1; border:none; }").arg(BG));

    auto* content = new QWidget;
    content->setObjectName("pageContent");
    content->setStyleSheet(QString("QWidget#pageContent { background:%1; }").arg(BG));
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(24, 4, 24, 10);
    layout->setSpacing(10);

    auto* heading = new QHBoxLayout;
    heading->setSpacing(12);
    heading->addWidget(pageIcon("search"));
    heading->addWidget(label("Tìm gia sư", 24, true), 1);
    findTutorButton = blueButton("Tìm gia sư phù hợp", content);
    findTutorButton->setEnabled(false);
    setLucide(findTutorButton, "search", Qt::white, 17);
    findTutorButton->setObjectName("findTutorButton");
    connect(findTutorButton, &QPushButton::clicked, this, &MainWindow::runSmartMatching);
    heading->addWidget(findTutorButton);
    layout->addLayout(heading);

    // Hồ sơ và môn học được chọn ở cùng một nơi để đối chiếu trước khi tìm.
    auto* request = card();
    auto* filters = new QHBoxLayout(request);
    filters->setSpacing(18);
    filters->setContentsMargins(18, 10, 18, 10);
    auto* student = new QVBoxLayout;
    student->setSpacing(6);
    auto* studentTitle = new QHBoxLayout;
    studentTitle->addWidget(label("Học sinh", 13, true));
    studentTitle->addStretch();
    matchReqGrade = label("", 12, true, BLUE);
    matchReqGrade->setStyleSheet("background:#EAF0FF;color:#2959DA;border-radius:6px;"
                                "padding:3px 9px;font-size:12px;font-weight:600;");
    studentTitle->addWidget(matchReqGrade);
    student->addLayout(studentTitle);
    matchStudentCombo = new QComboBox(request);
    matchStudentCombo->setObjectName("matchStudentCombo");
    matchStudentCombo->setAccessibleName("Học sinh cần ghép");
    matchStudentCombo->setMinimumContentsLength(18);
    matchStudentCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    matchStudentCombo->setFixedHeight(40);
    matchStudentCombo->setStyleSheet(
        "QComboBox { background:white; border:1px solid #CED9E9; border-radius:8px; "
        "padding:0 10px; font-size:13px; font-weight:600; color:#14274B; }"
        "QComboBox:hover, QComboBox:focus { border-color:#2959DA; }");
    connect(matchStudentCombo, &QComboBox::currentIndexChanged, this, &MainWindow::updateMatchingStudentReqs);
    student->addWidget(matchStudentCombo);
    filters->addLayout(student, 30);

    auto* subjects = new QVBoxLayout;
    subjects->setSpacing(6);
    auto* subjectTitle = new QHBoxLayout;
    subjectTitle->addWidget(label("Môn cần ghép", 13, true));
    subjectTitle->addStretch();
    matchReqSubject = label("", 12, true, BLUE);
    subjectTitle->addWidget(matchReqSubject);
    subjects->addLayout(subjectTitle);
    matchSubjectList = new QListWidget(request);
    matchSubjectList->setObjectName("matchSubjectList");
    matchSubjectList->setAccessibleName("Chọn một hoặc nhiều môn");
    matchSubjectList->setFixedHeight(40);
    matchSubjectList->setSelectionMode(QAbstractItemView::NoSelection);
    matchSubjectList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    matchSubjectList->setStyleSheet(
        "QListWidget { background:#F6F9FF; border:1px solid #DCE5F4; border-radius:8px; "
        "padding:3px; font-size:13px; color:#14274B; }"
        "QListWidget::item { padding:5px 8px; border-radius:5px; }"
        "QListWidget::item:hover { background:#E6EEFF; }");
    connect(matchSubjectList, &QListWidget::itemChanged, this, [this] {
        clearMatchingCandidates();
        auto selected = selectedMatchSubjects();
        findTutorButton->setEnabled(!selected.empty());
        matchReqSubject->setText(QString("%1/%2").arg(selected.size()).arg(matchSubjectList->count()));
        matchReqSubject->setAccessibleDescription(joinStrings(selected));
    });
    subjects->addWidget(matchSubjectList);
    filters->addLayout(subjects, 22);

    auto* needs = new QGridLayout;
    needs->setHorizontalSpacing(12);
    needs->setVerticalSpacing(5);
    auto addNeed = [&](int row, QString iconName, QString title, QLabel*& value, QString color) {
        auto* icon = new QLabel(request);
        setLucide(icon, iconName, QColor(color), 16);
        needs->addWidget(icon, row, 0);
        needs->addWidget(label(title, 12, false, TEXT_SUBTLE), row, 1);
        value = label("", 13, true, TEXT_MAIN);
        value->setWordWrap(true);
        needs->addWidget(value, row, 2);
    };
    addNeed(0, "map-pin", "Khu vực", matchReqArea, "#7956CB");
    addNeed(1, "wallet", "Ngân sách", matchReqBudget, "#0D9488");
    addNeed(2, "book-open", "Giờ rảnh còn lại", matchReqSchedule, BLUE);
    needs->setColumnStretch(2, 1);
    filters->addLayout(needs, 48);
    layout->addWidget(request);

    auto* results = card();
    auto* resultLayout = new QVBoxLayout(results);
    resultLayout->setContentsMargins(16, 8, 16, 10);
    resultLayout->setSpacing(10);
    auto* resultTitle = new QHBoxLayout;
    resultTitle->setSpacing(14);
    resultTitle->addWidget(label("Kết quả tìm kiếm", 16, true));
    matchCandidatesSummary = label("", 13, false, TEXT_SUBTLE);
    matchCandidatesSummary->setWordWrap(true);
    resultTitle->addWidget(matchCandidatesSummary, 1);
    matchNextAction = button("Sửa hồ sơ", false, results);
    matchNextAction->setObjectName("matchNextAction");
    matchNextAction->hide();
    resultTitle->addWidget(matchNextAction);
    connect(matchNextAction, &QPushButton::clicked, this, [this] {
        if (!suggestedClassId.empty()) onEditClass(findClass(suggestedClassId));
        else onEditStudent(findStudent(matchStudentCombo->currentData().toString().toStdString()));
    });
    resultLayout->addLayout(resultTitle, 0);

    // Trước khi tìm, giải thích ngay các tiêu chí sẽ xuất hiện ở bảng điểm.
    auto* guide = new QWidget(results);
    guide->setObjectName("matchGuide");
    auto* guideLayout = new QVBoxLayout(guide);
    guideLayout->setContentsMargins(10, 28, 10, 28);
    guideLayout->setSpacing(12);
    guideLayout->addStretch();
    guideLayout->addWidget(lineIcon("graduation-cap", QColor(BLUE), 34), 0, Qt::AlignCenter);
    guideLayout->addWidget(label("Cách xếp hạng gia sư", 18, true), 0, Qt::AlignCenter);
    auto* explanation = label("Chỉ xét gia sư chưa khóa, dạy đúng khối và môn, có giờ rảnh chung và đáp ứng ngân sách.",
                              13, false, TEXT_SUBTLE);
    explanation->setAlignment(Qt::AlignCenter);
    explanation->setWordWrap(true);
    guideLayout->addWidget(explanation);
    guideLayout->addSpacing(4);
    auto* weights = new QHBoxLayout;
    weights->setSpacing(12);
    weights->addStretch();
    auto addWeight = [&](QString title, int points, QString color, QString bg) {
        auto* box = new QFrame;
        box->setObjectName("weight");
        box->setStyleSheet(QString("QFrame#weight { background:%1; border-radius:10px; }").arg(bg));
        auto* item = new QVBoxLayout(box);
        item->setContentsMargins(12, 10, 12, 10);
        item->setSpacing(3);
        item->addWidget(label(QString("%1 điểm").arg(points), 17, true, color), 0, Qt::AlignCenter);
        item->addWidget(label(title, 12, true, TEXT_SUBTLE), 0, Qt::AlignCenter);
        box->setMinimumWidth(126);
        box->setMaximumWidth(165);
        weights->addWidget(box, 2);
    };
    addWeight("Học phí", 45, BLUE, "#EDF3FF");
    addWeight("Kinh nghiệm", 25, "#087C75", "#E7F8F5");
    addWeight("Lịch học", 20, "#7956CB", "#F3EFFF");
    addWeight("Khu vực", 10, "#A65B0D", "#FFF5E6");
    weights->addStretch();
    guideLayout->addLayout(weights);
    guideLayout->addWidget(label("Mỗi học sinh đang dạy làm giảm 1 điểm xếp hạng.", 12, false, TEXT_SUBTLE),
                           0, Qt::AlignCenter);
    guideLayout->addStretch();
    resultLayout->addWidget(guide, 1);

    matchCandidatesTable = new QTableWidget(0, 7, results);
    matchCandidatesTable->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    matchCandidatesTable->setObjectName("matchCandidatesTable");
    matchCandidatesTable->setHorizontalHeaderLabels({
        "Hạng", "Gia sư", "Điểm / 100", "Giờ rảnh chung", "Học phí/giờ", "Kinh nghiệm", "Khu vực dạy"
    });
    styleTable(matchCandidatesTable);
    matchCandidatesTable->setWordWrap(true);
    matchCandidatesTable->verticalHeader()->setMinimumSectionSize(52);
    matchCandidatesTable->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    auto* columns = matchCandidatesTable->horizontalHeader();
    columns->setStretchLastSection(false);
    columns->setMinimumSectionSize(52);
    columns->setSectionResizeMode(QHeaderView::ResizeToContents);
    for (int column : {1, 3, 6}) columns->setSectionResizeMode(column, QHeaderView::Stretch);
    for (int column : {0, 2, 4, 5})
        matchCandidatesTable->horizontalHeaderItem(column)->setTextAlignment(Qt::AlignCenter);
    matchCandidatesTable->hide();
    connect(matchCandidatesTable, &QTableWidget::currentCellChanged, this,
            [this](int row, int, int, int) { selectMatchingCandidate(row); });
    resultLayout->addWidget(matchCandidatesTable, 1);
    layout->addWidget(results, 1);

    // Thông tin và thao tác tạo lớp luôn đi cùng gia sư đang chọn.
    matchDetails = card();
    auto* details = new QVBoxLayout(matchDetails);
    details->setContentsMargins(16, 12, 16, 12);
    details->setSpacing(6);
    auto* identity = new QHBoxLayout;
    identity->setSpacing(10);
    candidateRankBadge = label("", 12, true);
    candidateRankBadge->setStyleSheet("background:#DDF6EE; color:#087766; font-size:12px;"
                                      "font-weight:700; border-radius:7px; padding:5px 9px;");
    candidateName = label("", 17, true);
    candidateName->setTextFormat(Qt::PlainText);
    candidateName->setWordWrap(true);
    candidateId = label("", 12, true, TEXT_SUBTLE);
    identity->addWidget(candidateRankBadge);
    identity->addWidget(candidateName);
    identity->addWidget(candidateId);
    identity->addStretch();
    btnAcceptCandidate = blueButton("Chọn gia sư và tạo lớp", matchDetails);
    btnAcceptCandidate->setObjectName("acceptCandidate");
    setLucide(btnAcceptCandidate, "handshake", Qt::white, 18);
    connect(btnAcceptCandidate, &QPushButton::clicked, this, &MainWindow::acceptCandidateMatch);
    btnAcceptCandidate->setEnabled(false);
    identity->addWidget(btnAcceptCandidate);
    details->addLayout(identity);

    auto* scores = new QHBoxLayout;
    scores->setSpacing(16);
    candidateDonutContainer = new QWidget(matchDetails);
    auto* chart = new QVBoxLayout(candidateDonutContainer);
    chart->setContentsMargins(0, 0, 0, 0);
    auto* donut = new DonutChartWidget(0, QColor(BLUE), QColor("#E5EDFC"), "", "TRÊN 100", false);
    donut->setFixedSize(106, 106);
    chart->addWidget(donut, 0, Qt::AlignCenter);
    scores->addWidget(candidateDonutContainer);

    auto* profile = new QVBoxLayout;
    profile->setSpacing(4);
    auto profileLine = [&](QLabel*& field, QString color, bool bold) {
        field = label("", 12, bold, color);
        field->setWordWrap(true);
        field->setTextFormat(Qt::PlainText);
        profile->addWidget(field);
    };
    profileLine(candidateDegree, TEXT_MAIN, true);
    auto* experience = new QHBoxLayout;
    candidateExp = label("", 12, false, TEXT_SUBTLE);
    candidateFee = label("", 12, true, BLUE);
    experience->addWidget(candidateExp);
    experience->addWidget(candidateFee);
    experience->addStretch();
    profile->addLayout(experience);
    profileLine(candidateServiceFee, BLUE, true);
    candidateServiceFee->setObjectName("candidateServiceFee");
    profileLine(candidateArea, TEXT_SUBTLE, false);
    profileLine(candidateSchedule, "#087766", true);
    scores->addLayout(profile, 5);

    candidateScoreBreakdownContainer = new QWidget(matchDetails);
    auto* grid = new QGridLayout(candidateScoreBreakdownContainer);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(18);
    grid->setVerticalSpacing(4);
    auto addScore = [&](int row, int col, QString title, QString key, QString color) {
        auto* captions = new QHBoxLayout;
        captions->addWidget(label(title, 12, false, TEXT_MAIN));
        captions->addStretch();
        auto* value = label("", 12, true, color);
        value->setObjectName("score_" + key);
        captions->addWidget(value);
        grid->addLayout(captions, row, col);
        auto* bar = progress(0, color, 6);
        bar->setObjectName("pb_score_" + key);
        grid->addWidget(bar, row + 1, col);
    };
    addScore(0, 0, "Học phí", "price", BLUE);
    addScore(0, 1, "Kinh nghiệm", "exp", "#0D9488");
    addScore(2, 0, "Lịch học", "sched", "#7956CB");
    addScore(2, 1, "Khu vực", "loc", "#B86B13");
    auto* adjustment = label("", 12, false, TEXT_SUBTLE);
    adjustment->setObjectName("scoreAdjustment");
    adjustment->setWordWrap(true);
    grid->addWidget(adjustment, 4, 0, 1, 2);
    scores->addWidget(candidateScoreBreakdownContainer, 6);
    details->addLayout(scores);

    candidateWhyContainer = new QFrame(matchDetails);
    candidateWhyContainer->setObjectName("matchReasons");
    candidateWhyContainer->setStyleSheet("QFrame#matchReasons { background:#F1F6FF; border-radius:8px; }");
    auto* reasons = new QHBoxLayout(candidateWhyContainer);
    reasons->setContentsMargins(12, 7, 12, 7);
    reasons->setSpacing(12);
    for (int i = 1; i <= 3; ++i) {
        auto* reason = label("", 12, false, TEXT_SUBTLE);
        reason->setObjectName(QString("why_%1").arg(i));
        reason->setWordWrap(true);
        reasons->addWidget(reason, i == 3 ? 3 : 2);
    }
    details->addWidget(candidateWhyContainer);
    layout->addWidget(matchDetails);
    matchDetails->hide();

    scroll->setWidget(content);
    content->setAutoFillBackground(false);
    root->addWidget(scroll, 1);
    return page;
}

void MainWindow::openMatchingFor(Student* student, Vector<string> subjects) {
    if (!student) return;
    int index = matchStudentCombo->findData(toQ(student->getPersonID()));
    if (index < 0) {
        UiFeedback::notify(this, "Học sinh không còn môn cần ghép gia sư.");
        return;
    }
    switchPage(3);
    if (index == matchStudentCombo->currentIndex()) updateMatchingStudentReqs(index);
    else matchStudentCombo->setCurrentIndex(index);
    if (subjects.empty()) return;
    for (int i = 0; i < matchSubjectList->count(); ++i) {
        auto* item = matchSubjectList->item(i);
        auto name = item->data(Qt::UserRole).toString().toStdString();
        item->setCheckState(SubjectUtils::contains(subjects, name) ? Qt::Checked : Qt::Unchecked);
    }
    if (selectedMatchSubjects().size() != subjects.size())
        UiFeedback::notify(this, "Chỉ có thể ghép các môn đã đăng ký và chưa có lớp.");
}

void MainWindow::updateMatchingStudentReqs(int studentIndex) {
    clearMatchingCandidates();
    findTutorButton->setEnabled(false);
    Student* s = findStudent(matchStudentCombo->itemData(studentIndex).toString().toStdString());
    if (!s) {
        matchCandidatesSummary->setText("Chưa có học sinh cần ghép. Thêm học sinh hoặc chọn thêm môn trong hồ sơ.");
        if (matchSubjectList) matchSubjectList->clear();
        if (matchReqSubject) matchReqSubject->setAccessibleDescription({});
        for (auto* value : {matchReqSubject, matchReqGrade, matchReqArea, matchReqBudget, matchReqSchedule}) {
            if (value) value->setText("—");
        }
        return;
    }
    ClassService service(students, tutors, classes);
    if (matchSubjectList) {
        matchSubjectList->blockSignals(true);
        matchSubjectList->clear();
        // Chỉ đề xuất môn chưa có lớp hiệu lực. Học sinh vẫn giữ nguyên các môn đã đăng ký.
        auto remaining = service.unmatchedSubjects(*s);
        for (auto& name : remaining) {
            auto* item = new QListWidgetItem(toQ(name), matchSubjectList);
            item->setData(Qt::UserRole, toQ(name));
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(Qt::Unchecked);
        }
        if (matchSubjectList->count() == 0) {
            QString message = s->getNeedSubjects().empty()
                ? QString::fromUtf8("Học sinh chưa đăng ký môn học")
                : QString::fromUtf8("Tất cả môn đã có lớp hiệu lực");
            auto* item = new QListWidgetItem(message, matchSubjectList);
            item->setFlags(Qt::NoItemFlags);
        }
        matchSubjectList->setEnabled(matchSubjectList->count() > 0 &&
                                     matchSubjectList->item(0)->flags().testFlag(Qt::ItemIsEnabled));
        matchSubjectList->setFixedHeight(10 + 30 * min(3, matchSubjectList->count()));
        matchSubjectList->blockSignals(false);
    }
    matchReqSubject->setText(matchSubjectList->isEnabled() ? QString("0/%1").arg(matchSubjectList->count()) : "");
    matchReqSubject->setAccessibleDescription({});
    if (matchSubjectList->isEnabled() && matchSubjectList->count() == 1)
        matchSubjectList->item(0)->setCheckState(Qt::Checked);
    if (matchReqGrade) matchReqGrade->setText("Khối " + toQ(s->getGrade()));
    if (matchReqArea) {
        matchReqArea->setText(s->getArea().empty() ? QString("Chưa chọn") : toQ(s->getArea()));
    }
    if (matchReqBudget) {
        matchReqBudget->setText(hourlyLabel(s->getBudgetPerHour(), true));
    }
    if (matchReqSchedule) {
        auto freeSlots = service.studentFreeSlots(*s);
        const auto freeSchedule = joinStrings(freeSlots).toStdString();
        matchReqSchedule->setText(freeSchedule.empty()
            ? QString("Không còn khung trống") : scheduleSummary(freeSchedule));
        matchReqSchedule->setAccessibleDescription(freeSchedule.empty()
            ? QString("Tất cả khung rảnh đã được dùng cho các lớp đang học.")
            : "Đã trừ lịch các lớp đang học · " + scheduleSummary(freeSchedule));
    }
}

Vector<string> MainWindow::selectedMatchSubjects() {
    Vector<string> subjects;
    if (!matchSubjectList) return subjects;
    for (int i = 0; i < matchSubjectList->count(); ++i) {
        auto* item = matchSubjectList->item(i);
        if (item->checkState() == Qt::Checked)
            subjects.push_back(item->data(Qt::UserRole).toString().toStdString());
    }
    return subjects;
}

void MainWindow::clearMatchingCandidates() {
    suggestedClassId.clear();
    matchNextAction->hide();
    currentMatchedStudent = nullptr;
    currentMatchedTutor = nullptr;
    currentMatchedSubjects.clear();
    matchCandidateResults.clear();
    btnAcceptCandidate->setEnabled(false);
    matchDetails->hide();
    matchCandidatesTable->blockSignals(true);
    matchCandidatesTable->setRowCount(0);
    matchCandidatesTable->hide();
    auto* guide = matchCandidatesTable->parentWidget()->findChild<QWidget*>("matchGuide");
    if (guide) guide->show();
    matchCandidatesTable->blockSignals(false);
    matchCandidatesSummary->setText("Chọn môn học rồi bấm Tìm gia sư phù hợp để xem danh sách.");
}

void MainWindow::selectMatchingCandidate(int row) {
    currentMatchedTutor = nullptr;
    btnAcceptCandidate->setEnabled(false);
    if (!currentMatchedStudent || row < 0 || static_cast<size_t>(row) >= matchCandidateResults.size()) {
        matchDetails->hide();
        return;
    }
    MatchResult& candidate = matchCandidateResults[row];
    currentMatchedTutor = candidate.tutor;
    btnAcceptCandidate->setEnabled(true);
    matchDetails->show();
    candidateRankBadge->setText(QString("Hạng %1").arg(row + 1));
    if (candidateName) candidateName->setText(QString::fromStdString(currentMatchedTutor->getFullName()));
    if (candidateName) candidateName->setAccessibleDescription(
        QString::fromUtf8("Số điện thoại: %1")
            .arg(QString::fromStdString(currentMatchedTutor->getPhone())));
    if (candidateId) candidateId->setText(QString::fromStdString(currentMatchedTutor->getPersonID()));
    if (candidateDegree) candidateDegree->setText(
        QString::fromStdString(currentMatchedTutor->getDegrees()) + QString::fromUtf8("  ·  Khối ") + gradeText(*currentMatchedTutor));

    int percent = min(100, max(0, static_cast<int>(candidate.totalScore + 0.5)));
    if (candidateDonutContainer) {
        if (auto* donut = candidateDonutContainer->findChild<DonutChartWidget*>())
            donut->setPercent(percent, QLocale(QLocale::Vietnamese).toString(candidate.totalScore, 'f', 1));
    }
    if (candidateExp) candidateExp->setText(
        QString::number(currentMatchedTutor->getYearsOfExperience()) + QString::fromUtf8(" năm kinh nghiệm"));
    if (candidateArea) {
        QString areas = areaNames(currentMatchedTutor->getTeachingAreas()).join(", ");
        candidateArea->setText("Khu vực dạy · " + (areas.isEmpty() ? QString("Chưa chọn") : areas));
    }
    const auto rate = currentMatchedTutor->getRatePerHour();
    candidateFee->setText(hourlyLabel(rate));
    candidateServiceFee->setText("Phí dịch vụ " + classServiceFeeLabel(rate));
    if (candidateSchedule) {
        candidateSchedule->setText("Giờ chung · " + (candidate.freeSchedule.empty()
            ? QString("Không có") : scheduleSummary(candidate.freeSchedule)));
        candidateSchedule->setAccessibleDescription("Gia sư còn rảnh " +
            freeScheduleSummary(ClassService(students, tutors, classes)
                                    .tutorFreeSlots(*currentMatchedTutor)));
    }

    if (candidateScoreBreakdownContainer) {
        auto* adjustment = candidateScoreBreakdownContainer->findChild<QLabel*>("scoreAdjustment");
        if (adjustment) {
            auto points = QLocale(QLocale::Vietnamese).toString(candidate.adjustment, 'f', 0);
            if (candidate.adjustment > 0) points.prepend("+");
            adjustment->setText(QString("Đang dạy %1 học sinh  ·  Điều chỉnh %2 điểm")
                                    .arg(currentMatchedTutor->getCurrentStudents()).arg(points));
        }
        double scores[] = {candidate.experienceScore, candidate.locationScore,
                                 candidate.priceScore, candidate.scheduleScore};
        constexpr int maxScores[] = {25, 10, 45, 20};
        QString keys[] = {"exp", "loc", "price", "sched"};
        for (int i = 0; i < 4; ++i) {
            if (auto* text = candidateScoreBreakdownContainer->findChild<QLabel*>(
                    QString("score_%1").arg(keys[i])))
                text->setText(QLocale(QLocale::Vietnamese).toString(scores[i], 'f', 1) + "/" + QString::number(maxScores[i]));
            if (auto* bar = candidateScoreBreakdownContainer->findChild<QProgressBar*>(
                    QString("pb_score_%1").arg(keys[i])))
                bar->setValue(min(100, max(0, static_cast<int>(
                    scores[i] * 100 / maxScores[i] + 0.5))));
        }
    }
    if (candidateWhyContainer) {
        for (int i = 0; i < 3; ++i) {
            if (auto* reason = candidateWhyContainer->findChild<QLabel*>(
                    QString("why_%1").arg(i + 1)))
                reason->setText(static_cast<size_t>(i) < candidate.reasons.size()
                    ? QString::fromUtf8("✓  ") + QString::fromStdString(candidate.reasons[static_cast<size_t>(i)])
                    : QString());
        }
    }
}

void MainWindow::runSmartMatching() {
    clearMatchingCandidates();
    Student* student = findStudent(matchStudentCombo->currentData().toString().toStdString());
    auto subjects = selectedMatchSubjects();
    if (!student || subjects.empty()) return;
    if (!SubjectUtils::allFitGrade(subjects, student->getGrade())) {
        matchNextAction->setText("Sửa hồ sơ");
        matchNextAction->show();
        matchCandidatesSummary->setText("Hãy cập nhật môn đăng ký phù hợp với khối hiện tại của học sinh.");
        return;
    }

    ClassService service(students, tutors, classes);
    service.synchronize();
    matchCandidateResults = MatchingService::analyzeForSubjects(
        *student, tutors, subjects, &service).eligibleCandidates;
    if (matchCandidateResults.empty()) {
        for (auto* lesson : classes) {
            if (lesson->getStudentID() != student->getPersonID() || !ClassService::isAssigned(*lesson)) continue;
            auto* tutor = findTutor(lesson->getTutorID());
            if (!lesson->hasPreviousGrade() && tutor && tutor->getIsAvailable() &&
                tutor->teachesGrade(student->getGrade()) &&
                SubjectUtils::containsAll(tutor->getSubjects(), subjects)) {
                TutoringClass expanded = *lesson;
                expanded.setSubject(lesson->getGrade() + " - " + classSubjects(*lesson).toStdString() +
                                    ", " + joinStrings(subjects).toStdString());
                string reason;
                if (!service.validateExisting(expanded, reason)) continue;
                suggestedClassId = lesson->getClassID();
                matchNextAction->setText("Sửa lớp " + toQ(suggestedClassId));
                matchNextAction->show();
                matchCandidatesSummary->setText("Gia sư đang dạy có thể nhận thêm môn. Mở lớp và chọn môn cần bổ sung.");
                return;
            }
        }
        if (service.studentFreeSlots(*student).empty()) {
            matchCandidatesSummary->setText("Học sinh hết giờ rảnh. Hãy bổ sung khung giờ ít nhất 60 phút trong hồ sơ.");
            matchNextAction->setText("Sửa hồ sơ");
            matchNextAction->show();
            return;
        }
        matchCandidatesSummary->setText(subjects.size() > 1
            ? "Chưa có gia sư phù hợp với tất cả môn đã chọn. Hãy thử tìm từng môn."
            : "Chưa có gia sư phù hợp. Hãy kiểm tra khối, ngân sách và giờ rảnh của hai bên.");
        return;
    }
    currentMatchedStudent = student;
    currentMatchedSubjects = subjects;
    int count = static_cast<int>(matchCandidateResults.size());
    matchCandidatesSummary->setText(
        QString("%1 gia sư dạy %2. Chọn một dòng để xem điểm và tạo lớp.")
            .arg(count).arg(joinStrings(subjects)));

    matchCandidatesTable->blockSignals(true);
    matchCandidatesTable->setRowCount(count);
    for (int row = 0; row < count; ++row) {
        auto& result = matchCandidateResults[row];
        Tutor* tutor = result.tutor;
        QStringList cells = {
            QString("#%1").arg(row + 1),
            toQ(tutor->getFullName()) + " (" + toQ(tutor->getPersonID()) + ")",
            QLocale(QLocale::Vietnamese).toString(result.totalScore, 'f', 1),
            scheduleSummary(result.freeSchedule),
            QLocale(QLocale::Vietnamese).toString(toQ(tutor->getRatePerHour()).toLongLong()) + " đ",
            QString("%1 năm").arg(tutor->getYearsOfExperience()),
            areaNames(tutor->getTeachingAreas()).join(", ")
        };
        for (int col = 0; col < cells.size(); ++col) {
            auto* item = new QTableWidgetItem(cells[col]);
            if (col != 1 && col != 3 && col != 6) item->setTextAlignment(Qt::AlignCenter);
            if (col == 1 || col == 2) {
                auto font = matchCandidatesTable->font();
                font.setBold(true);
                item->setFont(font);
                item->setForeground(QColor(col == 1 ? TEXT_MAIN : BLUE));
            }
            matchCandidatesTable->setItem(row, col, item);
        }
    }
    auto* guide = matchCandidatesTable->parentWidget()->findChild<QWidget*>("matchGuide");
    if (guide) guide->hide();
    int headerHeight = matchCandidatesTable->horizontalHeader()->height();
    matchCandidatesTable->setMinimumHeight(headerHeight + 2 + 52 * min(count, 3));
    matchCandidatesTable->show();
    matchCandidatesTable->setCurrentCell(0, 1);
    matchCandidatesTable->selectRow(0);
    matchCandidatesTable->blockSignals(false);
    selectMatchingCandidate(0);
}

void MainWindow::acceptCandidateMatch() {
    if (!currentMatchedStudent || !currentMatchedTutor || currentMatchedSubjects.empty()) return;
    ClassService service(students, tutors, classes);
    service.synchronize();
    Vector<Tutor*> selected{currentMatchedTutor};
    auto checked = MatchingService::analyzeForSubjects(
        *currentMatchedStudent, selected, currentMatchedSubjects, &service);
    auto available = service.availableSlots(*currentMatchedStudent, *currentMatchedTutor);
    if (checked.eligibleCandidates.empty() || available.empty()) {
        clearMatchingCandidates();
        matchCandidatesSummary->setText("Thông tin lớp đã thay đổi. Hãy tìm lại gia sư.");
        return;
    }

    const auto now = QDateTime::currentDateTime();
    string today = now.date().toString("dd/MM/yyyy").toStdString();
    TutoringClassData draft;
    draft.classID = service.nextClassId();
    if (draft.classID.empty() || !FileManager::storageError().empty()) {
        QMessageBox::warning(this, "Không thể tạo lớp", FileManager::storageError().empty()
            ? "Không đọc được sổ hợp đồng để kiểm tra mã lớp đã sử dụng." : toQ(FileManager::storageError()));
        return;
    }
    draft.studentID = currentMatchedStudent->getPersonID();
    draft.tutorID = currentMatchedTutor->getPersonID();
    draft.subject = currentMatchedStudent->getGrade() + " - " + joinStrings(currentMatchedSubjects).toStdString();
    QDate first;
    for (auto& window : available) {
        auto lesson = ScheduleEditor::suggestLesson(window, now);
        auto day = ScheduleEditor::firstLesson(toQ(lesson), now.date(), now);
        if (day.isValid() && (!first.isValid() || day < first)) {
            first = day;
            draft.schedule = lesson;
        }
    }
    if (!first.isValid()) {
        QMessageBox::warning(this, "Chưa thể tạo lớp", "Cần một khoảng trống chung ít nhất 60 phút.");
        return;
    }
    draft.startDate = first.toString("dd/MM/yyyy").toStdString();
    draft.status = TutoringClass::OPEN;
    draft.ratePerHour = currentMatchedTutor->getRatePerHour();
    draft.createdAt = today;
    draft.updatedAt = today;

    TutoringClass candidate(draft);
    if (!editClassDetails(candidate, available, true)) {
        return;
    }
    refreshAll();
    focusNewRecord(4, classTable, toQ(draft.classID));
    UiFeedback::notify(this, QString("Đã tạo lớp %1 và hợp đồng %2. Phí dịch vụ %3.")
                                 .arg(toQ(draft.classID), toQ(ContractService::classContractId(draft.classID)),
                                      classServiceFeeLabel(draft.ratePerHour)));
}

QWidget* MainWindow::createClassPage() {
    auto* page = new QWidget;
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(header(page, adminName));

    auto* scroll = new QScrollArea(page);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->viewport()->setAutoFillBackground(false);
    scroll->setStyleSheet(QString("QScrollArea { background:%1; border:none; }").arg(BG));

    auto* content = new QWidget;
    content->setObjectName("pageContent");
    content->setStyleSheet(QString("QWidget#pageContent { background:%1; }").arg(BG));
    auto* l = new QVBoxLayout(content);
    l->setContentsMargins(24, 10, 24, 14);
    l->setSpacing(12);

    auto* topCard = new QFrame(content);
    applyBanner(topCard, "#5CC4A0", "#0891B2");
    auto* topLayout = new QHBoxLayout(topCard);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(12);
    topLayout->addWidget(pageIcon("book-open"));
    topLayout->addWidget(label("Quản lý lớp học", 24, true, TEXT_MAIN), 1);
    auto* searchTutors = button("Tìm gia sư", false, topCard);
    setLucide(searchTutors, "search", QColor("#FFFFFF"));
    connect(searchTutors, &QPushButton::clicked, this, [this] { switchPage(3); });
    styleBannerButton(searchTutors);
    topLayout->addWidget(searchTutors);
    l->addWidget(topCard);

    auto* summary = new QHBoxLayout;
    summary->setSpacing(14);
    summary->addWidget(infoTileWithLabel(QString::fromUtf8("Tổng lớp"), classSumTotal, "0", BLUE), 1);
    summary->addWidget(infoTileWithLabel(CLASS_OPEN, classSumActive, "0", GREEN), 1);
    summary->addWidget(infoTileWithLabel(CLASS_LOCKED, classSumLocked, "0", RED), 1);
    l->addLayout(summary);

    classIdCombo = new QComboBox;
    classStudentEdit = searchField(QString::fromUtf8("Tên hoặc mã"));
    classTutorEdit = searchField(QString::fromUtf8("Tên hoặc mã"));
    classStudentEdit->setObjectName("classStudentFilter");
    classTutorEdit->setObjectName("classTutorFilter");
    classIdCombo->setObjectName("classIdFilter");
    classSubjectEdit = searchField(QString::fromUtf8("Môn học"));
    classScheduleEdit = searchField(QString::fromUtf8("Lịch học"));
    l->addWidget(createSearchPanel({
        {"Mã lớp", classIdCombo}, {QString::fromUtf8("Học sinh"), classStudentEdit},
        {QString::fromUtf8("Gia sư"), classTutorEdit},
        {QString::fromUtf8("Môn học"), classSubjectEdit},
        {QString::fromUtf8("Lịch học"), classScheduleEdit}
    }, [this]() { populateClassTable(); jumpToRow(classTable, 0); }, [this]() { resetClassFilters(); }));

    {
        auto* tabRow = new QHBoxLayout;
        tabRow->setSpacing(10);
        classStatusCombo = new QComboBox(content);
        classStatusCombo->hide();
        classStatusCombo->addItems(CLASS_FILTERS);
        classTabs = statusTabs(tabRow, classStatusCombo, CLASS_FILTERS);
        connect(classStatusCombo, &QComboBox::currentIndexChanged, this, [this]() {
            populateClassTable();
            jumpToRow(classTable, 0);
            classTable->scrollToTop();
        });
        tabRow->addStretch();
        l->addLayout(tabRow);
    }

    auto* tableCard = card();
    auto* tl = new QVBoxLayout(tableCard);
    tl->setContentsMargins(13, 12, 13, 10);

    classTable = new AdaptiveTable(9, tableCard, {{6, 960}});
    classTable->setObjectName("classTable");
    classTable->setHorizontalHeaderLabels({
        QString::fromUtf8("MÃ LỚP"),
        QString::fromUtf8("HỌC SINH"),
        QString::fromUtf8("GIA SƯ"),
        QString::fromUtf8("KHỐI"),
        QString::fromUtf8("MÔN HỌC"),
        QString::fromUtf8("LỊCH HỌC"),
        QString::fromUtf8("HỌC PHÍ"),
        QString::fromUtf8("TRẠNG THÁI"),
        QString::fromUtf8("THAO TÁC")
    });
    styleTable(classTable, "#5CC4A0");
    classTable->setMinimumHeight(244);

    tl->addWidget(classTable);
    tl->addWidget(pager(classTable, QString::fromUtf8("lớp học"), tableCard));
    l->addWidget(tableCard, 1);

    l->addStretch();
    scroll->setWidget(content);
    content->setAutoFillBackground(false);
    root->addWidget(scroll, 1);
    return page;
}

void MainWindow::populateClassTable() {
    if (!classTable) return;
    const auto ordered = classesByDescendingId(classes, lockedClasses);
    QStringList ids;
    for (auto* item : ordered) ids << toQ(item->getClassID());
    syncIdFilter(classIdCombo, ids);
    QString idFilter = classIdCombo ? classIdCombo->currentData().toString() : QString();
    QString studentFilter = classStudentEdit ? classStudentEdit->text().trimmed() : QString();
    QString tutorFilter = classTutorEdit ? classTutorEdit->text().trimmed() : QString();
    QString subjFilter = classSubjectEdit ? classSubjectEdit->text().trimmed() : QString();
    QString scheduleFilter = classScheduleEdit ? classScheduleEdit->text().trimmed() : QString();
    const QString statusFilter = classStatusCombo->currentText();

    Vector<TutoringClass*> filtered;
    for (auto* c : ordered) {
        if (!idFilter.isEmpty() && toQ(c->getClassID()) != idFilter) continue;
        const bool locked = lockedClasses.count(c->getClassID()) != 0;
        if (statusFilter == CLASS_OPEN && locked) continue;
        if (statusFilter == CLASS_LOCKED && !locked) continue;
        auto [student, tutor] = classProfilesForDisplay(*c);
        QString studentInfo = toQ(c->getStudentID()) + " " + (student ? toQ(student->getFullName()) : QString());
        QString tutorInfo = toQ(c->getTutorID()) + " " + (tutor ? toQ(tutor->getFullName()) : QString());
        if (!studentFilter.isEmpty() && !matchesSearch(studentInfo, studentFilter)) continue;
        if (!tutorFilter.isEmpty() && !matchesSearch(tutorInfo, tutorFilter)) continue;
        if (!subjFilter.isEmpty() && !matchesSearch(classSubjects(*c), subjFilter)) continue;
        if (!scheduleFilter.isEmpty() && !matchesSearch(toQ(c->getSchedule()), scheduleFilter) &&
            !matchesSearch(scheduleSummary(c->getSchedule()), scheduleFilter)) continue;
        filtered.push_back(c);
    }

    classTable->setRowCount(0);
    classTable->setRowCount(static_cast<int>(filtered.size()));
    for (size_t i = 0; i < filtered.size(); ++i)
        setClassRow(classTable, static_cast<int>(i), *filtered[i]);
    fitClassColumns(classTable);
}

void MainWindow::setClassRow(QTableWidget* table, int row, TutoringClass& item) {
    auto [student, tutor] = classProfilesForDisplay(item);
    auto textCell = [table, row](int column, QString text, bool bold, QString color) {
        auto* value = label(text, 12, bold, color);
        value->setTextFormat(Qt::PlainText);
        value->setWordWrap(true);
        if (column == 3) value->setAlignment(Qt::AlignCenter);
        value->setContentsMargins(3, 0, 4, 0);
        table->setCellWidget(row, column, value);
    };
    const auto issue = classIssues.find(item.getClassID());
    textCell(0, toQ(item.getClassID()), true, BLUE);
    if (issue != classIssues.end()) table->cellWidget(row, 0)->setAccessibleDescription(toQ(issue->second));
    textCell(1, toQ(student ? student->getFullName() : item.getStudentID()), true, TEXT_MAIN);
    textCell(2, toQ(tutor ? tutor->getFullName() : item.getTutorID()), false, TEXT_SUBTLE);
    const bool locked = lockedClasses.count(item.getClassID()) != 0;
    if (locked && student && classGrade(item) != toQ(student->getGrade())) {
        textCell(3, classGrade(item) + " → " + toQ(student->getGrade()), true, BLUE);
    } else if (!locked && item.hasPreviousGrade()) {
        textCell(3, classGrade(item) + " (cũ)", true, PEACH_TEXT);
    } else {
        textCell(3, classGrade(item), true, TEXT_MAIN);
    }
    textCell(4, classSubjects(item), false, TEXT_MAIN);
    if (table == classTable) {
        // Cho phép xuống dòng giữa hai mốc giờ nếu cột lịch hẹp.
        const QString hours = scheduleSummary(item.getSchedule());
        textCell(5, QString(hours).replace("-", "-\u200B"), false, TEXT_MUTED);
        auto* timeCell = table->cellWidget(row, 5);
        timeCell->setContentsMargins(0, 0, 0, 0);
        timeCell->setAccessibleName(hours);
        textCell(6, hourlyLabel(item.getRatePerHour()), true, BLUE);
    }
    int actions = table->columnCount() - 1;
    table->setCellWidget(row, actions - 1, classBadge(locked));
    table->setCellWidget(row, actions, classRowActions(item, locked));
}

QWidget* MainWindow::classRowActions(TutoringClass& item, bool locked) {
    auto* actions = new QWidget;
    auto* row = new QHBoxLayout(actions);
    row->setContentsMargins(4, 2, 4, 2);
    row->setSpacing(4);
    auto add = [actions, row](QString name, QString icon, QString description,
                              QString color, QString background, QString hover) {
        auto* button = new QPushButton(actions);
        button->setObjectName(name);
        button->setFixedSize(32, 32);
        button->setStyleSheet(QString("QPushButton { background:%1; border:none; border-radius:16px; } "
                                      "QPushButton:hover { background:%2; }").arg(background, hover));
        setLucide(button, icon, QColor(color), 18);
        UiFeedback::describeAction(button, description);
        row->addWidget(button);
        return button;
    };

    // Tra theo mã khi bấm vì danh sách được nạp lại sau mỗi lần khóa hoặc mở khóa.
    auto id = item.getClassID();
    auto* edit = add("classEdit", locked ? "eye" : "pencil", locked ? "Xem chi tiết" : "Chỉnh sửa",
                     BLUE, "#F3F6FF", "#E6EEFF");
    connect(edit, &QPushButton::clicked, this, [this, id] { onEditClass(findClass(id)); });

    auto* contract = add("classContract", "file-text", "Xem hợp đồng lớp",
                         "#008674", "#DDF8F1", "#B7F0E1");
    connect(contract, &QPushButton::clicked, this, [this, id] {
        if (!contractPage || !findClass(id)) return;
        switchPage(5);
        contractPage->openForClass(id);
    });
    auto* lock = profileLockButton(actions, locked, "toggleClassLock", " lớp " + toQ(id));
    if (locked && (!findStudent(item.getStudentID()) || !findTutor(item.getTutorID()))) {
        lock->setEnabled(false);
        lock->setAccessibleDescription("Khôi phục hồ sơ học sinh và gia sư trước khi mở khóa lớp.");
    }
    row->addWidget(lock);
    connect(lock, &QPushButton::clicked, this, [this, id] { toggleClassLock(id); });
    row->addStretch();
    return actions;
}

// -------------------------------------------------------------
// 6. THỐNG KÊ HỆ THỐNG
// -------------------------------------------------------------
QWidget* MainWindow::createStatisticsPage() {
    auto* page = new QWidget;
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(header(page, adminName));

    statisticsView = new StatisticsView(page);
    root->addWidget(statisticsView, 1);
    connect(statisticsView, &StatisticsView::refreshRequested, this, &MainWindow::refreshAll);
    return page;
}

// -------------------------------------------------------------
// CẬP NHẬT SỐ LIỆU & BIỂU ĐỒ
// -------------------------------------------------------------
namespace {
void topCounts(QMap<QString, int> m, int limit, QStringList& labels, QVector<double>& values) {
    QVector<pair<QString, int>> items;
    for (auto it = m.constBegin(); it != m.constEnd(); ++it) items.push_back({it.key(), it.value()});
    stable_sort(items.begin(), items.end(),
                     [](auto& a, auto& b) {
                         return a.second > b.second;
                     });
    for (int i = 0; i < items.size() && i < limit; ++i) {
        labels << items[i].first;
        values.push_back(items[i].second);
    }
}
}  // namespace

void MainWindow::refreshDashboardMetrics() {
    int totalS = static_cast<int>(students.size());
    int totalT = static_cast<int>(tutors.size());
    int matched = fullyMatchedStudents;
    int avail = receivingTutors();
    int participating = totalS - lockedStudents;
    int rate = participating > 0 ? qRound(100.0 * matched / participating) : 0;

    matchedBar->setValue(rate);
    availableBar->setValue(totalT ? qRound(100.0 * avail / totalT) : 0);
    if (dashTotalStudentsLabel) dashTotalStudentsLabel->setText(QString::number(totalS));
    if (dashTotalTutorsLabel) dashTotalTutorsLabel->setText(QString::number(totalT));
    if (dashActiveClassesLabel) dashActiveClassesLabel->setText(QString::number(classes.size()));
    if (dashMatchRateLabel) dashMatchRateLabel->setText(QString("%1%").arg(rate));
    if (dashMatchedStudentsLabel) dashMatchedStudentsLabel->setText(QString::number(matched));
    if (dashUnmatchedStudentsLabel) dashUnmatchedStudentsLabel->setText(QString::number(participating - matched - studentsWithoutSchedule));
    dashNoScheduleLabel->setVisible(studentsWithoutSchedule > 0);
    dashNoScheduleLabel->setText(STUDENT_NO_SCHEDULE + "  " + QString::number(studentsWithoutSchedule));
    if (dashAvailTutorsLabel) dashAvailTutorsLabel->setText(QString::number(avail));
    dashLockedTutorsLabel->setText(QString::number(lockedTutors));
    dashLockedStudentsLabel->setVisible(lockedStudents > 0);
    dashLockedStudentsLabel->setText(STUDENT_LOCKED + "  " + QString::number(lockedStudents));
    const int unavailable = totalT - avail - lockedTutors;
    dashUnavailableTutorsLabel->setVisible(unavailable > 0);
    dashUnavailableTutorsLabel->setText(TUTOR_UNAVAILABLE + "  " + QString::number(unavailable));
    if (dashChartTutorSubject) {
        SubjectCounts subjects;
        for (auto* tutor : tutors) subjects.count(tutor->getSubjects(), subjects.tutors);
        QStringList lb;
        QVector<double> vl;
        topCounts(subjects.tutors, 6, lb, vl);
        static const QMap<QString, QString> shortNames = {
            {"giao duc cong dan", "GDCD"}, {"khoa hoc tu nhien", "KHTN"}, {"cong nghe", "CN"}
        };
        for (auto& key : lb) key = shortNames.value(key, subjects.names.value(key));
        static_cast<BarChartWidget*>(dashChartTutorSubject)->setData(lb, vl);
    }
}

void MainWindow::refreshStatisticsMetrics() {
    if (!statisticsView) return;
    statisticsView->refresh(students, tutors, classes, receivingTutors(),
                            static_cast<int>(lockedClasses.size()), contractPage);
}

void MainWindow::refreshTutorSummary() {
    int total = static_cast<int>(tutors.size());
    int avail = receivingTutors();
    long long sum = 0;
    int counted = 0;
    for (size_t i = 0; i < tutors.size(); ++i) {
        bool ok = false;
        long long r = toQ(tutors[i]->getRatePerHour()).trimmed().toLongLong(&ok);
        if (ok && r > 0) { sum += r; ++counted; }
    }
    if (tutorSumTotal) tutorSumTotal->setText(QString::number(total));
    if (tutorSumAvail) tutorSumAvail->setText(QString::number(avail));
    tutorSumLocked->setText(QString::number(lockedTutors));
    const int unavailable = total - avail - lockedTutors;
    unavailableTutorTile->setVisible(unavailable > 0);
    tutorSumUnavailable->setText(QString::number(unavailable));
    if (tutorSumAvgRate) tutorSumAvgRate->setText(counted ? QLocale(QLocale::Vietnamese).toString((sum + counted / 2) / counted) + " đ" : "—");
}

void MainWindow::refreshClassSummary() {
    const int locked = static_cast<int>(lockedClasses.size());
    const int openClassCount = static_cast<int>(classes.size());
    const int total = openClassCount + locked;
    if (classSumTotal) classSumTotal->setText(QString::number(total));
    if (classSumActive) classSumActive->setText(QString::number(openClassCount));
    if (classSumLocked) classSumLocked->setText(QString::number(locked));
    setTabCounts(classTabs, {total, openClassCount, locked});
}

void MainWindow::refreshStudentSummary() {
    int total = static_cast<int>(students.size()), matched = fullyMatchedStudents, counted = 0;
    long long sum = 0;
    for (size_t i = 0; i < students.size(); ++i) {
        bool ok = false;
        long long v = toQ(students[i]->getBudgetPerHour()).trimmed().toLongLong(&ok);
        if (ok && v > 0) { sum += v; ++counted; }
    }
    if (stuSumTotal) stuSumTotal->setText(QString::number(total));
    if (stuSumMatched) stuSumMatched->setText(QString::number(matched));
    if (stuSumUnmatched)
        stuSumUnmatched->setText(QString::number(total - lockedStudents - matched - studentsWithoutSchedule));
    if (stuSumLocked) stuSumLocked->setText(QString::number(lockedStudents));
    if (stuSumNoSchedule) stuSumNoSchedule->setText(QString::number(studentsWithoutSchedule));
    if (stuSumAvgBudget) stuSumAvgBudget->setText(counted ? QLocale(QLocale::Vietnamese).toString((sum + counted / 2) / counted) + " đ" : "—");
}

void MainWindow::refreshOverviewWidgets() {
    int totalS = static_cast<int>(students.size());
    int totalT = static_cast<int>(tutors.size());
    int matched = fullyMatchedStudents;
    int avail = receivingTutors();
    setTabCounts(stuTabs, {totalS, matched,
                           totalS - matched - lockedStudents - studentsWithoutSchedule,
                           lockedStudents, studentsWithoutSchedule});
    const int unavailable = totalT - avail - lockedTutors;
    setTabCounts(tutorTabs, {totalT, avail, lockedTutors, unavailable});
}

void MainWindow::refreshAll() {
    lockedClasses.clear();
    archivedStudents.clear();
    archivedTutors.clear();
    std::set<string> missingStudents, missingTutors;
    for (auto& lesson : FileManager::lockedClasses()) {
        lockedClasses.emplace(lesson.getClassID(), lesson);
        if (!findStudent(lesson.getStudentID())) missingStudents.insert(lesson.getStudentID());
        if (!findTutor(lesson.getTutorID())) missingTutors.insert(lesson.getTutorID());
    }
    if (!missingStudents.empty()) {
        for (auto& student : FileManager::deletedStudents())
            if (missingStudents.count(student.getPersonID()))
                archivedStudents.emplace(student.getPersonID(), student);
    }
    if (!missingTutors.empty()) {
        for (auto& tutor : FileManager::deletedTutors())
            if (missingTutors.count(tutor.getPersonID()))
                archivedTutors.emplace(tutor.getPersonID(), tutor);
    }
    ClassService service(students, tutors, classes);
    service.synchronize();
    fullyMatchedStudents = 0;
    lockedStudents = 0;
    studentsWithoutSchedule = 0;
    classIssues = service.classWarnings();
    studentStates.clear();
    for (auto* student : students) {
        const auto state = service.studentState(*student);
        studentStates.insert(student, state);
        switch (state) {
        case StudentState::Locked: ++lockedStudents; break;
        case StudentState::Matched: ++fullyMatchedStudents; break;
        case StudentState::NoSchedule: ++studentsWithoutSchedule; break;
        case StudentState::NeedsTutor: break;
        }
    }
    tutorRestrictions.clear();
    lockedTutors = 0;
    for (auto* tutor : tutors) {
        if (!tutor->getIsAvailable()) ++lockedTutors;
        auto reason = service.tutorBlockReason(*tutor);
        if (!reason.empty()) tutorRestrictions.insert(toQ(tutor->getPersonID()), toQ(reason));
    }
    populateStudentTable();
    populateTutorTable();
    populateClassTable();
    populateDashboardRecentTable();
    if (contractPage) contractPage->refresh();
    refreshDashboardMetrics();
    refreshStatisticsMetrics();
    refreshTutorSummary();
    refreshClassSummary();
    refreshStudentSummary();
    refreshOverviewWidgets();

    QStringList studentNames, tutorNames, studentSubjects, tutorSubjects, lessonSubjects;
    for (auto* student : students) {
        studentNames << toQ(student->getFullName());
        for (auto& subject : student->getNeedSubjects()) studentSubjects << toQ(subject);
    }
    for (auto* tutor : tutors) {
        tutorNames << toQ(tutor->getFullName());
        for (auto& subject : tutor->getSubjects()) tutorSubjects << toQ(subject);
    }
    for (auto* item : classes) lessonSubjects << classSubjects(*item);
    for (auto& entry : lockedClasses) lessonSubjects << classSubjects(entry.second);
    suggest(studentNameEdit, studentNames);
    suggest(tutorNameEdit, tutorNames);
    suggest(studentSubjectEdit, studentSubjects);
    suggest(tutorSubjectEdit, tutorSubjects);
    for (auto& entry : archivedStudents) studentNames << toQ(entry.second.getFullName());
    for (auto& entry : archivedTutors) tutorNames << toQ(entry.second.getFullName());
    suggest(classStudentEdit, studentNames);
    suggest(classTutorEdit, tutorNames);
    suggest(classSubjectEdit, lessonSubjects);
    suggest(classScheduleEdit, {"T2", "T3", "T4", "T5", "T6", "T7", "CN"});

    if (matchStudentCombo) {
        auto previousId = matchStudentCombo->currentData();
        matchStudentCombo->blockSignals(true);
        matchStudentCombo->clear();
        for (auto* student : students) {
            if (student->getIsLocked() || student->getIsMatched() || student->getNeedSubjects().empty()) continue;
            auto id = toQ(student->getPersonID());
            auto title = id + " - " + toQ(student->getFullName());
            if (studentStates.value(student) == StudentState::NoSchedule) title += " · " + STUDENT_NO_SCHEDULE;
            matchStudentCombo->addItem(title, id);
        }
        matchStudentCombo->setEnabled(matchStudentCombo->count() > 0);
        matchStudentCombo->setPlaceholderText("Chưa có học sinh cần ghép");
        matchStudentCombo->setCurrentIndex(max(0, matchStudentCombo->findData(previousId)));
        matchStudentCombo->blockSignals(false);
        updateMatchingStudentReqs(matchStudentCombo->currentIndex());
    }
}

// -------------------------------------------------------------
// CRUD DIALOGS: HỌC SINH
// -------------------------------------------------------------
#include "ProfileEditor.h"

void MainWindow::onAddStudent() {
    auto id = ProfileEditor::add(this, students,
        [this] { return ClassService(students, tutors, classes).nextStudentId(); },
        [this] { return FileManager::saveAll(students, tutors, classes); },
        [this] { refreshAll(); });
    if (!id.isEmpty()) focusNewRecord(1, studentTable, id);
}

void MainWindow::onEditStudent(Student* s) {
    if (!s) return;
    Student proposed = *s;
    if (!ProfileEditor::edit(this, proposed, true, students, [&](string& error) {
        return ClassService(students, tutors, classes).updateStudent(*s, proposed, error);
    })) return;
    currentMatchedStudent = nullptr;
    currentMatchedTutor = nullptr;
    refreshAll();
    UiFeedback::notify(this, "Đã cập nhật thông tin học sinh!");
}

void MainWindow::onViewStudent(Student* s) {
    if (!s) return;
    const QString status = STUDENT_FILTERS.at(static_cast<int>(studentStates.value(s)));
    const auto state = s->getIsLocked() ? ProfileDetails::Locked
                     : s->getIsMatched() ? ProfileDetails::Ready : ProfileDetails::Waiting;
    ProfileDetails dialog(this, *s, false, status, state);
    dialog.personal("Khu vực học", toQ(s->getArea()));
    if (!s->getNotes().empty()) dialog.personal("Ghi chú", toQ(s->getNotes()));
    dialog.academic("Khối lớp", toQ(s->getGrade()));
    dialog.academic("Học lực", toQ(s->getLearningLevel()));
    dialog.academic("Ngân sách", hourlyLabel(s->getBudgetPerHour(), true), BLUE);
    dialog.academic("Môn đã đăng ký", joinStrings(s->getNeedSubjects()));
    auto remaining = ClassService(students, tutors, classes).unmatchedSubjects(*s);
    if (!remaining.empty()) dialog.academic("Môn cần ghép", joinStrings(remaining), PEACH_TEXT);
    dialog.academic("Giờ rảnh còn lại",
        freeScheduleSummary(ClassService(students, tutors, classes).studentFreeSlots(*s)).replace(" · ", "\n"));
    for (const auto& id : s->getEnrolledClasses()) {
        auto* lesson = findClass(id);
        if (!lesson) continue;
        auto* tutor = findTutor(lesson->getTutorID());
        dialog.addClass(toQ(id), classSubjects(*lesson), toQ(tutor ? tutor->getFullName() : lesson->getTutorID()),
                        scheduleSummary(lesson->getSchedule()).replace(" · ", "\n"));
    }
    dialog.exec();
}

// -------------------------------------------------------------
// CRUD DIALOGS: GIA SƯ
// -------------------------------------------------------------
void MainWindow::onAddTutor() {
    auto id = ProfileEditor::add(this, tutors,
        [this] { return ClassService(students, tutors, classes).nextTutorId(); },
        [this] { return FileManager::saveAll(students, tutors, classes); },
        [this] { refreshAll(); });
    if (!id.isEmpty()) focusNewRecord(2, tutorTable, id);
}

void MainWindow::onEditTutor(Tutor* t) {
    if (!t) return;
    Tutor proposed = *t;
    if (!ProfileEditor::edit(this, proposed, true, tutors, [&](string& error) {
        return ClassService(students, tutors, classes).updateTutor(*t, proposed, error);
    })) return;
    currentMatchedStudent = nullptr;
    currentMatchedTutor = nullptr;
    refreshAll();
    UiFeedback::notify(this, "Đã cập nhật thông tin gia sư!");
}

void MainWindow::onViewTutor(Tutor* t) {
    if (!t) return;
    const auto state = tutorState(*t, tutorRestrictions);
    const auto color = state == Locked ? ProfileDetails::Locked
                     : state == Ready ? ProfileDetails::Ready : ProfileDetails::Waiting;
    ProfileDetails dialog(this, *t, true, tutorStateLabel(state), color);
    dialog.personal("Trình độ / Trường", toQ(t->getDegrees()));
    dialog.personal("Kinh nghiệm", QString("%1 năm").arg(t->getYearsOfExperience()));
    if (!t->getExperienceDetails().empty()) dialog.personal("Chi tiết", toQ(t->getExperienceDetails()));
    if (!t->getAchievements().empty()) dialog.personal("Thành tích", toQ(t->getAchievements()));
    dialog.academic("Khối dạy", gradeText(*t));
    dialog.academic("Môn dạy", joinStrings(t->getSubjects()));
    dialog.academic("Học phí", hourlyLabel(t->getRatePerHour()), BLUE);
    dialog.academic("Khu vực", areaNames(t->getTeachingAreas()).join(", "));
    dialog.academic("Giờ rảnh còn lại",
        freeScheduleSummary(ClassService(students, tutors, classes).tutorFreeSlots(*t)).replace(" · ", "\n"));
    dialog.academic("Số học sinh", QString("%1 / %2").arg(t->getCurrentStudents()).arg(MatchingService::kMaxStudentsPerTutor));
    if (state == Blocked) dialog.academic("Lý do", tutorRestrictions.value(toQ(t->getPersonID())), PEACH_TEXT);
    for (const auto& id : t->getTeachingClasses()) {
        auto* lesson = findClass(id);
        if (!lesson) continue;
        auto* student = findStudent(lesson->getStudentID());
        dialog.addClass(toQ(id), classSubjects(*lesson), toQ(student ? student->getFullName() : lesson->getStudentID()),
                        scheduleSummary(lesson->getSchedule()).replace(" · ", "\n"));
    }
    dialog.exec();
}

// -------------------------------------------------------------
// CRUD DIALOGS: LỚP HỌC
// -------------------------------------------------------------
void MainWindow::onEditClass(TutoringClass* c) {
    if (!c) return;
    auto [student, tutor] = classProfilesForDisplay(*c);
    if (!student || !tutor) {
        QMessageBox::warning(this, "Lớp học", "Không tìm thấy hồ sơ học sinh hoặc gia sư của lớp.");
        return;
    }
    ClassService service(students, tutors, classes);
    Vector<string> free;
    if (!lockedClasses.count(c->getClassID()))
        free = service.availableSlots(*student, *tutor, c->getClassID());
    TutoringClass proposed = *c;
    if (editClassDetails(proposed, free, false)) {
        refreshAll();
        UiFeedback::notify(this, "Đã cập nhật lớp học.");
    }
}

// Chỉ gợi ý các môn học sinh còn thiếu mà chính gia sư của lớp có thể dạy.
static QVector<QCheckBox*> extraSubjectsForClass(QFormLayout* form, Student& student, Tutor& tutor,
                                                 TutoringClass& candidate, ClassService& service) {
    QVector<QCheckBox*> boxes;
    if (candidate.hasPreviousGrade() || student.getIsLocked() || !tutor.getIsAvailable() ||
        !tutor.teachesGrade(candidate.getGrade())) return boxes;
    auto available = tutor.getSubjects();
    for (const auto& name : service.unmatchedSubjects(student)) {
        if (!SubjectUtils::contains(available, name) ||
            !SubjectUtils::fitsGrade(name, TextUtils::toInt(student.getGrade()))) continue;
        auto* box = new QCheckBox(toQ(name));
        box->setObjectName("extraClassSubject");
        box->setCursor(Qt::PointingHandCursor);
        boxes.push_back(box);
    }
    if (!boxes.isEmpty()) {
        auto* choices = new QGridLayout;
        for (int i = 0; i < boxes.size(); ++i) choices->addWidget(boxes[i], i / 3, i % 3);
        form->addRow("Bổ sung môn", choices);
        form->addRow(label("Chọn môn đã thỏa thuận. Lớp giữ nguyên học phí và hợp đồng.", 12, false, TEXT_SUBTLE));
    }
    return boxes;
}

static void applyExtraSubjects(TutoringClass& candidate, const string& originalSubject,
                               const QVector<QCheckBox*>& boxes) {
    candidate.setSubject(originalSubject);
    QStringList additions;
    for (auto* box : boxes) if (box->isChecked()) additions << box->text();
    if (additions.isEmpty()) return;
    candidate.setSubject(candidate.getGrade() + " - " + classSubjects(candidate).toStdString()
                         + ", " + additions.join(", ").toStdString());
}

// Giữ hàng nút trong tầm nhìn khi lịch nhiều buổi hoặc màn hình có chiều cao nhỏ.
static void fitClassDialog(QDialog& dialog, QLayout* body, QHBoxLayout* actions) {
    auto* content = new QWidget;
    content->setLayout(body);
    auto* scroll = new QScrollArea;
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet("QScrollArea{background:transparent;border:none;}");
    scroll->setWidgetResizable(true);
    scroll->setWidget(content);
    content->setAutoFillBackground(false);
    auto* root = new QVBoxLayout(&dialog);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(scroll, 1);
    actions->setContentsMargins(20, 8, 20, 16);
    root->addLayout(actions);
    dialog.ensurePolished();
    const int available = dialog.screen()->availableGeometry().height() - 64;
    const int width = 580;
    int desired = body->hasHeightForWidth() ? body->heightForWidth(width - 16) : body->sizeHint().height();
    dialog.resize(width, min(available, desired + actions->sizeHint().height() + 12));
}

bool MainWindow::editClassDetails(TutoringClass& candidate, Vector<string> freeSlots,
                                  bool creating) {
    auto [student, tutor] = classProfilesForDisplay(candidate);
    if (!student || !tutor) return false;
    const bool locked = lockedClasses.count(candidate.getClassID()) != 0;
    ClassService service(students, tutors, classes);
    const bool canSetStart = creating || (!locked && service.canChangeStartDate(candidate));
    const string originalSubject = candidate.getSubject();
    const QString originalSchedule = toQ(candidate.getSchedule());

    QDialog dialog(this);
    dialog.setWindowTitle(creating ? "Xác nhận ghép gia sư" : (locked ? "Chi tiết lớp học" : "Cập nhật lớp học"));
    dialog.setStyleSheet(dialogStyle());
    dialog.setMinimumWidth(510);
    auto* form = new QFormLayout;
    form->setContentsMargins(22, 20, 22, 8);
    form->setHorizontalSpacing(18);
    form->setVerticalSpacing(12);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->addRow(dialogHeader(dialog.windowTitle() + " · " + toQ(candidate.getClassID()), "book-open"));
    form->addRow("Học sinh", label(toQ(student->getFullName()) + " · " + toQ(student->getPersonID()), 13, true));
    form->addRow("Gia sư", label(toQ(tutor->getFullName()) + " · " + toQ(tutor->getPersonID()), 13, true));
    if (!creating && classGrade(candidate) != toQ(student->getGrade())) {
        form->addRow(locked ? "Khối lúc khóa" : "Khối đang dạy", label(classGrade(candidate), 13, true));
        form->addRow("Khối hiện tại của học sinh", label(toQ(student->getGrade()), 13, true, PEACH_TEXT));
    } else {
        form->addRow("Khối", label(classGrade(candidate), 13, true));
    }
    auto* subject = label(classSubjects(candidate), 13, true);
    subject->setWordWrap(true);
    form->addRow("Môn học", subject);
    QVector<QCheckBox*> extras;
    if (!creating && !locked) extras = extraSubjectsForClass(form, *student, *tutor, candidate, service);
    auto* address = label(toQ(student->getAddress()) + " · " + toQ(student->getArea()), 12, false, TEXT_SUBTLE);
    address->setWordWrap(true);
    address->setTextFormat(Qt::PlainText);
    form->addRow("Nơi học", address);
    form->addRow("Học phí", label(hourlyLabel(candidate.getRatePerHour()), 13, true, BLUE));
    if (creating) {
        auto* fee = label(classServiceFeeLabel(candidate.getRatePerHour()), 13, true, BLUE);
        fee->setObjectName("classServiceFee");
        form->addRow("Phí dịch vụ", fee);
        auto* note = label("Hợp đồng được tạo cùng lớp. Phí dịch vụ cố định bằng tiền dạy 2 giờ.",
                           12, false, TEXT_SUBTLE);
        note->setWordWrap(true);
        form->addRow("Hợp đồng", note);
    }

    auto* date = new QDateEdit(&dialog);
    auto created = QDate::fromString(toQ(candidate.getCreatedAt()), "dd/MM/yyyy");
    auto initial = QDate::fromString(toQ(candidate.getStartDate()), "dd/MM/yyyy");
    date->setMinimumDate(canSetStart ? qMax(created, QDate::currentDate()) : initial);
    date->setMaximumDate(QDate(2100, 12, 31));
    date->setObjectName("classDate");
    date->setCalendarPopup(true);
    date->setDisplayFormat("dd/MM/yyyy");
    date->setLocale(QLocale(QLocale::Vietnamese));
    date->setDate(creating ? QDate::currentDate() : initial);
    date->setEnabled(canSetStart);
    if (!canSetStart && !locked)
        date->setAccessibleDescription("Chỉ đổi ngày khi lớp chưa bắt đầu và chưa từng ghi nhận khoản thu.");
    if (canSetStart) {
        form->addRow("Học từ ngày", date);
    } else {
        date->hide();
        form->addRow("Ngày bắt đầu", label(initial.toString("dd/MM/yyyy"), 13, true));
    }

    auto* status = label(locked ? CLASS_LOCKED : CLASS_OPEN, 13, true, locked ? RED : GREEN);
    status->setObjectName("classStatus");
    form->addRow("Trạng thái", status);

    if (!locked) {
        const auto issue = classIssues.find(candidate.getClassID());
        if (issue != classIssues.end()) {
            auto* warning = label(toQ(issue->second), 13, false, PEACH_TEXT);
            warning->setObjectName("classWarning");
            warning->setWordWrap(true);
            form->addRow("Lưu ý", warning);
        }
        if (!canSetStart && initial > QDate::currentDate()) {
            auto* fixed = label("Lịch mới cần giữ buổi học vào ngày bắt đầu đã chốt.", 12, false, TEXT_SUBTLE);
            fixed->setWordWrap(true);
            form->addRow(fixed);
        }
        auto* hint = label(freeSlots.empty()
            ? QString("Cần ít nhất 60 phút rảnh chung để đổi lịch.")
            : "Giờ rảnh chung · " + ScheduleEditor::summary(joinStrings(freeSlots)), 12, false, GREEN);
        hint->setWordWrap(true);
        form->addRow(hint);
    }
    auto* schedule = new ScheduleEditor(originalSchedule, &dialog);
    schedule->setObjectName("classSchedule");
    schedule->restrictTo(freeSlots);
    if (locked) {
        schedule->setDisabled(true);
        schedule->hide();
        form->addRow("Cập nhật lần cuối", label(toQ(candidate.getUpdatedAt()), 13));
        auto* hours = label(scheduleSummary(candidate.getSchedule()).replace(" · ", "\n"), 13, true);
        hours->setWordWrap(true);
        hours->setTextInteractionFlags(Qt::TextSelectableByMouse);
        form->addRow("Lịch trước khi khóa", hours);
    } else {
        form->addRow("Lịch hằng tuần", schedule);
    }
    auto firstDate = [=] {
        if (!canSetStart || (!creating && date->date() == initial && schedule->text() == originalSchedule))
            return initial;
        return ScheduleEditor::firstLesson(schedule->text(), date->date());
    };
    QDate shownFirst = initial;
    auto* firstHint = canSetStart ? label("", 12, true, TEXT_SUBTLE) : nullptr;
    auto showFirstLesson = [=, &shownFirst] {
        shownFirst = firstDate();
        firstHint->setText(shownFirst.isValid()
            ? "Buổi đầu tiên · " + QLocale(QLocale::Vietnamese).toString(shownFirst, "dddd, dd/MM/yyyy")
            : QString("Chọn lịch học để xác định buổi đầu tiên."));
    };
    if (firstHint) {
        firstHint->setObjectName("firstLessonHint");
        firstHint->setWordWrap(true);
        form->addRow(firstHint);
        connect(date, &QDateEdit::dateChanged, &dialog, showFirstLesson);
        connect(schedule->preview(), &QPlainTextEdit::textChanged, &dialog, showFirstLesson);
        showFirstLesson();
    }

    auto* actions = new QHBoxLayout;
    actions->setSpacing(8);
    auto* cancel = button(locked ? "Đóng" : "Hủy", false);
    actions->addStretch();
    actions->addWidget(cancel);
    connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    if (!locked) {
        auto* save = button(creating ? "Tạo lớp" : "Cập nhật");
        save->setObjectName("saveClass");
        actions->addWidget(save);
        bool allowEmpty = candidate.getSchedule().empty();
        auto updateSave = [=] {
            const bool fixedStart = !canSetStart && initial > QDate::currentDate();
            const bool compatible = !fixedStart || schedule->text() == originalSchedule ||
                ScheduleUtils::includesDate(schedule->text().toStdString(), initial.toString("dd/MM/yyyy").toStdString());
            const bool changed = creating || schedule->text() != originalSchedule || firstDate() != initial ||
                any_of(extras.begin(), extras.end(), [](QCheckBox* box) { return box->isChecked(); });
            save->setEnabled(changed && compatible && (!schedule->text().isEmpty() || (!creating && allowEmpty)));
        };
        for (auto* box : extras) connect(box, &QCheckBox::toggled, &dialog, updateSave);
        connect(date, &QDateEdit::dateChanged, &dialog, updateSave);
        connect(schedule->preview(), &QPlainTextEdit::textChanged, &dialog, updateSave);
        updateSave();
        connect(save, &QPushButton::clicked, &dialog, [&, save, schedule, date] {
            auto first = firstDate();
            if (!first.isValid() || first > date->maximumDate()) {
                QMessageBox::warning(&dialog, "Ngày bắt đầu", "Hãy chọn ngày và lịch học có buổi đầu tiên hợp lệ.");
                return;
            }
            // Giờ học có thể vừa trôi qua trong lúc quản trị viên đọc thông tin lớp.
            if (firstHint && first != shownFirst) {
                showFirstLesson();
                firstHint->setText(firstHint->text() + "\nNgày học đã thay đổi. Kiểm tra lại rồi bấm " +
                                   save->text() + " để xác nhận.");
                return;
            }
            candidate.setSchedule(schedule->text().toStdString());
            candidate.setStartDate(first.toString("dd/MM/yyyy").toStdString());
            candidate.setUpdatedAt(QDate::currentDate().toString("dd/MM/yyyy").toStdString());
            if (!creating) applyExtraSubjects(candidate, originalSubject, extras);
            string error;
            save->setEnabled(false);
            bool saved = creating ? service.create(candidate, error)
                                        : service.update(candidate.getClassID(), candidate, error);
            if (!saved) {
                QMessageBox::warning(&dialog, "Không thể lưu lớp học", toQ(error));
                save->setEnabled(true);
                return;
            }
            dialog.accept();
        });
    }
    fitClassDialog(dialog, form, actions);
    return dialog.exec() == QDialog::Accepted;
}

void MainWindow::toggleClassLock(string id) {
    const bool unlocking = lockedClasses.count(id) != 0;
    auto* lesson = findClass(id);
    if (!lesson) {
        QMessageBox::warning(this, unlocking ? "Không thể mở khóa lớp" : "Không thể khóa lớp",
                             "Không tìm thấy lớp học " + toQ(id) + ".");
        return;
    }
    auto* student = findStudent(lesson->getStudentID());
    auto* tutor = findTutor(lesson->getTutorID());
    const QString classId = toQ(id);
    const QString contractId = toQ(ContractService::classContractId(id));
    ContractService ledger(students, tutors, classes);
    string ledgerError;
    const bool loaded = ledger.reload(ledgerError);
    if (loaded) ledgerError = ledger.writeBlockReason();
    if (!loaded || !ledgerError.empty()) {
        QMessageBox::warning(this, "Cần kiểm tra sổ hợp đồng",
                             ledgerError.empty() ? QString("Không đọc được sổ hợp đồng.") : toQ(ledgerError));
        return;
    }
    const auto* contract = ledger.forClass(id);
    const int64_t paid = contract ? ledger.totalPaid(contract->id) : 0;
    const int64_t due = (contract && contract->commission > paid) ? (contract->commission - paid) : 0;
    const QString dueText = QLocale(QLocale::Vietnamese).toString(qlonglong(due)) + " đ";

    QString message = (unlocking ? QString("Mở khóa lớp %1 và khôi phục hợp đồng %2?")
                                 : QString("Khóa lớp %1 và hủy hiệu lực hợp đồng %2?"))
                          .arg(classId, contractId);
    if (student && tutor) {
        message += QString("\n%1 · %2 · Gia sư %3")
                       .arg(toQ(student->getFullName()), classSubjects(*lesson), toQ(tutor->getFullName()));
    }
    if (unlocking) {
        if ((student && student->getIsLocked()) || (tutor && !tutor->getIsAvailable()))
            message += "\nHồ sơ đang khóa vẫn giữ nguyên trạng thái.";
        if (student && tutor && classGrade(*lesson) != toQ(student->getGrade())) {
            const auto newGrade = student->getGrade();
            const auto subjects = SubjectUtils::parseClassSubjects(lesson->getSubject());
            const bool canUpgrade = tutor->teachesGrade(newGrade) && !subjects.empty() &&
                                    SubjectUtils::containsAll(tutor->getSubjects(), subjects) &&
                                    SubjectUtils::allFitGrade(subjects, newGrade);
            message += canUpgrade
                ? QString("\nLớp sẽ chuyển lên khối %1.").arg(toQ(newGrade))
                : QString("\nNếu mở lại được, lớp sẽ giữ khối %1.").arg(classGrade(*lesson));
        }
        if (due > 0) message += "\nCòn phải thu khi mở lại · " + dueText;
    } else {
        message += "\nGiờ học sẽ được giải phóng.";
        if (paid > 0) message += " Các phiếu đã thu được giữ nguyên.";
        if (due > 0) message += QString("\nTạm ngừng thu %1 cho đến khi mở lại lớp.").arg(dueText);
        const auto issue = classIssues.find(id);
        if (issue != classIssues.end())
            message += "\n\n" + toQ(issue->second) + "\nCó thể cần điều chỉnh hồ sơ hoặc lịch để mở lại lớp.";
    }
    if (QMessageBox::question(this, unlocking ? "Xác nhận mở khóa lớp" : "Xác nhận khóa lớp",
                              message, QMessageBox::Yes | QMessageBox::No,
                              QMessageBox::No) != QMessageBox::Yes) return;

    ClassService service(students, tutors, classes);
    string error;
    const bool saved = unlocking ? service.unlockClass(id, error) : service.lockClass(id, error);
    if (!saved) {
        QMessageBox::warning(this, unlocking ? "Không thể mở khóa lớp" : "Không thể khóa lớp", toQ(error));
        return;
    }

    currentMatchedStudent = nullptr;
    currentMatchedTutor = nullptr;
    refreshAll();
    QString notice = (unlocking ? QString("Đã mở khóa lớp %1. Hợp đồng %2 có hiệu lực.")
                                : QString("Đã khóa lớp %1. Hợp đồng %2 đã hủy."))
                         .arg(classId, contractId);
    if (due > 0) {
        notice += unlocking ? QString(" Còn phải thu %1.").arg(dueText)
                            : QString(" Đã tạm ẩn %1 khỏi Còn phải thu.").arg(dueText);
    }
    UiFeedback::notify(this, notice);
}

#include "MainWindow.moc"
