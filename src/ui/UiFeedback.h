#pragma once

#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QTimer>
#include <QWidget>

// Lightweight, non-modal feedback. Critical data errors and destructive
// confirmations deliberately remain modal QMessageBoxes.
namespace UiFeedback {
inline void notify(QWidget* origin, QString message, bool success = true) {
    if (!origin) return;
    QWidget* host = origin->window();
    if (!host) return;
    auto* toast = host->findChild<QLabel*>(QStringLiteral("tutorfFeedbackToast"),
                                           Qt::FindDirectChildrenOnly);
    if (!toast) {
        toast = new QLabel(host);
        toast->setObjectName(QStringLiteral("tutorfFeedbackToast"));
        toast->setAttribute(Qt::WA_TransparentForMouseEvents);
        toast->setTextFormat(Qt::PlainText);
        toast->setWordWrap(true);
        toast->setAlignment(Qt::AlignCenter);
    }
    toast->setText(message);
    toast->setAccessibleName(message);
    toast->setStyleSheet(success
        ? QStringLiteral("QLabel#tutorfFeedbackToast {background:#E5F7EE;color:#166347;"
                         "border:1px solid #A8E1C5;border-radius:9px;padding:10px 16px;"
                         "font-size:12px;font-weight:600;}")
        : QStringLiteral("QLabel#tutorfFeedbackToast {background:#FFF1F0;color:#A92B33;"
                         "border:1px solid #F2BAC0;border-radius:9px;padding:10px 16px;"
                         "font-size:12px;font-weight:600;}"));
    int width = qMin(420, qMax(250, host->width() - 48));
    toast->setFixedWidth(width);
    toast->setFixedHeight(qMax(42, toast->heightForWidth(width)));
    toast->move(qMax(12, host->width() - toast->width() - 24),
                qMax(12, host->height() - toast->height() - 24));
    toast->show();
    toast->raise();
    int serial = toast->property("toastSerial").toInt() + 1;
    toast->setProperty("toastSerial", serial);
    QPointer<QLabel> safeToast(toast);
    QTimer::singleShot(3500, toast, [safeToast, serial]() {
        if (safeToast && safeToast->property("toastSerial").toInt() == serial)
            safeToast->hide();
    });
}

inline void describeAction(QPushButton* button, QString description) {
    if (!button) return;
    button->setAccessibleName(description);
    button->setCursor(Qt::PointingHandCursor);
}
} // namespace UiFeedback
