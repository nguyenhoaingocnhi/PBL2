#include "MainWindow.h"
#include "ManagementUi.h"
#include "LoginWindow.h"
#include "StatisticsView.h"
#include "SubjectCounts.h"
#include "IdGenerator.h"
#include "ClassService.h"
#include "ContractService.h"
#include "ContractPage.h"
#include "TextUtils.h"
#include "Validator.h"
#include "ScheduleUtils.h"
#include "ScheduleEditor.h"
#include "AreaUtils.h"
#include "SubjectUtils.h"
#include "UiFeedback.h"

#include <QAbstractItemView>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QColor>
#include <QDate>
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

QString requiredError(QString v, QString what) {
    return v.isEmpty() ? what + QString::fromUtf8(" không được để trống.") : QString();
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

const QString STUDENT_MATCHED = "Đã ghép đủ";
const QString STUDENT_NEEDS_TUTOR = "Cần ghép";
const QString TUTOR_READY = "Nhận lớp";
const QString TUTOR_UNAVAILABLE = "Không nhận lớp";
const QStringList STUDENT_FILTERS{"Tất cả", STUDENT_MATCHED, STUDENT_NEEDS_TUTOR};
const QStringList TUTOR_FILTERS{"Tất cả", TUTOR_READY, TUTOR_UNAVAILABLE};

const QString BG = "transparent";
const QString CARD_BG = "#FFFFFF";
const QString BORDER = "#E1E8F8";


const QString BLUE_BG = "#E6EEFF";
const QString DARK_BTN = "#2F8CFF";
const QString DARK_HOVER = "#1E4FD0";

const QString RED = "#B54745";
const QString RED_BG = "#FDEDEC";
const QString GREEN = "#087A62";
const QString GREEN_BG = "#E0F7EE";
const QString PEACH_BG = "#FFEDD5";
const QString PEACH_TEXT = "#C2410C";
const QString CLASS_OPEN = QString::fromUtf8(TutoringClass::OPEN);
const QString CLASS_COMPLETED = QString::fromUtf8(TutoringClass::COMPLETED);
const QStringList CLASS_FILTERS{"Tất cả", CLASS_OPEN, CLASS_COMPLETED};

QWidget* classBadge(TutoringClass& item) {
    return item.getStatus() == TutoringClass::COMPLETED
        ? pillBadge(CLASS_COMPLETED, BLUE_BG, BLUE, true)
        : pillBadge(CLASS_OPEN, GREEN_BG, GREEN, true);
}

// Chừa đủ chỗ cho cả ba nút. Tên, môn và lịch chia phần còn lại khi đổi cỡ cửa sổ.
void fitClassColumns(QTableWidget* table) {
    fitColumns(table);
    auto* header = table->horizontalHeader();
    header->setStretchLastSection(false);
    header->setMinimumSectionSize(64);
    header->setSectionResizeMode(QHeaderView::Stretch);
    auto fixed = [header](int column, int width) {
        header->setSectionResizeMode(column, QHeaderView::Fixed);
        header->resizeSection(column, width);
    };
    int actions = table->columnCount() - 1;
    fixed(0, 68);
    if (actions == 7) fixed(5, 118); // Học phí chỉ có ở trang quản lý lớp.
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
    box->setToolTip("Chọn quận, huyện Đà Nẵng");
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

QString scheduleSummary(string value) {
    return value.empty() ? QString("Chưa xếp lịch") : ScheduleEditor::summary(QString::fromStdString(value));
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

QWidget* userAvatarItem(QString initials, QString name,
                       QString bg = "#E6EEFF", QString fg = "#1E4FD0",
                       QString sub = QString()) {
    auto* w = new QWidget;
    w->setAttribute(Qt::WA_TranslucentBackground, true);
    auto* l = new QHBoxLayout(w);
    l->setContentsMargins(2, 0, 2, 0);
    l->setSpacing(6);

    l->addWidget(new AvatarCircle(initials, QColor(bg), QColor(fg), 30, w), 0, Qt::AlignVCenter);

    auto* col = new QVBoxLayout;
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(1);
    auto* fullName = label(name, 12, true, TEXT_MAIN);
    fullName->setWordWrap(true);
    fullName->setTextFormat(Qt::PlainText);
    col->addWidget(fullName);
    if (!sub.isEmpty()) {
        auto* subRow = new QHBoxLayout;
        subRow->setContentsMargins(0, 0, 0, 0);
        subRow->setSpacing(4);
        auto* phoneIcon = new QLabel(w);
        setLucide(phoneIcon, "phone", QColor(TEXT_MUTED), 12);
        subRow->addWidget(phoneIcon);
        subRow->addWidget(label(sub, 11, false, TEXT_MUTED));
        subRow->addStretch();
        col->addLayout(subRow);
    }
    col->setAlignment(Qt::AlignVCenter);
    l->addLayout(col, 1);
    return w;
}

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

// Giữ chỗ cho tên học sinh khi thu nhỏ cửa sổ tổng quan.
class RecentStudentCell final : public QWidget {
    AvatarCircle* avatar;
public:
    explicit RecentStudentCell(QString name) {
        QString bg, fg;
        avatarPalette(name, bg, fg);
        auto* row = new QHBoxLayout(this);
        row->setContentsMargins(3, 0, 4, 0);
        row->setSpacing(7);
        avatar = new AvatarCircle(initialsOf(name), QColor(bg), QColor(fg), 32, this);
        auto* title = label(name, 12, true, TEXT_MAIN);
        title->setTextFormat(Qt::PlainText);
        title->setWordWrap(true);
        row->addWidget(avatar);
        row->addWidget(title, 1);
        setToolTip(name);
    }
protected:
    void resizeEvent(QResizeEvent* event) override {
        avatar->setVisible(width() >= 130);
        QWidget::resizeEvent(event);
    }
};

QWidget* subjectPills(Vector<string> subjects, QString note) {
    auto* cell = new QWidget;
    auto* layout = new QVBoxLayout(cell);
    layout->setContentsMargins(3, 1, 5, 1);
    layout->setSpacing(2);
    auto* grade = label(note, 11, false, TEXT_SUBTLE);
    layout->addWidget(grade);
    QStringList names;
    for (auto& subject : subjects) {
        if (!subject.empty()) names << toQ(subject);
    }
    QString text = names.join(", ");
    auto* title = label(text, 11, true, BLUE);
    title->setStyleSheet("QLabel{background:transparent;color:#234FAF;font-size:12px;font-weight:600;}");
    title->setWordWrap(true);
    title->setTextFormat(Qt::PlainText);
    layout->addWidget(title);
    layout->setAlignment(Qt::AlignVCenter);
    cell->setToolTip(note + "\n" + text);
    return cell;
}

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
    header->setMinimumSectionSize(66);
    header->setStretchLastSection(false);
    header->setSectionResizeMode(QHeaderView::Stretch);
    auto fix = [header](int index, int width) {
        header->setSectionResizeMode(index, QHeaderView::Fixed);
        header->resizeSection(index, width);
    };
    fix(0, 66);
    if (isTutor) {
        fix(3, 70);
        fix(4, 112);
        fix(6, 105);
        fix(7, 132);
        fix(8, 150);
    } else {
        fix(4, 105);
        fix(5, 112);
        fix(6, 110);
        fix(7, 150);
    }
    table->verticalHeader()->setDefaultSectionSize(71);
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

    auto* daily = new QPushButton("  Lịch theo ngày", h);
    daily->setObjectName("dailySchedule");
    setLucide(daily, "book-open", QColor(BLUE), 17);
    daily->setCursor(Qt::PointingHandCursor);
    daily->setStyleSheet("QPushButton{background:rgba(255,255,255,220);border:1px solid white;border-radius:10px;padding:7px 12px;"
                         "color:#254DB9;font-size:13px;font-weight:600;}"
                         "QPushButton:hover{background:#DCE8FF;}");
    row->addWidget(daily);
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
    value->setToolTip(title);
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
    students = FileManager::loadStudents();
    tutors = FileManager::loadTutors();
    classes = FileManager::loadClasses();
    ClassService classService(students, tutors, classes);
    classService.synchronize();
    int brokenReferences = classService.countBrokenReferences();
    int duplicateAssignments = classService.countDuplicateAssignments();
    int invalidClasses = classService.countInvalidClasses();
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
                issue + QString::fromUtf8("\nMọi thao tác lưu sẽ bị từ chối cho đến khi dữ liệu được sửa."));
        });
    }
    if (brokenReferences > 0 || duplicateAssignments > 0 || invalidClasses > 0) {
        QTimer::singleShot(0, this, [this, brokenReferences, duplicateAssignments, invalidClasses]() {
            QMessageBox::warning(this, QString::fromUtf8("Cảnh báo dữ liệu cũ"),
                QString::fromUtf8("Phát hiện %1 lớp có mã học sinh/gia sư không tồn tại "
                                  ", %2 lần ghép trùng học sinh–gia sư và %3 lớp không hợp lệ. "
                                  "Dữ liệu vẫn được giữ nguyên; vui lòng kiểm tra và xử lý "
                                  "các lớp trùng trong trang quản lý lớp. "
                                  "Số học sinh của gia sư được tính theo học sinh duy nhất.")
                    .arg(brokenReferences).arg(duplicateAssignments).arg(invalidClasses));
        });
    }

    setWindowTitle("TutorFlow | Quản lý gia sư và học sinh");
    setMinimumSize(1050, 620);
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
    contractLayout->addWidget(contractPage, 1);
    stackedWidget->addWidget(contracts);                 // 5
    stackedWidget->addWidget(createStatisticsPage());    // 6

    mainLayout->addWidget(stackedWidget, 1);
    setCentralWidget(central);
    for (auto* daily : findChildren<QPushButton*>("dailySchedule")) {
        connect(daily, &QPushButton::clicked, this, &MainWindow::showDailySchedule);
    }
    auto refreshDate = [this] {
        auto today = QLocale(QLocale::Vietnamese).toString(QDate::currentDate(), "dddd, dd/MM/yyyy");
        for (auto* date : findChildren<QLabel*>("adminToday")) {
            date->setText(today);
        }
    };
    refreshDate();
    auto* clock = new QTimer(this);
    connect(clock, &QTimer::timeout, this, refreshDate);
    clock->start(60000);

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

