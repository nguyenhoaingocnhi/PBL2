#include "LoginWindow.h"

#include "FileManager.h"
#include "MainWindow.h"
#include "ManagementUi.h"

#include <QPainter>
#include <QPushButton>
#include <QResizeEvent>
#include <QScreen>
#include <QSettings>
#include <QStyle>

using namespace ManagementUi;

namespace {
// Dùng chung hệ tọa độ với hình minh họa khi thay đổi kích thước cửa sổ.
constexpr int designWidth = 1100;
constexpr int designHeight = 694;

class RememberCheckBox final : public QCheckBox {
public:
    using QCheckBox::QCheckBox;

protected:
    bool hitButton(const QPoint& point) const override {
        return rect().contains(point);
    }
};

QPixmap lockIcon() {
    QPixmap icon(60, 60);
    icon.fill(Qt::transparent);
    QPainter painter(&icon);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(3, 3);
    painter.setPen(QPen(QColor("#595BDB"), 1.6, Qt::SolidLine, Qt::RoundCap));
    painter.drawRoundedRect(QRectF(3, 8, 14, 10), 2, 2);
    painter.drawArc(QRectF(6, 1.5, 8, 8), 0, 180 * 16);
    painter.drawLine(QPointF(6, 5.5), QPointF(6, 8));
    painter.drawLine(QPointF(14, 5.5), QPointF(14, 8));
    painter.drawLine(QPointF(10, 12), QPointF(10, 14));
    return icon;
}

} // namespace

LoginWindow::LoginWindow(QWidget* parent) : QWidget(parent) {
    setWindowTitle("TutorFlow | Đăng nhập");
    const auto available = screen()->availableGeometry().size() - QSize(32, 64);
    const QSize design(designWidth, designHeight);
    setMinimumSize(QSize(800, 505).boundedTo(available));
    resize(design.scaled(design.boundedTo(available), Qt::KeepAspectRatio));

    background.load(":/login/login_bg.png");
    addIcon(lucidePixmap("graduation-cap", "#FFFFFF", 36), {108, 64, 36, 36});
    addText("Tutor<span style='color:#6244EC'>Flow</span>", "#121A54", {167, 54, 300, 54}, 35, QFont::Bold);
    addText("Quản lý gia sư", "#121A54", {96, 147, 422, 58}, 43, QFont::Bold);
    addText("và học sinh", "#5040E5", {96, 200, 422, 58}, 43, QFont::Bold);
    addText("Ghép lớp, xếp lịch và theo dõi hợp đồng.", "#4C608E", {99, 270, 434, 32}, 17);

    // Biểu mẫu đăng nhập dành cho quản trị viên.
    addText("Đăng nhập", "#121A54", {607, 117, 398, 58}, 36, QFont::Bold);
    addIcon(lucidePixmap("sparkles", "#9162EF", 28), {805, 130, 28, 28});
    addText("Dành cho quản trị viên trung tâm", "#586B89", {609, 175, 398, 30}, 16);

    usernameEdit = new QLineEdit(this);
    usernameEdit->setObjectName("adminUsername");
    usernameEdit->setPlaceholderText("Nhập tên tài khoản");
    usernameEdit->setAccessibleName("Tài khoản");
    addText("Tài khoản", "#20285C", {609, 238, 395, 25}, 15, QFont::DemiBold);
    addSlot(usernameEdit, {609, 270, 388, 51}, 16);
    addIcon(lucidePixmap("user-round", "#595BDB", 20), {625, 285, 20, 20});
    usernameError = addText("", "#BE2347", {610, 321, 387, 24}, 13);

    passwordEdit = new QLineEdit(this);
    passwordEdit->setObjectName("adminPassword");
    passwordEdit->setPlaceholderText("Nhập mật khẩu");
    passwordEdit->setAccessibleName("Mật khẩu");
    passwordEdit->setEchoMode(QLineEdit::Password);
    addText("Mật khẩu", "#20285C", {609, 345, 395, 25}, 15, QFont::DemiBold);
    addSlot(passwordEdit, {609, 377, 388, 51}, 16);
    addIcon(lockIcon(), {625, 392, 20, 20});
    passwordError = addText("", "#BE2347", {610, 428, 387, 24}, 13);

    eyeButton = new QToolButton(this);
    eyeButton->setAutoRaise(true);
    eyeButton->setCursor(Qt::PointingHandCursor);
    eyeButton->setFocusPolicy(Qt::StrongFocus);
    eyeButton->setStyleSheet("QToolButton { border:none; background:transparent; border-radius:6px; }"
                             "QToolButton:hover, QToolButton:focus { background:#E9F1FF; }");
    addSlot(eyeButton, {950, 383, 39, 39});
    updateEyeButton();
    connect(eyeButton, &QToolButton::clicked, this, &LoginWindow::togglePasswordVisibility);

    rememberCheck = new RememberCheckBox(this);
    rememberCheck->setObjectName("rememberAccount");
    rememberCheck->setText("Ghi nhớ tài khoản");
    rememberCheck->setAccessibleDescription("Chỉ lưu tên đăng nhập trên máy này.");
    rememberCheck->setFocusPolicy(Qt::StrongFocus);
    rememberCheck->setCursor(Qt::PointingHandCursor);
    addSlot(rememberCheck, {609, 451, 388, 38}, 15);
    QString rememberedUser = QSettings().value("login/username").toString();
    usernameEdit->setText(rememberedUser);
    rememberCheck->setChecked(!rememberedUser.isEmpty());
    connect(rememberCheck, &QCheckBox::toggled, this, [](bool checked) {
        if (!checked) QSettings().remove("login/username");
    });

    auto* login = new QPushButton("Đăng nhập", this);
    login->setObjectName("adminLogin");
    login->setCursor(Qt::PointingHandCursor);
    login->setStyleSheet(
        "QPushButton { color:white; border:0; border-radius:12px;"
        " background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #2566EE,stop:0.55 #6545EF,stop:1 #A441E9); }"
        "QPushButton:focus { border:2px solid #BBAAFF; }"
        "QPushButton:hover { background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #1854DC,stop:1 #8932DF); }"
        "QPushButton:pressed { background:#4D39D9; }");
    addSlot(login, {609, 513, 388, 54}, 17, QFont::DemiBold);
    generalError = addText("", "#BE2347", {598, 577, 410, 45}, 14);
    generalError->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    generalError->setWordWrap(true);

    setTabOrder(usernameEdit, passwordEdit);
    setTabOrder(passwordEdit, eyeButton);
    setTabOrder(eyeButton, rememberCheck);
    setTabOrder(rememberCheck, login);
    connect(login, &QPushButton::clicked, this, &LoginWindow::onLoginClicked);
    connect(passwordEdit, &QLineEdit::returnPressed, this, &LoginWindow::onLoginClicked);
    connect(usernameEdit, &QLineEdit::returnPressed, this, [this] { passwordEdit->setFocus(); });
    connect(usernameEdit, &QLineEdit::textChanged, this, [this] {
        setError(usernameEdit, usernameError, "");
        generalError->clear();
    });
    connect(passwordEdit, &QLineEdit::textChanged, this, [this] {
        setError(passwordEdit, passwordError, "");
        generalError->clear();
    });
    applyLayout();
    if (rememberCheck->isChecked()) passwordEdit->setFocus();
    else usernameEdit->setFocus();
}

