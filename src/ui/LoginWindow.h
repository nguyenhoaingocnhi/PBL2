#ifndef LOGINWINDOW_H
#define LOGINWINDOW_H

#include <QCheckBox>
#include <QFont>
#include <QLabel>
#include <QLineEdit>
#include <QPixmap>
#include <QToolButton>
#include <QVector>
#include <QWidget>

class LoginWindow : public QWidget {
    Q_OBJECT
public:
    explicit LoginWindow(QWidget* parent = nullptr);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private slots:
    void onLoginClicked();
    void togglePasswordVisibility();

private:
    struct Slot {
        QWidget* widget;
        QRect rect;
        int fontSize;
        QFont::Weight weight;
    };

    QLineEdit* usernameEdit;
    QLineEdit* passwordEdit;
    QCheckBox* rememberCheck;
    QToolButton* eyeButton;
    QLabel* usernameError;
    QLabel* passwordError;
    QLabel* generalError;

    QPixmap background;
    QVector<Slot> layoutItems;
    qreal scale = 1.0;
    QPointF origin;

    void addSlot(QWidget* widget, QRect rect, int fontSize = 0, QFont::Weight weight = QFont::Normal);
    QLabel* addText(QString text, QString color, QRect rect, int fontSize, QFont::Weight weight = QFont::Normal);
    void addIcon(QPixmap icon, QRect rect);
    void applyLayout();
    void updateEyeButton();
    void setError(QLineEdit* field, QLabel* label, QString message);
};

#endif
