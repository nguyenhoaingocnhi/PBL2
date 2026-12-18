#pragma once

#include <QColor>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVector>
#include <functional>

using namespace std;

class TutoringClass;

// Thành phần dùng chung cho các màn hình quản lý.
namespace ManagementUi {
inline const QString TEXT_MAIN = "#14274B";
inline const QString TEXT_MUTED = "#60728D";
inline const QString TEXT_SUBTLE = "#485E7B";
inline const QString BLUE = "#2959DA";

QLabel* lineIcon(QString name, QColor color, int size = 20);
QLabel* pageIcon(QString name);
QPixmap lucidePixmap(QString name, QColor color, int size = 18);
void setLucide(QPushButton* button, QString name, QColor color, int size = 18);
void setLucide(QLabel* label, QString name, QColor color, int size = 18);
QLabel* label(QString text, int size = 13, bool bold = false, QString color = TEXT_MAIN);
void addGlow(QWidget* w, QColor c, int blur = 28, int dy = 8);
QFrame* card(QWidget* parent = nullptr);
QWidget* pillBadge(QString text, QString bg, QString fg, bool withDot = false);
void applyBanner(QFrame* frame, QString first, QString second);
void styleBannerButton(QPushButton* button);
QFrame* infoTileWithLabel(QString title, QLabel*& value, QString initial = "0",
                          QString color = BLUE);
QFrame* createSearchPanel(QVector<QPair<QString, QWidget*>> fields,
                          function<void()> onSearch, function<void()> onClear);
void suggest(QLineEdit* field, QStringList entries);
QLineEdit* searchField(QString placeholder);
void syncIdFilter(QComboBox* box, QStringList ids);
QString classSubject(TutoringClass& lesson);
bool matchesSearch(QString value, QString query);
QVector<QPushButton*> statusTabs(QHBoxLayout* row, QComboBox* combo, QStringList names);
void setTabCounts(QVector<QPushButton*> tabs, QVector<int> counts);
// Cột phụ vẫn xem được trong hộp thoại chi tiết khi cửa sổ hẹp.
class AdaptiveTable : public QTableWidget {
    QVector<QPair<int, int>> minimumWidths;

public:
    AdaptiveTable(int columns, QWidget* parent, QVector<QPair<int, int>> widths);

protected:
    void resizeEvent(QResizeEvent* event) override;
};

void styleTable(QTableWidget* table, QString accent = BLUE);
void fitColumns(QTableWidget* table);
QWidget* pager(QTableWidget* table, QString noun, QWidget* parent);
void jumpToRow(QTableWidget* table, int row);
}