void LoginWindow::addSlot(QWidget* widget, QRect rect, int fontSize, QFont::Weight weight) {
    layoutItems.push_back({widget, rect, fontSize, weight});
}

QLabel* LoginWindow::addText(QString text, QString color, QRect rect, int fontSize, QFont::Weight weight) {
    auto* label = new QLabel(text, this);
    label->setStyleSheet("background:transparent; color:" + color + "; border:none;");
    label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    label->setAttribute(Qt::WA_TransparentForMouseEvents);
    addSlot(label, rect, fontSize, weight);
    return label;
}

void LoginWindow::addIcon(QPixmap icon, QRect rect) {
    auto* label = new QLabel(this);
    label->setScaledContents(true);
    label->setAttribute(Qt::WA_TransparentForMouseEvents);
    label->setPixmap(icon);
    addSlot(label, rect);
}

void LoginWindow::applyLayout() {
    scale = qMin(1.35, qMin(qreal(width()) / designWidth, qreal(height()) / designHeight));
    origin = QPointF((width() - designWidth * scale) / 2, (height() - designHeight * scale) / 2);
    for (auto& item : layoutItems) {
        QRect r = item.rect;
        item.widget->setGeometry(qRound(origin.x() + r.x() * scale), qRound(origin.y() + r.y() * scale),
                                 qRound(r.width() * scale), qRound(r.height() * scale));
        if (item.fontSize > 0) {
            QFont font("Segoe UI");
            font.setWeight(item.weight);
            font.setPixelSize(qMax(12, qRound(item.fontSize * scale)));
            item.widget->setFont(font);
        }
    }

    QString style = QString(
        "QLineEdit { color:#102449; background:#FFFFFF; border:1px solid #CBD4F2; border-radius:%1px;"
        " padding:0; selection-background-color:#CCDFFF; selection-color:#102449; }"
        "QLineEdit:hover { border-color:#91AFE6; }"
        "QLineEdit:focus { border:2px solid #6A59F7; }"
        "QLineEdit[invalid=\"true\"] { border:2px solid #D13455; background:#FFF6F8; }")
        .arg(qRound(10 * scale));
    for (auto* field : {usernameEdit, passwordEdit}) {
        field->setStyleSheet(style);
        field->setTextMargins(qRound(46 * scale), 0, qRound((field == passwordEdit ? 50 : 13) * scale), 0);
        auto palette = field->palette();
        palette.setColor(QPalette::PlaceholderText, QColor("#73849F"));
        field->setPalette(palette);
    }
    int iconSize = qRound(20 * scale);
    eyeButton->setIconSize(QSize(iconSize, iconSize));

    int box = qMax(15, qRound(18 * scale));
    rememberCheck->setStyleSheet(QString(
        "QCheckBox { color:#323D71; background:transparent; spacing:%1px; }"
        "QCheckBox::indicator { width:%2px; height:%2px; border-radius:5px; border:1px solid #A7B9D4; background:white; }"
        "QCheckBox::indicator:unchecked:hover, QCheckBox::indicator:unchecked:focus { border-color:#5F4BF1; }"
        "QCheckBox::indicator:checked { background:#5F4BF1; border-color:#5F4BF1; image:url(:/login/check.png); }"
        "QCheckBox::indicator:checked:focus { border-color:#142D66; }")
        .arg(qRound(10 * scale)).arg(box));
    update();
}