TutoringClass* MainWindow::findClass(string id) {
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
    else populateStudentTable();
}

void MainWindow::resetTutorFilters() {
    if (tutorIdCombo) tutorIdCombo->setCurrentIndex(0);
    if (tutorAreaCombo) tutorAreaCombo->setCurrentIndex(0);
    for (auto* e : {tutorNameEdit, tutorPhoneEdit, tutorSubjectEdit, tutorAddressEdit}) if (e) e->clear();
    if (tutorExperienceCombo) tutorExperienceCombo->setCurrentIndex(0);
    if (tutorStatusCombo && tutorStatusCombo->currentIndex() != 0) tutorStatusCombo->setCurrentIndex(0);
    else populateTutorTable();
}

void MainWindow::resetClassFilters() {
    if (classIdCombo) classIdCombo->setCurrentIndex(0);
    for (auto* e : {classStudentEdit, classTutorEdit, classSubjectEdit, classScheduleEdit}) if (e) e->clear();
    if (classStatusCombo && classStatusCombo->currentIndex() != 0) classStatusCombo->setCurrentIndex(0);
    else populateClassTable();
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
    panel->setFixedWidth(212);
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
    layout->setContentsMargins(14, 17, 14, 16);
    layout->setSpacing(5);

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
        b->setFixedHeight(42);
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
            section->setContentsMargins(14, 11, 0, 3);
            layout->addWidget(section);
        }
        auto* b = menuButton(item.text, item.icon);
        b->setCheckable(true);
        b->setChecked(i == 0);
        navGroup->addButton(b, i);
        connect(b, &QPushButton::clicked, this, [this, i] { switchPage(i); });
    }
    layout->addStretch();
    divider();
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
    headerRow->addWidget(label("Tổng quan hệ thống", 24, true), 1);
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

    auto* body = new QHBoxLayout;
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

    dashboardRecentTable = new QTableWidget(0, 6, recentCard);
    dashboardRecentTable->setHorizontalHeaderLabels({
        QString::fromUtf8("MÃ LỚP"),
        QString::fromUtf8("HỌC SINH"),
        QString::fromUtf8("GIA SƯ"),
        QString::fromUtf8("MÔN HỌC"),
        QString::fromUtf8("TRẠNG THÁI"),
        QString::fromUtf8("THAO TÁC")
    });
    styleTable(dashboardRecentTable);
    dashboardRecentTable->setMinimumHeight(338);
    dashboardRecentTable->verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    rcLayout->addWidget(dashboardRecentTable, 1);
    body->addWidget(recentCard, 7);

    auto* side = new QVBoxLayout;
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
    summary->addSpacing(4);
    availableBar = addGroup("Trạng thái gia sư", TUTOR_READY, TUTOR_UNAVAILABLE, "#0D9488",
                            dashAvailTutorsLabel, dashBusyTutorsLabel);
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
    dashChartTutorSubject->setToolTip("Sáu môn có nhiều gia sư nhất");
    chart->addWidget(dashChartTutorSubject, 1);
    side->addWidget(subjects, 1);
    body->addLayout(side, 3);
    l->addLayout(body, 1);

    scroll->setWidget(content);
    content->setAutoFillBackground(false);
    root->addWidget(scroll, 1);
    return page;
}

