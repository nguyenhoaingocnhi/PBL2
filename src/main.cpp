#include "ui/LoginWindow.h"

#include <QApplication>
#include <QComboBox>
#include <QAbstractSpinBox>
#include <QEvent>
#include <QFile>
#include <QTextStream>
#include <QLockFile>
#include <QMessageBox>
#include <QDir>
#include <QCoreApplication>
#include <QStringList>

namespace {
// Chặn cả chú thích do Qt tự tạo cho điều khiển và nội dung bị cắt.
class ToolTipFilter final : public QObject {
    bool eventFilter(QObject* target, QEvent* event) override {
        // Cuộn trang không được âm thầm thay đổi khối, ngày sinh, giờ hay số tiền.
        if (event->type() == QEvent::Wheel &&
            (qobject_cast<QComboBox*>(target) || qobject_cast<QAbstractSpinBox*>(target))) {
            event->ignore();
            return true;
        }
        if (event->type() != QEvent::ToolTip) return false;
        event->accept();
        return true;
    }
};
} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    ToolTipFilter toolTipFilter;
    app.installEventFilter(&toolTipFilter);
    QCoreApplication::setOrganizationName("TutorFlow");
    QCoreApplication::setApplicationName("TutorFlowPBL2");

    // Ưu tiên dữ liệu đi kèm chương trình khi chạy từ một thư mục khác.
    QDir appDir(QCoreApplication::applicationDirPath());
    QStringList folders = {appDir.absoluteFilePath(".."), appDir.absolutePath(),
                           QDir::currentPath(), appDir.absoluteFilePath("../..")};
    bool ready = false;
    for (auto& folder : folders) {
        QDir project(folder);
        if (project.exists("data/admin.txt") && QDir::setCurrent(project.absolutePath())) {
            ready = true;
            break;
        }
    }
    if (!ready) {
        QMessageBox::critical(nullptr, "TutorFlow", "Không tìm thấy data/admin.txt. Vui lòng kiểm tra thư mục dự án.");
        return 1;
    }

    // Mỗi phiên giữ một bản dữ liệu trong bộ nhớ. Không cho hai phiên ghi đè nhau.
    QLockFile lock(QDir("data").absoluteFilePath(".tutorflow.lock"));
    lock.setStaleLockTime(0);
    if (!lock.tryLock()) {
        QString error = lock.error() == QLockFile::LockFailedError
            ? "TutorFlow đang mở với bộ dữ liệu này. Vui lòng dùng cửa sổ đang mở."
            : "Không thể khóa dữ liệu. Vui lòng kiểm tra quyền ghi thư mục data.";
        QMessageBox::warning(nullptr, "TutorFlow", error);
        return 1;
    }

    QFile styleFile("assets/styles/app.qss");
    if (styleFile.open(QFile::ReadOnly | QFile::Text)) {
        QTextStream stream(&styleFile);
        app.setStyleSheet(stream.readAll());
    }

    LoginWindow loginWindow;
    loginWindow.show();

    return app.exec();
}