void LoginWindow::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    applyLayout();
}

void LoginWindow::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    p.fillRect(rect(), QColor("#F1F2FF"));
    p.drawPixmap(rect(), background);
    p.translate(origin);
    p.scale(scale, scale);
    p.setPen(Qt::NoPen);

    QLinearGradient logo(99, 55, 153, 109);
    logo.setColorAt(0, QColor("#229BFF"));
    logo.setColorAt(1, QColor("#7036EE"));
    p.setBrush(logo);
    p.drawRoundedRect(QRectF(99, 55, 54, 54), 17, 17);

    QRectF card(562, 75, 482, 550);
    for (int i = 20; i > 0; --i) {
        qreal spread = i * 1.6;
        p.setBrush(QColor(59, 46, 180, 3));
        p.drawRoundedRect(card.adjusted(-spread, 10 - spread, spread, 10 + spread),
                          28 + spread, 28 + spread);
    }
    p.setBrush(Qt::white);
    p.setPen(QPen(QColor("#EBE8FF"), 1));
    p.drawRoundedRect(card, 28, 28);
}

void LoginWindow::updateEyeButton() {
    bool hidden = passwordEdit->echoMode() == QLineEdit::Password;
    QString action = hidden ? "Hiện mật khẩu" : "Ẩn mật khẩu";
    eyeButton->setAccessibleName(action);
    auto eye = lucidePixmap("eye", "#595BDB", 24);
    if (!hidden) {
        QPainter p(&eye);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor("#595BDB"), 2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(3, 3, 21, 21);
    }
    eyeButton->setIcon(QIcon(eye));
}

void LoginWindow::togglePasswordVisibility() {
    bool hidden = passwordEdit->echoMode() == QLineEdit::Password;
    passwordEdit->setEchoMode(hidden ? QLineEdit::Normal : QLineEdit::Password);
    updateEyeButton();
    passwordEdit->setFocus();
}

void LoginWindow::setError(QLineEdit* field, QLabel* label, QString message) {
    label->setText(message);
    bool invalid = !message.isEmpty();
    if (field->property("invalid").toBool() == invalid) return;
    field->setProperty("invalid", invalid);
    field->style()->unpolish(field);
    field->style()->polish(field);
    field->update();
}

void LoginWindow::onLoginClicked() {
    if (!isEnabled()) return;
    QString username = usernameEdit->text().trimmed();
    QString password = passwordEdit->text();
    setError(usernameEdit, usernameError, username.isEmpty() ? "Vui lòng nhập tài khoản." : "");
    setError(passwordEdit, passwordError, password.isEmpty() ? "Vui lòng nhập mật khẩu." : "");
    if (username.isEmpty() || password.isEmpty()) {
        (username.isEmpty() ? usernameEdit : passwordEdit)->setFocus();
        return;
    }
    if (!FileManager::validateAdminLogin(username.toStdString(), password.toStdString())) {
        generalError->setText("Tên đăng nhập hoặc mật khẩu không chính xác.");
        passwordEdit->setFocus();
        passwordEdit->selectAll();
        return;
    }
    if (rememberCheck->isChecked()) {
        QSettings settings;
        settings.setValue("login/username", username);
    }
    setEnabled(false);
    passwordEdit->clear();
    auto* mainWindow = new MainWindow(nullptr, username);
    mainWindow->setAttribute(Qt::WA_DeleteOnClose);
    mainWindow->show();
    close();
}