void MainWindow::populateDashboardRecentTable() {
    if (!dashboardRecentTable) return;
    // Các lớp cập nhật cùng ngày được xếp theo thứ tự thêm mới nhất.
    QVector<TutoringClass*> recent;
    for (auto* item : classes) recent.append(item);
    reverse(recent.begin(), recent.end());
    stable_sort(recent.begin(), recent.end(), [](auto* a, auto* b) {
        return QDate::fromString(toQ(a->getUpdatedAt()), "dd/MM/yyyy") >
               QDate::fromString(toQ(b->getUpdatedAt()), "dd/MM/yyyy");
    });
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

    auto* tCol = new QVBoxLayout;
    tCol->setSpacing(2);
    topLayout->addWidget(pageIcon("users"));
    auto* pageTitle = label(QString::fromUtf8("Quản lý học sinh"), 24, true, TEXT_MAIN);
    auto* pageDesc = label(QString::fromUtf8("Theo dõi nhu cầu học, lịch rảnh và các môn cần ghép."), 13, false, TEXT_MUTED);
    tCol->addWidget(pageTitle);
    tCol->addWidget(pageDesc);
    topLayout->addLayout(tCol, 1);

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
    connect(studentStatusCombo, &QComboBox::currentTextChanged, this, [this]() { populateStudentTable(); });
    studentStatusCombo->setParent(content);
    studentStatusCombo->hide();  // trạng thái dùng bộ tab phía dưới
    l->addWidget(createSearchPanel({
        {"Mã HS", studentIdCombo}, {QString::fromUtf8("Họ và tên"), studentNameEdit},
        {QString::fromUtf8("Số điện thoại"), studentPhoneEdit},
        {QString::fromUtf8("Môn học"), studentSubjectEdit},
        {"Khu vực", studentAreaCombo}, {"Địa chỉ", studentAddressEdit}
    }, [this]() { populateStudentTable(); }, [this]() { resetStudentFilters(); }));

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

    studentTable = new AdaptiveTable(8, tableCard, {{4, 959}, {5, 855}});
    studentTable->setHorizontalHeaderLabels({
        QString::fromUtf8("Mã HS"),
        QString::fromUtf8("Học sinh"),
        QString::fromUtf8("Khối và môn"),
        QString::fromUtf8("Giờ rảnh"),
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

    Vector<Student*> filtered;
    for (size_t i = 0; i < students.size(); ++i) {
        Student* s = students[i];
        if (!idFilter.isEmpty() && toQ(s->getPersonID()) != idFilter) continue;
        if (!nameFilter.isEmpty() && !matchesSearch(toQ(s->getFullName()), nameFilter)) continue;
        if (!phoneFilter.isEmpty() && !phoneMatches(s->getPhone(), phoneFilter)) continue;
        if (!subjectFilter.isEmpty() && !matchesSearch(joinStrings(s->getNeedSubjects()), subjectFilter)) continue;
        if (!addressFilter.isEmpty() && !matchesSearch(toQ(s->getAddress()), addressFilter)) continue;
        if (!areaFilter.empty() && s->getArea() != areaFilter) continue;
        if (statusFilter > 0 && s->getIsMatched() != (statusFilter == 1)) continue;
        filtered.push_back(s);
    }

    studentTable->setRowCount(0);
    studentTable->setRowCount(static_cast<int>(filtered.size()));
    for (size_t i = 0; i < filtered.size(); ++i) {
        Student* s = filtered[i];
        int row = static_cast<int>(i);

        studentTable->setCellWidget(row, 0, label(QString::fromStdString(s->getPersonID()), 12, true, BLUE));

        QString initial = initialsOf(toQ(s->getFullName()));
        {
            QString abg, afg;
            avatarPalette(toQ(s->getFullName()), abg, afg);
            studentTable->setCellWidget(row, 1, userAvatarItem(initial, toQ(s->getFullName()), abg, afg,
                                                               toQ(s->getPhone())));
        }

        QString grade = "Lớp " + toQ(s->getGrade());
        studentTable->setCellWidget(row, 2, subjectPills(s->getNeedSubjects(), grade));
        studentTable->setCellWidget(row, 3, profileText(scheduleSummary(s->getAvailableSchedule()), GREEN, true));
        studentTable->setCellWidget(row, 4, label(s->getArea().empty() ? QString("—") : toQ(s->getArea()), 12));

        // Budget
        studentTable->setCellWidget(row, 5, profileText(hourlyLabel(s->getBudgetPerHour(), true), BLUE, true));

        // Status
        bool covered = s->getIsMatched();
        auto* status = pillBadge(covered ? STUDENT_MATCHED : STUDENT_NEEDS_TUTOR,
                                 covered ? GREEN_BG : PEACH_BG, covered ? GREEN : PEACH_TEXT, true);
        auto remaining = ClassService(students, tutors, classes).unmatchedSubjects(*s);
        status->setToolTip(covered ? "Tất cả môn đã có gia sư." :
            (remaining.empty() ? "Chưa đăng ký môn học." : "Môn cần ghép · " + joinStrings(remaining)));
        studentTable->setCellWidget(row, 6, status);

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

        auto* btnDel = new QPushButton(actW);
        setLucide(btnDel, "trash-2", QColor("#D64545"), 18);
        UiFeedback::describeAction(btnDel, QString::fromUtf8("Xóa"));
        btnDel->setFixedSize(32, 32);
        btnDel->setStyleSheet("QPushButton { background:#FEF2F2; border:none; border-radius:16px; color:#D64545; font-size:12px; } QPushButton:hover { background:#FEE2E2; }");

        actL->addWidget(btnView);
        if (!remaining.empty()) {
            auto* search = new QPushButton(actW);
            search->setObjectName("studentFindTutor");
            search->setFixedSize(32, 32);
            search->setStyleSheet("QPushButton { background:#DDF8F1; border:none; border-radius:16px; } QPushButton:hover { background:#B7F0E1; }");
            setLucide(search, "search", QColor("#008674"), 18);
            UiFeedback::describeAction(search, "Tìm gia sư cho học sinh");
            connect(search, &QPushButton::clicked, this, [this, s] { openMatchingFor(s); });
            actL->addWidget(search);
        }
        actL->addWidget(btnEdit);
        actL->addWidget(btnDel);
        actL->addStretch();
        studentTable->setCellWidget(row, 7, actW);

        connect(btnView, &QPushButton::clicked, this, [this, s]() { onViewStudent(s); });
        connect(btnEdit, &QPushButton::clicked, this, [this, s]() { onEditStudent(s); });
        connect(btnDel, &QPushButton::clicked, this, [this, s]() { onDeleteStudent(s); });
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

    auto* tCol = new QVBoxLayout;
    tCol->setSpacing(2);
    topLayout->addWidget(pageIcon("graduation-cap"));
    auto* pageTitle = label(QString::fromUtf8("Quản lý gia sư"), 24, true, TEXT_MAIN);
    auto* pageDesc = label(QString::fromUtf8("Danh sách gia sư, chuyên môn và lịch nhận lớp."), 13, false, TEXT_MUTED);
    tCol->addWidget(pageTitle);
    tCol->addWidget(pageDesc);
    topLayout->addLayout(tCol, 1);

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
    summary->addWidget(infoTileWithLabel(TUTOR_UNAVAILABLE, tutorSumBusy, "0", RED), 1);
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
    connect(tutorStatusCombo, &QComboBox::currentTextChanged, this, [this]() { populateTutorTable(); });
    tutorStatusCombo->setParent(content);
    tutorStatusCombo->hide();
    l->addWidget(createSearchPanel({
        {"Mã GS", tutorIdCombo}, {QString::fromUtf8("Họ và tên"), tutorNameEdit},
        {QString::fromUtf8("Số điện thoại"), tutorPhoneEdit},
        {QString::fromUtf8("Môn dạy"), tutorSubjectEdit},
        {QString::fromUtf8("Kinh nghiệm"), tutorExperienceCombo},
        {"Khu vực", tutorAreaCombo}, {"Địa chỉ", tutorAddressEdit}
    }, [this]() { populateTutorTable(); }, [this]() { resetTutorFilters(); }));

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

    tutorTable = new AdaptiveTable(9, tableCard, {{3, 1044}, {6, 974}, {4, 869}});
    tutorTable->setHorizontalHeaderLabels({
        QString::fromUtf8("MÃ GS"),
        QString::fromUtf8("GIA SƯ"),
        QString::fromUtf8("MÔN DẠY"),
        QString::fromUtf8("SỐ NĂM"),
        QString::fromUtf8("HỌC PHÍ"),
        QString::fromUtf8("NGÀY VÀ GIỜ RẢNH"),
        QString::fromUtf8("KHU VỰC"),
        QString::fromUtf8("TRẠNG THÁI"),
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
        bool receiving = !tutorRestrictions.contains(toQ(t->getPersonID()));
        if (statusFilter > 0 && receiving != (statusFilter == 1)) continue;
        filtered.push_back(t);
    }

    tutorTable->setRowCount(0);
    tutorTable->setRowCount(static_cast<int>(filtered.size()));
    for (size_t i = 0; i < filtered.size(); ++i) {
        Tutor* t = filtered[i];
        int row = static_cast<int>(i);

        tutorTable->setCellWidget(row, 0, label(QString::fromStdString(t->getPersonID()), 12, true, BLUE));
        {
            QString abg, afg;
            avatarPalette(toQ(t->getFullName()), abg, afg);
            tutorTable->setCellWidget(row, 1, userAvatarItem(initialsOf(toQ(t->getFullName())), toQ(t->getFullName()),
                                                             abg, afg, toQ(t->getPhone())));
        }
        QString grades = "Khối: " + gradeText(*t);
        tutorTable->setCellWidget(row, 2, subjectPills(t->getSubjects(), grades));
        tutorTable->setCellWidget(row, 3, label(QString::number(t->getYearsOfExperience()) + QString::fromUtf8(" năm"), 12, false, TEXT_MUTED));
        tutorTable->setCellWidget(row, 4, profileText(hourlyLabel(t->getRatePerHour()), BLUE, true));
        tutorTable->setCellWidget(row, 5, profileText(scheduleSummary(t->getAvailability()), TEXT_MAIN));
        tutorTable->setCellWidget(row, 6, profileText(areaNames(t->getTeachingAreas()).join(", "), TEXT_SUBTLE));

        auto reason = tutorRestrictions.value(toQ(t->getPersonID()));
        bool receiving = reason.isEmpty();
        auto* status = pillBadge(receiving ? TUTOR_READY : TUTOR_UNAVAILABLE,
                                 receiving ? GREEN_BG : RED_BG, receiving ? GREEN : RED, true);
        status->setToolTip(receiving ? "Còn giờ trống và có thể nhận thêm học sinh." : reason);
        tutorTable->setCellWidget(row, 7, status);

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

        auto* btnDel = new QPushButton(actW);
        setLucide(btnDel, "trash-2", QColor("#D64545"), 18);
        UiFeedback::describeAction(btnDel, QString::fromUtf8("Xóa"));
        btnDel->setFixedSize(32, 32);
        btnDel->setStyleSheet("QPushButton { background:#FEF2F2; border:none; border-radius:16px; color:#D64545; font-size:12px; } QPushButton:hover { background:#FEE2E2; }");

        auto* btnAvailability = new QPushButton(actW);
        setLucide(btnAvailability, "refresh-cw", QColor("#008B70"), 16);
        btnAvailability->setObjectName("toggleTutorAvailability");
        btnAvailability->setToolTip(t->getIsAvailable()
            ? "Tắt quyền nhận lớp mới" : "Bật quyền nhận lớp mới");
        btnAvailability->setAccessibleName(btnAvailability->toolTip());
        btnAvailability->setCursor(Qt::PointingHandCursor);
        btnAvailability->setFixedSize(32, 32);
        btnAvailability->setStyleSheet("QPushButton { background:#E6F8F2;border:none;"
            "border-radius:16px;color:#008B70;font-size:14px; }"
            "QPushButton:hover {background:#C8EFE3;}");
        actL->addWidget(btnView);
        actL->addWidget(btnEdit);
        actL->addWidget(btnAvailability);
        actL->addWidget(btnDel);
        actL->addStretch();
        tutorTable->setCellWidget(row, 8, actW);
        connect(btnAvailability, &QPushButton::clicked, this, [this,t]() {
            Tutor proposed = *t;
            proposed.setIsAvailable(!t->getIsAvailable());
            string error;
            if (!ClassService(students,tutors,classes).updateTutor(*t,proposed,error)) {
                QMessageBox::warning(this,QString::fromUtf8("Không thể đổi trạng thái"),QString::fromStdString(error));
                return;
            }
            currentMatchedStudent=nullptr;
            currentMatchedTutor=nullptr;
            refreshAll();
            auto reason = tutorRestrictions.value(toQ(t->getPersonID()));
            if (!proposed.getIsAvailable()) UiFeedback::notify(this, "Đã tắt nhận lớp mới.");
            else if (reason.isEmpty()) UiFeedback::notify(this, "Gia sư có thể nhận lớp mới.");
            else UiFeedback::notify(this, "Đã bật nhận lớp. " + reason, false);
        });
        connect(btnView, &QPushButton::clicked, this, [this, t]() { onViewTutor(t); });
        connect(btnEdit, &QPushButton::clicked, this, [this, t]() { onEditTutor(t); });
        connect(btnDel, &QPushButton::clicked, this, [this, t]() { onDeleteTutor(t); });
    }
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
    heading->addWidget(label("Tìm gia sư", 24, true));
    auto* hint = label("Chọn các môn cần học cùng một gia sư.", 13, false, TEXT_SUBTLE);
    hint->setWordWrap(true);
    heading->addWidget(hint, 1);
    findTutorButton = blueButton("Tìm gia sư phù hợp", content);
    findTutorButton->setEnabled(false);
    setLucide(findTutorButton, "search", Qt::white, 17);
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
        matchReqSubject->setToolTip(joinStrings(selected));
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
    addNeed(2, "book-open", "Giờ học", matchReqSchedule, BLUE);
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
    auto* explanation = label("Chỉ xét gia sư nhận lớp, dạy đúng khối và môn, có giờ rảnh chung và đáp ứng ngân sách.",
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
    matchCandidatesTable->verticalHeader()->setDefaultSectionSize(40);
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
        for (auto* value : {matchReqSubject, matchReqGrade, matchReqArea, matchReqBudget, matchReqSchedule}) {
            if (value) { value->setText("—"); value->setToolTip({}); }
        }
        return;
    }
    matchStudentCombo->setToolTip(matchStudentCombo->currentText());
    if (matchSubjectList) {
        matchSubjectList->blockSignals(true);
        matchSubjectList->clear();
        // Chỉ đề xuất môn chưa có lớp hiệu lực. Học sinh vẫn giữ nguyên các môn đã đăng ký.
        ClassService service(students, tutors, classes);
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
    matchReqSubject->setToolTip({});
    if (matchSubjectList->isEnabled() && matchSubjectList->count() == 1)
        matchSubjectList->item(0)->setCheckState(Qt::Checked);
    if (matchReqGrade) matchReqGrade->setText("Khối " + toQ(s->getGrade()));
    if (matchReqArea) {
        matchReqArea->setText(s->getArea().empty() ? QString("Chưa chọn") : toQ(s->getArea()));
        matchReqArea->setToolTip(matchReqArea->text());
    }
    if (matchReqBudget) {
        matchReqBudget->setText(hourlyLabel(s->getBudgetPerHour(), true));
        matchReqBudget->setToolTip(matchReqBudget->text());
    }

    if (matchReqSchedule) {
        matchReqSchedule->setText(scheduleSummary(s->getAvailableSchedule()));
        matchReqSchedule->setToolTip(matchReqSchedule->text());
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
    if (candidateName) candidateName->setToolTip(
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
        candidateArea->setToolTip(candidateArea->text());
    }
    if (candidateFee) candidateFee->setText(
        hourlyLabel(currentMatchedTutor->getRatePerHour()));
    if (candidateSchedule) {
        candidateSchedule->setText("Giờ chung · " + (candidate.freeSchedule.empty()
            ? QString("Không có") : scheduleSummary(candidate.freeSchedule)));
        candidateSchedule->setToolTip("Gia sư rảnh " + scheduleSummary(currentMatchedTutor->getAvailability()));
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

    ClassService service(students, tutors, classes);
    service.synchronize();
    if (student->getAvailableSchedule().empty()) {
        matchCandidatesSummary->setText("Học sinh chưa có lịch. Hãy chọn ngày và giờ rảnh trong hồ sơ Học sinh rồi tìm lại.");
        return;
    }
    matchCandidateResults = MatchingService::analyzeForSubjects(
        *student, tutors, subjects, &service).eligibleCandidates;
    if (matchCandidateResults.empty()) {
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
            item->setToolTip(cells[col]);
            matchCandidatesTable->setItem(row, col, item);
        }
    }
    auto* guide = matchCandidatesTable->parentWidget()->findChild<QWidget*>("matchGuide");
    if (guide) guide->hide();
    int headerHeight = matchCandidatesTable->horizontalHeader()->height();
    int rowHeight = matchCandidatesTable->verticalHeader()->defaultSectionSize();
    matchCandidatesTable->setMinimumHeight(headerHeight + 2 + rowHeight * min(count, 3));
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

    string today = QDate::currentDate().toString("dd/MM/yyyy").toStdString();
    TutoringClassData draft;
    draft.classID = service.nextClassId();
    draft.studentID = currentMatchedStudent->getPersonID();
    draft.tutorID = currentMatchedTutor->getPersonID();
    draft.subject = currentMatchedStudent->getGrade() + " - " + joinStrings(currentMatchedSubjects).toStdString();
    QDate first;
    for (auto& window : available) {
        auto lesson = ScheduleEditor::suggestLesson(window);
        auto day = ScheduleEditor::firstLesson(toQ(lesson), QDate::currentDate());
        if (day.isValid() && (!first.isValid() || day < first)) {
            first = day;
            draft.schedule = lesson;
        }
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
    UiFeedback::notify(this, QString("Đã ghép gia sư cho lớp %1. Bạn có thể lập hợp đồng từ dòng này.")
                                 .arg(toQ(draft.classID)));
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
    auto* tCol = new QVBoxLayout;
    tCol->setSpacing(2);
    topLayout->addWidget(pageIcon("book-open"));
    auto* pageTitle = label(QString::fromUtf8("Quản lý lớp học"), 24, true, TEXT_MAIN);
    auto* pageDesc = label(QString::fromUtf8("Theo dõi lịch học, học phí và trạng thái từng lớp."), 13, false, TEXT_MUTED);
    tCol->addWidget(pageTitle);
    tCol->addWidget(pageDesc);
    topLayout->addLayout(tCol, 1);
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
    summary->addWidget(infoTileWithLabel(CLASS_COMPLETED, classSumCompleted, "0", BLUE), 1);
    l->addLayout(summary);

    classIdCombo = new QComboBox;
    classStudentEdit = searchField(QString::fromUtf8("Tên hoặc mã học sinh"));
    classTutorEdit = searchField(QString::fromUtf8("Tên hoặc mã gia sư"));
    classSubjectEdit = searchField(QString::fromUtf8("Môn học"));
    classScheduleEdit = searchField(QString::fromUtf8("Lịch học"));
    classStatusCombo = new QComboBox(content);
    classStatusCombo->hide();
    classStatusCombo->addItems(CLASS_FILTERS);
    connect(classStatusCombo, &QComboBox::currentTextChanged, this, [this]() { populateClassTable(); });
    l->addWidget(createSearchPanel({
        {"Mã lớp", classIdCombo}, {QString::fromUtf8("Học sinh"), classStudentEdit},
        {QString::fromUtf8("Gia sư"), classTutorEdit},
        {QString::fromUtf8("Môn học"), classSubjectEdit},
        {QString::fromUtf8("Lịch học"), classScheduleEdit}
    }, [this]() { populateClassTable(); }, [this]() { resetClassFilters(); }));

    {
        auto* tabRow = new QHBoxLayout;
        tabRow->setSpacing(10);
        classTabs = statusTabs(tabRow, classStatusCombo, CLASS_FILTERS);
        tabRow->addStretch();
        l->addLayout(tabRow);
    }

    auto* tableCard = card();
    auto* tl = new QVBoxLayout(tableCard);
    tl->setContentsMargins(13, 12, 13, 10);

    classTable = new AdaptiveTable(8, tableCard, {{5, 910}});
    classTable->setHorizontalHeaderLabels({
        QString::fromUtf8("MÃ LỚP"),
        QString::fromUtf8("HỌC SINH"),
        QString::fromUtf8("GIA SƯ"),
        QString::fromUtf8("MÔN"),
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
    QStringList ids;
    for (size_t i = 0; i < classes.size(); ++i) ids << toQ(classes[i]->getClassID());
    syncIdFilter(classIdCombo, ids);
    QString idFilter = classIdCombo ? classIdCombo->currentData().toString() : QString();
    QString studentFilter = classStudentEdit ? classStudentEdit->text().trimmed() : QString();
    QString tutorFilter = classTutorEdit ? classTutorEdit->text().trimmed() : QString();
    QString subjFilter = classSubjectEdit ? classSubjectEdit->text().trimmed() : QString();
    QString scheduleFilter = classScheduleEdit ? classScheduleEdit->text().trimmed() : QString();

    Vector<TutoringClass*> filtered;
    for (size_t i = 0; i < classes.size(); ++i) {
        TutoringClass* c = classes[i];
        if (!idFilter.isEmpty() && toQ(c->getClassID()) != idFilter) continue;
        Student* student = findStudent(c->getStudentID());
        Tutor* tutor = findTutor(c->getTutorID());
        QString studentInfo = toQ(c->getStudentID()) + " " + (student ? toQ(student->getFullName()) : QString());
        QString tutorInfo = toQ(c->getTutorID()) + " " + (tutor ? toQ(tutor->getFullName()) : QString());
        if (!studentFilter.isEmpty() && !matchesSearch(studentInfo, studentFilter)) continue;
        if (!tutorFilter.isEmpty() && !matchesSearch(tutorInfo, tutorFilter)) continue;
        if (!subjFilter.isEmpty() && !matchesSearch(classSubject(*c), subjFilter)) continue;
        if (!scheduleFilter.isEmpty() && !matchesSearch(toQ(c->getSchedule()), scheduleFilter)) continue;
        if (classStatusCombo->currentIndex() > 0 && toQ(c->getStatus()) != classStatusCombo->currentText()) continue;
        filtered.push_back(c);
    }

    classTable->setRowCount(0);
    classTable->setRowCount(static_cast<int>(filtered.size()));
    for (size_t i = 0; i < filtered.size(); ++i)
        setClassRow(classTable, static_cast<int>(i), *filtered[i]);
    fitClassColumns(classTable);
}

void MainWindow::setClassRow(QTableWidget* table, int row, TutoringClass& item) {
    auto* student = findStudent(item.getStudentID());
    auto* tutor = findTutor(item.getTutorID());
    auto textCell = [table, row](int column, QString text, bool bold, QString color) {
        auto* value = label(text, 12, bold, color);
        value->setTextFormat(Qt::PlainText);
        value->setWordWrap(true);
        value->setToolTip(text);
        value->setContentsMargins(3, 0, 4, 0);
        table->setCellWidget(row, column, value);
    };
    textCell(0, toQ(item.getClassID()), true, BLUE);
    auto name = toQ(student ? student->getFullName() : item.getStudentID());
    if (table == dashboardRecentTable)
        table->setCellWidget(row, 1, new RecentStudentCell(name));
    else
        textCell(1, name, true, TEXT_MAIN);
    textCell(2, toQ(tutor ? tutor->getFullName() : item.getTutorID()), false, TEXT_SUBTLE);
    textCell(3, classSubject(item), false, TEXT_MAIN);
    if (table == classTable) {
        textCell(4, scheduleSummary(item.getSchedule()), false, TEXT_MUTED);
        textCell(5, hourlyLabel(item.getRatePerHour()), true, BLUE);
    }
    int actions = table->columnCount() - 1;
    table->setCellWidget(row, actions - 1, classBadge(item));
    table->setCellWidget(row, actions, classRowActions(item, tutor != nullptr));
}

QWidget* MainWindow::classRowActions(TutoringClass& item, bool hasTutor) {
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

    // Mỗi lần bấm tra lại theo mã vì lớp có thể đã bị xóa khi làm mới bảng.
    auto id = item.getClassID();
    bool closed = item.getStatus() == TutoringClass::COMPLETED;
    auto* edit = add("classEdit", closed ? "eye" : "pencil", closed ? "Xem chi tiết" : "Chỉnh sửa",
                     BLUE, "#F3F6FF", "#E6EEFF");
    connect(edit, &QPushButton::clicked, this, [this, id] { onEditClass(findClass(id)); });

    if (hasTutor) {
        auto* contract = add("classContract", "file-text", "Xem hoặc lập hợp đồng lớp",
                             "#008674", "#DDF8F1", "#B7F0E1");
        connect(contract, &QPushButton::clicked, this, [this, id] {
            if (!contractPage || !findClass(id)) return;
            switchPage(5);
            contractPage->openForClass(id);
        });
    }
    auto* remove = add("classDelete", "trash-2", "Xóa", "#D64545", "#FEF2F2", "#FEE2E2");
    connect(remove, &QPushButton::clicked, this, [this, id] { onDeleteClass(findClass(id)); });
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
    int rate = totalS > 0 ? qRound(100.0 * matched / totalS) : 0;

    matchedBar->setValue(rate);
    availableBar->setValue(totalT ? qRound(100.0 * avail / totalT) : 0);
    if (dashTotalStudentsLabel) dashTotalStudentsLabel->setText(QString::number(totalS));
    if (dashTotalTutorsLabel) dashTotalTutorsLabel->setText(QString::number(totalT));
    if (dashActiveClassesLabel) dashActiveClassesLabel->setText(QString::number(openClassCount));
    if (dashMatchRateLabel) dashMatchRateLabel->setText(QString("%1%").arg(rate));
    if (dashMatchedStudentsLabel) dashMatchedStudentsLabel->setText(QString::number(matched));
    if (dashUnmatchedStudentsLabel) dashUnmatchedStudentsLabel->setText(QString::number(totalS - matched));
    if (dashAvailTutorsLabel) dashAvailTutorsLabel->setText(QString::number(avail));
    if (dashBusyTutorsLabel) dashBusyTutorsLabel->setText(QString::number(totalT - avail));
    for (auto* count : {dashMatchedStudentsLabel, dashUnmatchedStudentsLabel,
                        dashAvailTutorsLabel, dashBusyTutorsLabel})
        if (count) count->setToolTip(count->text());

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
    if (statisticsView) statisticsView->refresh(students, tutors, classes, receivingTutors(), contractPage);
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
    if (tutorSumBusy) tutorSumBusy->setText(QString::number(total - avail));
    if (tutorSumAvgRate) tutorSumAvgRate->setText(counted ? QLocale(QLocale::Vietnamese).toString((sum + counted / 2) / counted) + " đ" : "—");
}

void MainWindow::refreshClassSummary() {
    int total = static_cast<int>(classes.size());
    if (classSumTotal) classSumTotal->setText(QString::number(total));
    if (classSumActive) classSumActive->setText(QString::number(openClassCount));
    if (classSumCompleted) classSumCompleted->setText(QString::number(total - openClassCount));
    setTabCounts(classTabs, {total, openClassCount, total - openClassCount});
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
    if (stuSumUnmatched) stuSumUnmatched->setText(QString::number(total - matched));
    if (stuSumAvgBudget) stuSumAvgBudget->setText(counted ? QLocale(QLocale::Vietnamese).toString((sum + counted / 2) / counted) + " đ" : "—");
}

void MainWindow::refreshOverviewWidgets() {
    int totalS = static_cast<int>(students.size());
    int totalT = static_cast<int>(tutors.size());
    int matched = fullyMatchedStudents;
    int avail = receivingTutors();
    setTabCounts(stuTabs, {totalS, matched, totalS - matched});
    setTabCounts(tutorTabs, {totalT, avail, totalT - avail});
}

void MainWindow::refreshAll() {
    ClassService service(students, tutors, classes);
    service.synchronize();
    openClassCount = 0;
    for (auto* item : classes)
        if (item->getStatus() == TutoringClass::OPEN) ++openClassCount;
    fullyMatchedStudents = 0;
    for (auto* student : students)
        if (student->getIsMatched()) ++fullyMatchedStudents;
    tutorRestrictions.clear();
    for (auto* tutor : tutors) {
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

    QStringList studentNames, tutorNames, studentSubjects, tutorSubjects, classSubjects;
    for (auto* student : students) {
        studentNames << toQ(student->getFullName());
        for (auto& subject : student->getNeedSubjects()) studentSubjects << toQ(subject);
    }
    for (auto* tutor : tutors) {
        tutorNames << toQ(tutor->getFullName());
        for (auto& subject : tutor->getSubjects()) tutorSubjects << toQ(subject);
    }
    for (auto* item : classes) classSubjects << classSubject(*item);
    suggest(studentNameEdit, studentNames);
    suggest(tutorNameEdit, tutorNames);
    suggest(studentSubjectEdit, studentSubjects);
    suggest(tutorSubjectEdit, tutorSubjects);
    suggest(classStudentEdit, studentNames);
    suggest(classTutorEdit, tutorNames);
    suggest(classSubjectEdit, classSubjects);
    suggest(classScheduleEdit, {"T2", "T3", "T4", "T5", "T6", "T7", "CN"});

    if (matchStudentCombo) {
        auto previousId = matchStudentCombo->currentData();
        matchStudentCombo->blockSignals(true);
        matchStudentCombo->clear();
        for (auto* student : students) {
            if (student->getIsMatched() || student->getNeedSubjects().empty()) continue;
            auto id = toQ(student->getPersonID());
            matchStudentCombo->addItem(id + " - " + toQ(student->getFullName()), id);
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

void MainWindow::onDeleteStudent(Student* s) {
    if (!s) return;
    if (!ClassService(students, tutors, classes).canDeleteStudent(s->getPersonID())) {
        QMessageBox::warning(this, QString::fromUtf8("Không thể xóa học sinh"),
            QString::fromUtf8("Học sinh còn lớp học hoặc hợp đồng liên quan. "
                              "Hãy xử lý các quan hệ trước khi xóa để bảo toàn dữ liệu."));
        return;
    }
    if (QMessageBox::question(this, QString::fromUtf8("Xác nhận xóa"),
            QString::fromUtf8("Bạn có chắc muốn xóa học sinh %1 (%2)?")
                .arg(QString::fromStdString(s->getFullName()), QString::fromStdString(s->getPersonID())),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    for (size_t i = 0; i < students.size(); ++i) {
        if (students[i] != s) continue;
        Vector<Student*> originalOrder = students;
        students.erase(i);
        if (!FileManager::saveAll(students, tutors, classes)) {
            students = originalOrder;
            QMessageBox::critical(this, QString::fromUtf8("Lỗi lưu dữ liệu"),
                QString::fromUtf8("Không thể xóa học sinh. Đã hoàn tác thay đổi."));
            return;
        }
        if (currentMatchedStudent == s) { currentMatchedStudent = nullptr; currentMatchedTutor = nullptr; }
        delete s;
        refreshAll();
        UiFeedback::notify(this, QString::fromUtf8("Đã xóa học sinh."));
        return;
    }
}

void MainWindow::onViewStudent(Student* s) {
    if (!s) return;
    QString info = QString::fromUtf8(
        "Mã học sinh: %1\n"
        "Họ và tên: %2\n"
        "Số điện thoại: %3\n"
        "Khu vực học: %14\n"
        "Địa chỉ: %4\n"
        "Giới tính: %5\n"
        "Ngày sinh: %6\n"
        "Khối lớp: %7\n"
        "Môn đã đăng ký: %8\n"
        "Ngày và giờ học: %9\n"
        "Học lực: %10\n"
        "Ngân sách: %11\n"
        "Trạng thái: %12\n"
        "Ghi chú: %13"
    ).arg(
        QString::fromStdString(s->getPersonID()),
        QString::fromStdString(s->getFullName()),
        QString::fromStdString(s->getPhone()),
        QString::fromStdString(s->getAddress()),
        QString::fromStdString(s->getGender()),
        QString::fromStdString(s->getDateOfBirth()),
        QString::fromStdString(s->getGrade()),
        joinStrings(s->getNeedSubjects()),
        scheduleSummary(s->getAvailableSchedule()),
        QString::fromStdString(s->getLearningLevel()),
        hourlyLabel(s->getBudgetPerHour(), true),
        s->getIsMatched() ? STUDENT_MATCHED : STUDENT_NEEDS_TUTOR,
        QString::fromStdString(s->getNotes()),
        s->getArea().empty() ? QString("Chưa chọn") : toQ(s->getArea())
    );

    auto remaining = ClassService(students, tutors, classes).unmatchedSubjects(*s);
    if (!s->getEnrolledClasses().empty()) info += "\nLớp đang học: " + joinStrings(s->getEnrolledClasses());
    if (!remaining.empty()) info += "\nMôn cần ghép: " + joinStrings(remaining);
    QMessageBox::information(this, QString::fromUtf8("Thông tin chi tiết học sinh"), info);
}

// -------------------------------------------------------------
// CRUD DIALOGS: GIA SƯ
// -------------------------------------------------------------
void MainWindow::onAddTutor() {
    auto id = ProfileEditor::add(this, tutors,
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

void MainWindow::onDeleteTutor(Tutor* t) {
    if (!t) return;
    if (!ClassService(students, tutors, classes).canDeleteTutor(t->getPersonID())) {
        QMessageBox::warning(this, QString::fromUtf8("Không thể xóa gia sư"),
            QString::fromUtf8("Gia sư còn lớp học hoặc hợp đồng liên quan. "
                              "Hãy xử lý các quan hệ trước khi xóa để bảo toàn dữ liệu."));
        return;
    }
    if (QMessageBox::question(this, QString::fromUtf8("Xác nhận xóa"),
            QString::fromUtf8("Bạn có chắc muốn xóa gia sư %1 (%2)?")
                .arg(QString::fromStdString(t->getFullName()), QString::fromStdString(t->getPersonID())),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    for (size_t i = 0; i < tutors.size(); ++i) {
        if (tutors[i] != t) continue;
        Vector<Tutor*> originalOrder = tutors;
        tutors.erase(i);
        if (!FileManager::saveAll(students, tutors, classes)) {
            tutors = originalOrder;
            QMessageBox::critical(this, QString::fromUtf8("Lỗi lưu dữ liệu"),
                QString::fromUtf8("Không thể xóa gia sư. Đã hoàn tác thay đổi."));
            return;
        }
        if (currentMatchedTutor == t) { currentMatchedStudent = nullptr; currentMatchedTutor = nullptr; }
        delete t;
        refreshAll();
        UiFeedback::notify(this, QString::fromUtf8("Đã xóa gia sư."));
        return;
    }
}

void MainWindow::onViewTutor(Tutor* t) {
    if (!t) return;
    auto reason = tutorRestrictions.value(toQ(t->getPersonID()));
    QString info = QString::fromUtf8(
        "Mã gia sư: %1\n"
        "Họ và tên: %2\n"
        "Số điện thoại: %3\n"
        "Địa chỉ: %4\n"
        "Môn giảng dạy: %5\n"
        "Trường / Bằng cấp: %6\n"
        "Số năm kinh nghiệm: %7 năm\n"
        "Mức phí yêu cầu: %8\n"
        "Ngày và giờ rảnh: %9\n"
        "Khu vực nhận lớp: %10\n"
        "Trạng thái: %11"
    ).arg(
        QString::fromStdString(t->getPersonID()),
        QString::fromStdString(t->getFullName()),
        QString::fromStdString(t->getPhone()),
        QString::fromStdString(t->getAddress()),
        joinStrings(t->getSubjects()),
        QString::fromStdString(t->getDegrees()),
        QString::number(t->getYearsOfExperience()),
        hourlyLabel(t->getRatePerHour()),
        scheduleSummary(t->getAvailability()),
        areaNames(t->getTeachingAreas()).join(", "),
        reason.isEmpty() ? TUTOR_READY : TUTOR_UNAVAILABLE
    );

    info += "\nGiới tính: " + toQ(t->getGender()) + " · Ngày sinh: " + toQ(t->getDateOfBirth());
    if (!t->getTeachingClasses().empty()) info += "\nLớp đang dạy: " + joinStrings(t->getTeachingClasses());
    if (!reason.isEmpty()) info += "\n" + reason;
    info += QString("\nHọc sinh hiện tại: %1/%2").arg(t->getCurrentStudents()).arg(MatchingService::kMaxStudentsPerTutor);
    info += QString::fromUtf8("\nKhối muốn dạy: ") + gradeText(*t);
    QMessageBox::information(this, QString::fromUtf8("Thông tin chi tiết gia sư"), info);
}

// -------------------------------------------------------------
// CRUD DIALOGS: LỚP HỌC
// -------------------------------------------------------------
void MainWindow::onEditClass(TutoringClass* c) {
    if (!c) return;
    auto* student = findStudent(c->getStudentID());
    auto* tutor = findTutor(c->getTutorID());
    if (!student || !tutor) {
        QMessageBox::warning(this, "Lớp học", "Không tìm thấy hồ sơ học sinh hoặc gia sư của lớp.");
        return;
    }
    ClassService service(students, tutors, classes);
    auto free = service.availableSlots(*student, *tutor, c->getClassID());
    TutoringClass proposed = *c;
    if (editClassDetails(proposed, free, false)) {
        refreshAll();
        UiFeedback::notify(this, "Đã cập nhật lớp học.");
    }
}

bool MainWindow::editClassDetails(TutoringClass& candidate, Vector<string> freeSlots,
                                  bool creating) {
    auto* student = findStudent(candidate.getStudentID());
    auto* tutor = findTutor(candidate.getTutorID());
    if (!student || !tutor) return false;
    bool closed = candidate.getStatus() == TutoringClass::COMPLETED;

    QDialog dialog(this);
    dialog.setWindowTitle(creating ? "Xác nhận ghép gia sư" : (closed ? "Chi tiết lớp học" : "Cập nhật lớp học"));
    dialog.setStyleSheet(dialogStyle());
    dialog.setMinimumWidth(510);
    auto* form = new QFormLayout(&dialog);
    form->setContentsMargins(22, 20, 22, 20);
    form->setVerticalSpacing(12);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->addRow(dialogHeader(dialog.windowTitle() + " · " + toQ(candidate.getClassID()), "book-open"));
    form->addRow("Học sinh", label(toQ(student->getFullName()) + " · " + toQ(student->getPersonID()), 13, true));
    form->addRow("Gia sư", label(toQ(tutor->getFullName()) + " · " + toQ(tutor->getPersonID()), 13, true));
    auto* subject = label(classSubject(candidate), 13, true);
    subject->setWordWrap(true);
    form->addRow("Khối và môn", subject);
    auto* address = label(toQ(student->getAddress()) + " · " + toQ(student->getArea()), 12, false, TEXT_SUBTLE);
    address->setWordWrap(true);
    address->setTextFormat(Qt::PlainText);
    form->addRow("Nơi học", address);
    form->addRow("Học phí", label(hourlyLabel(candidate.getRatePerHour()), 13, true, BLUE));

    auto* date = new QDateEdit(&dialog);
    auto created = QDate::fromString(toQ(candidate.getCreatedAt()), "dd/MM/yyyy");
    auto initial = QDate::fromString(toQ(candidate.getStartDate()), "dd/MM/yyyy");
    if (created.isValid()) date->setMinimumDate(qMin(created, initial));
    date->setMaximumDate(QDate(2100, 12, 31));
    date->setObjectName("classDate");
    date->setCalendarPopup(true);
    date->setDisplayFormat("dd/MM/yyyy");
    date->setLocale(QLocale(QLocale::Vietnamese));
    date->setDate(creating ? QDate::currentDate() : initial);
    bool contracted = !creating && ContractService::hasSavedReference("CLASS", candidate.getClassID());
    date->setEnabled(!closed && !contracted);
    if (contracted) date->setToolTip("Ngày bắt đầu được giữ nguyên vì lớp đã có hợp đồng.");
    form->addRow(creating ? "Học từ ngày" : "Ngày bắt đầu", date);

    auto* status = new QComboBox(&dialog);
    status->setObjectName("classStatus");
    status->addItems({CLASS_OPEN, CLASS_COMPLETED});
    status->setCurrentText(toQ(candidate.getStatus()));
    if (creating || closed) {
        status->hide();
        form->addRow("Trạng thái", label(status->currentText(), 13, true, closed ? BLUE : GREEN));
    } else {
        form->addRow("Trạng thái", status);
    }

    if (!closed) {
        auto* hint = label(freeSlots.empty()
            ? QString("Chưa có giờ rảnh chung để đổi lịch.")
            : "Giờ rảnh chung · " + ScheduleEditor::summary(joinStrings(freeSlots)), 12, false, GREEN);
        hint->setWordWrap(true);
        form->addRow(hint);
    }
    auto* schedule = new ScheduleEditor(toQ(candidate.getSchedule()), &dialog);
    schedule->setObjectName("classSchedule");
    schedule->restrictTo(freeSlots);
    if (closed) schedule->setDisabled(true);
    if (closed) {
        form->addRow("Cập nhật lần cuối", label(toQ(candidate.getUpdatedAt()), 13));
    } else if (!creating) {
        auto* hint = label("Khi hoàn thành, lớp được giữ trong lịch sử và hai bên được giải phóng giờ học.", 12, false, TEXT_SUBTLE);
        hint->setWordWrap(true);
        form->addRow(hint);
    }
    form->addRow("Lịch hằng tuần", schedule);
    if (creating) {
        auto* hint = label("", 12, true, TEXT_SUBTLE);
        form->addRow(hint);
        auto showFirstLesson = [=] {
            auto first = ScheduleEditor::firstLesson(schedule->text(), date->date());
            hint->setText("Buổi đầu tiên · " + QLocale(QLocale::Vietnamese).toString(first, "dddd, dd/MM/yyyy"));
        };
        connect(date, &QDateEdit::dateChanged, &dialog, showFirstLesson);
        connect(schedule->preview(), &QLineEdit::textChanged, &dialog, showFirstLesson);
        showFirstLesson();
    }

    auto* actions = new QHBoxLayout;
    actions->setSpacing(8);
    auto* cancel = button(closed ? "Đóng" : "Hủy", false);
    actions->addStretch();
    actions->addWidget(cancel);
    connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    if (!closed) {
        auto* save = button(creating ? "Tạo lớp" : "Cập nhật");
        save->setObjectName("saveClass");
        actions->addWidget(save);
        bool allowEmpty = candidate.getSchedule().empty();
        auto updateSave = [=] {
            save->setEnabled(!schedule->text().isEmpty() || (!creating && allowEmpty));
        };
        connect(schedule->preview(), &QLineEdit::textChanged, &dialog, updateSave);
        updateSave();
        connect(save, &QPushButton::clicked, &dialog, [&, save, schedule, status, date] {
            if (status->currentText() == CLASS_COMPLETED &&
                QMessageBox::question(&dialog, "Hoàn thành lớp",
                    "Lớp sẽ chuyển sang chế độ chỉ xem và giải phóng lịch. Xác nhận hoàn thành?",
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
            candidate.setSchedule(schedule->text().toStdString());
            candidate.setStatus(status->currentText().toStdString());
            auto first = creating ? ScheduleEditor::firstLesson(schedule->text(), date->date()) : date->date();
            candidate.setStartDate(first.toString("dd/MM/yyyy").toStdString());
            candidate.setUpdatedAt(QDate::currentDate().toString("dd/MM/yyyy").toStdString());
            ClassService service(students, tutors, classes);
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
    form->addRow(actions);
    return dialog.exec() == QDialog::Accepted;
}

void MainWindow::onDeleteClass(TutoringClass* c) {
    if (!c) return;
    auto id = c->getClassID();
    if (QMessageBox::question(this, QString::fromUtf8("Xác nhận xóa"),
        QString::fromUtf8("Bạn có chắc muốn xóa lớp %1? Việc này sẽ cập nhật lại "
                          "trạng thái học sinh và số học sinh của gia sư.")
            .arg(toQ(id)),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    string error;
    if (!ClassService(students, tutors, classes).remove(id, error)) {
        QMessageBox::warning(this, QString::fromUtf8("Không thể xóa lớp"), QString::fromStdString(error));
        return;
    }
    currentMatchedStudent = nullptr;
    currentMatchedTutor = nullptr;
    refreshAll();
    UiFeedback::notify(this, QString::fromUtf8("Đã xóa lớp và đồng bộ lại dữ liệu liên quan."));
}

#include "MainWindow.moc"
