#include "ManagementUi.h"
#include "UiFeedback.h"
#include "TextUtils.h"
#include "GradeUtils.h"
#include "TutoringClass.h"

#include <QButtonGroup>
#include <QCompleter>
#include <QStringListModel>
#include <QGraphicsDropShadowEffect>
#include <QGridLayout>
#include <QTimer>
#include <QHeaderView>
#include <QMap>
#include <QPainter>
#include <QResizeEvent>
#include <QRegularExpression>

using namespace std;

namespace ManagementUi {
static QIcon lockActionIcon(bool unlocking, QColor color) {
    QPixmap icon(48, 48);
    icon.fill(Qt::transparent);
    QPainter painter(&icon);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(2, 2);
    painter.setPen(QPen(color, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawRoundedRect(QRectF(4, 10, 16, 11), 2, 2);
    const int left = unlocking ? 14 : 8;
    painter.drawLine(left, 10, left, 7);
    painter.drawArc(QRectF(left, 3, 8, 8), 0, 180 * 16);
    if (!unlocking) painter.drawLine(16, 7, 16, 10);
    painter.drawLine(12, 15, 12, 17);
    return QIcon(icon);
}

QPushButton* profileLockButton(QWidget* parent, bool locked, QString objectName, QString description) {
    auto* lockButton = new QPushButton(parent);
    lockButton->setObjectName(objectName);
    const QString action = locked ? "Mở khóa" : "Khóa";
    UiFeedback::describeAction(lockButton, action + description);
    QColor color(locked ? "#047659" : "#9A4706");
    lockButton->setIcon(lockActionIcon(locked, color));
    lockButton->setIconSize(QSize(18, 18));
    lockButton->setFixedSize(32, 32);
    lockButton->setStyleSheet(QString(
        "QPushButton{background:%1;border:none;border-radius:16px;}"
        "QPushButton:hover{background:%3;} QPushButton:focus{border:1px solid %2;}")
        .arg(locked ? "#E0F8EF" : "#FFF2DC", color.name(), locked ? "#BBF0DE" : "#FFE4B5"));
    return lockButton;
}

QPixmap lucidePixmap(QString name, QColor color, int size) {
    QPixmap source(QString(":/lucide/%1.png").arg(name));
    if (source.isNull()) return {};
    constexpr int scale = 3; // sharp 18–20px icons on high-density displays
    QPixmap icon = source.scaled(size * scale, size * scale, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QPainter painter(&icon);
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(icon.rect(), color);
    painter.end();
    icon.setDevicePixelRatio(scale);
    return icon;
}

void setLucide(QPushButton* button, QString name, QColor color, int size) {
    button->setIcon(QIcon(lucidePixmap(name, color, size)));
    button->setIconSize(QSize(size, size));
}

void setLucide(QLabel* label, QString name, QColor color, int size) {
    label->setPixmap(lucidePixmap(name, color, size));
    label->setAlignment(Qt::AlignCenter);
}

QLabel* lineIcon(QString name, QColor color, int size) {
    auto* icon = new QLabel;
    setLucide(icon, name, color, size);
    icon->setFixedSize(size, size);
    icon->setStyleSheet("background:transparent;border:none;");
    icon->setAttribute(Qt::WA_TransparentForMouseEvents);
    return icon;
}

// Tiêu đề dùng cùng biểu tượng và màu với mục được chọn ở thanh bên.
QLabel* pageIcon(QString name) {
    auto* icon = lineIcon(name, Qt::white, 23);
    icon->setFixedSize(40, 40);
    icon->setStyleSheet("background:qlineargradient(x1:0,y1:0,x2:1,y2:1,"
                        "stop:0 #1478E7,stop:1 #5449DC);border:none;border-radius:11px;");
    return icon;
}

QLabel* label(QString text, int size, bool bold,
              QString color) {
    auto* l = new QLabel(text);
    l->setTextFormat(Qt::PlainText);
    l->setStyleSheet(QString("background:transparent;border:none;color:%1;font-size:%2px;%3")
                     .arg(color).arg(size).arg(bold ? "font-weight:700;" : "font-weight:400;"));
    return l;
}

// Bóng đổ mềm / ánh sáng (glow) cho thẻ và nút, tạo cảm giác "kính" hiện đại
void addGlow(QWidget* w, QColor c, int blur, int dy) {
    auto* e = new QGraphicsDropShadowEffect(w);
    e->setBlurRadius(blur);
    e->setOffset(0, dy);
    e->setColor(c);
    w->setGraphicsEffect(e);
}

QFrame* card(QWidget* parent) {
    auto* f = new QFrame(parent);
    f->setObjectName("appCard");
    f->setStyleSheet("QFrame#appCard{background:qlineargradient(x1:0,y1:0,x2:1,y2:1,"
                    "stop:0 rgba(255,255,255,250),stop:1 rgba(245,246,255,220));"
                    "border:2px solid rgba(255,255,255,245);border-radius:16px;}");
    return f;
}

QWidget* pillBadge(QString text, QString bg, QString fg, bool withDot) {
    auto* container = new QWidget;
    container->setAttribute(Qt::WA_TranslucentBackground, true);
    auto* layout = new QHBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    QString content = withDot ? QString("●  %1").arg(text) : text;
    auto* b = new QLabel(content, container);
    b->setAlignment(Qt::AlignCenter);
    b->setStyleSheet(QString(
        "background:%1; color:%2; border:none; border-radius:10px; padding:4px 10px; "
        "font-size:11px; font-weight:600;").arg(bg, fg));
    layout->addWidget(b);
    return container;
}

AdaptiveTable::AdaptiveTable(int columns, QWidget* parent, QVector<QPair<int, int>> widths)
    : QTableWidget(0, columns, parent), minimumWidths(widths) {}

void AdaptiveTable::resizeEvent(QResizeEvent* event) {
    QTableWidget::resizeEvent(event);
    updateColumns();
}

void AdaptiveTable::paintEvent(QPaintEvent* event) {
    QTableWidget::paintEvent(event);
    if (rowCount()) return;
    QPainter painter(viewport());
    painter.setPen(QColor(TEXT_MUTED));
    painter.drawText(viewport()->rect().adjusted(12, 8, -12, -8), Qt::AlignCenter | Qt::TextWordWrap,
                     "Không có bản ghi phù hợp. Hãy kiểm tra lại bộ lọc.");
}

void AdaptiveTable::setColumnAvailable(int column, bool available) {
    if (available) unavailableColumns.remove(column);
    else unavailableColumns.insert(column);
    updateColumns();
}

void AdaptiveTable::updateColumns() {
    for (auto [column, minimumWidth] : minimumWidths) {
        const bool hide = unavailableColumns.contains(column) || width() < minimumWidth;
        if (isColumnHidden(column) != hide) setColumnHidden(column, hide);
    }
}

void styleTable(QTableWidget* table, QString /*accent*/) {
    table->setAlternatingRowColors(true);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setShowGrid(false);
    table->verticalHeader()->setVisible(false);
    table->setFocusPolicy(Qt::StrongFocus); // keyboard row navigation and accessibility
    table->setStyleSheet(
        "QTableWidget{background:white;alternate-background-color:#FAFBFE;border:none;"
        "color:#334969;font-size:13px;selection-color:#14274B;selection-background-color:#E7EFFF;}"
        "QTableWidget::item{border-bottom:1px solid #EDF1F7;padding:0 6px;}"
        "QTableWidget::item:hover{background:#F1F6FF;}"
        "QTableWidget::item:selected{background:#E6EEFF;color:#14274B;}"
        "QHeaderView{background:white;}"
        "QHeaderView::section{background:qlineargradient(x1:0,y1:0,x2:0,y2:1,"
        "stop:0 #3464ED,stop:1 #163DB1);color:white;border:none;"
        "padding:0 5px;font-size:12px;font-weight:700;}"
        "QHeaderView::section:first{border-top-left-radius:8px;border-bottom-left-radius:8px;}"
        "QHeaderView::section:last{border-top-right-radius:8px;border-bottom-right-radius:8px;}");
    table->horizontalHeader()->setFixedHeight(38);
    table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    table->horizontalHeader()->setStretchLastSection(true);
    table->horizontalHeader()->setMinimumSectionSize(90);
    table->horizontalHeader()->setHighlightSections(false);
    table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    table->verticalHeader()->setDefaultSectionSize(60);
    table->setTextElideMode(Qt::ElideRight);
    table->setWordWrap(false);
    table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    table->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
}

QMap<QTableWidget*, function<void()>>& pagerHooks() {
    static QMap<QTableWidget*, function<void()>> m;
    return m;
}

// Nhảy tới trang chứa một dòng cụ thể (dùng sau khi thêm bản ghi mới).
QMap<QTableWidget*, function<void(int)>>& pagerJumpHooks() {
    static QMap<QTableWidget*, function<void(int)>> m;
    return m;
}

// Co cột vừa khít nội dung (kể cả widget trong ô) để tên không bị cắt chữ.
void fitColumns(QTableWidget* t) {
    if (!t) return;
    for (int r = 0; r < t->rowCount(); ++r) t->setRowHidden(r, false);
    t->resizeColumnsToContents();
    for (int c = 0; c < t->columnCount(); ++c) {
        t->setColumnWidth(c, qBound(90, t->columnWidth(c) + 24, 420));
    }
    auto& hooks = pagerHooks();
    auto it = hooks.find(t);
    if (it != hooks.end()) it.value()();
}

QVector<QPushButton*> statusTabs(QHBoxLayout* row, QComboBox* statusCombo, QStringList names) {
    QVector<QPushButton*> tabs;
    auto* group = new QButtonGroup(statusCombo);
    group->setExclusive(true);
    for (int i = 0; i < names.size(); ++i) {
        auto* b = new QPushButton(names[i]);
        b->setProperty("tabName", names[i]);
        b->setCheckable(true);
        b->setChecked(i == 0);
        b->setCursor(Qt::PointingHandCursor);
        b->setFixedHeight(34);
        b->setStyleSheet(
            "QPushButton{background:rgba(255,255,255,225);color:#304D82;border:1px solid white;"
            "border-radius:8px;padding:0 10px;font-size:12px;font-weight:600;}"
            "QPushButton:hover{background:#E7EEFB;color:#224CC5;}"
            "QPushButton:checked{background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #1365E8,stop:1 #5542DC);"
            "color:white;border:none;}");
        group->addButton(b, i);
        QObject::connect(b, &QPushButton::clicked, statusCombo, [statusCombo, i]() { statusCombo->setCurrentIndex(i); });
        row->addWidget(b);
        tabs.push_back(b);
    }
    QObject::connect(statusCombo, &QComboBox::currentIndexChanged, group, [tabs](int idx) {
        if (idx >= 0 && idx < tabs.size()) tabs[idx]->setChecked(true);
    });
    return tabs;
}

void setTabCounts(QVector<QPushButton*> tabs, QVector<int> counts) {
    for (int i = 0; i < tabs.size() && i < counts.size(); ++i) {
        if (tabs[i]) tabs[i]->setText(tabs[i]->property("tabName").toString() + QString("   %1").arg(counts[i]));
    }
}

// Thanh phân trang: hiển thị N dòng/trang, ẩn các dòng còn lại của bảng
class PagerBar : public QWidget {
    QTableWidget* table;
    QString noun;
    int page = 0;
    int pageSize = 10;
    QLabel* totalLabel = nullptr;
    QComboBox* sizeCombo = nullptr;
    QHBoxLayout* pagesLayout = nullptr;
    QTimer* fitRows = nullptr;

    // Sau khi chia cột, dành đủ chiều cao cho tên, môn và lịch xuống dòng ở trang hiện tại.
    void fitVisibleRows() {
        const int start = page * pageSize;
        const int stop = min(start + pageSize, table->rowCount());
        for (int i = start; i < stop; ++i) {
            int height = table->verticalHeader()->defaultSectionSize();
            for (int col = 0; col < table->columnCount(); ++col) {
                if (table->isColumnHidden(col)) continue;
                auto* cell = table->cellWidget(i, col);
                if (!cell || !cell->hasHeightForWidth()) continue;
                // styleTable đặt đệm 6 px mỗi bên ô, phần này không dùng để vẽ chữ.
                const int width = max(1, table->columnWidth(col) - 12);
                height = max(height, cell->heightForWidth(width) + 10);
            }
            if (height != table->rowHeight(i)) table->setRowHeight(i, height);
        }
    }

public:
    PagerBar(QTableWidget* t, QString nounText, QWidget* parent)
        : QWidget(parent), table(t), noun(nounText) {
        auto* l = new QHBoxLayout(this);
        l->setContentsMargins(0, 5, 0, 0);
        l->setSpacing(10);
        l->addWidget(label(QString::fromUtf8("Hiển thị"), 12, false, TEXT_MUTED));
        sizeCombo = new QComboBox(this);
        sizeCombo->addItems({"5", "10", "20", "50"});
        sizeCombo->setCurrentIndex(1);
        sizeCombo->setFixedSize(64, 32);
        sizeCombo->setStyleSheet(
            "QComboBox { background:white; border:1px solid #D9E1F6; border-radius:8px; padding:0 8px; font-size:12px; }");
        l->addWidget(sizeCombo);
        l->addWidget(label(QString::fromUtf8("/ trang"), 12, false, TEXT_MUTED));
        totalLabel = label("", 12, false, TEXT_SUBTLE);
        l->addSpacing(10);
        l->addWidget(totalLabel);
        l->addStretch();
        pagesLayout = new QHBoxLayout;
        pagesLayout->setSpacing(6);
        l->addLayout(pagesLayout);
        connect(sizeCombo, &QComboBox::currentIndexChanged, this, [this](int) {
            pageSize = sizeCombo->currentText().toInt();
            page = 0;
            refresh();
            table->scrollToTop();
        });
        fitRows = new QTimer(this);
        fitRows->setSingleShot(true);
        connect(fitRows, &QTimer::timeout, this, [this] { fitVisibleRows(); });
        connect(table->horizontalHeader(), &QHeaderView::sectionResized, this, [this] { fitRows->start(0); });
        pagerHooks()[table] = [this]() { refresh(); };
        pagerJumpHooks()[table] = [this](int row) {
            page = row / qMax(1, pageSize);
            refresh();
            if (row == 0) table->scrollToTop();
        };
    }
    ~PagerBar() override {
        pagerHooks().remove(table);
        pagerJumpHooks().remove(table);
    }

    void refresh() {
        fitRows->start(0);
        int rows = table->rowCount();
        int pages = qMax(1, (rows + pageSize - 1) / pageSize);
        if (page >= pages) page = pages - 1;
        if (page < 0) page = 0;
        for (int r = 0; r < rows; ++r) table->setRowHidden(r, r < page * pageSize || r >= (page + 1) * pageSize);
        totalLabel->setText(rows == 0 ? QString::fromUtf8("Không tìm thấy %1 phù hợp.").arg(noun)
                                      : QString::fromUtf8("Tổng cộng %1 %2").arg(rows).arg(noun));

        while (QLayoutItem* it = pagesLayout->takeAt(0)) {
            if (QWidget* w = it->widget()) {
                w->hide();
                w->deleteLater();
            }
            delete it;
        }
        auto addBtn = [this](QString text, int target, bool current, bool enabled) {
            auto* b = new QPushButton(text, this);
            b->setFixedSize(31, 31);
            b->setEnabled(enabled);
            b->setCursor(Qt::PointingHandCursor);
            b->setStyleSheet(current
                ? "QPushButton { background:#2959DA; color:#FFFFFF; border:none; border-radius:8px; font-weight:700; }"
                : "QPushButton { background:white; color:#4A587F; border:1px solid #E1E8F8; border-radius:8px; }"
                  "QPushButton:hover { background:#F1F4FF; } QPushButton:disabled { color:#CBD5F0; }");
            connect(b, &QPushButton::clicked, this, [this, target]() {
                page = target;
                refresh();
                table->clearSelection();
                table->scrollToTop();
            });
            pagesLayout->addWidget(b);
        };
        addBtn(QString::fromUtf8("‹"), page - 1, false, page > 0);
        int from = qMax(0, qMin(page - 2, pages - 5));
        int to = qMin(pages, from + 5);
        for (int i = from; i < to; ++i) addBtn(QString::number(i + 1), i, i == page, true);
        addBtn(QString::fromUtf8("›"), page + 1, false, page < pages - 1);
    }
};

class AdaptiveSearchPanel final : public QFrame {
public:
    QGridLayout* grid = new QGridLayout(this);
    QVector<QWidget*> fields;
    QWidget* actions = nullptr;
    int lastLayout = -1;

    // Gom nhãn và ô nhập thành từng cặp để chúng luôn ở cùng một cột.
    void layoutFields(int width) {
        int count = int(fields.size());
        if (!count || !actions) return;
        const int actionWidth = actions->sizeHint().width() + 12;
        bool inlineActions = width >= 112 * count + actionWidth + 36;
        const int fieldWidth = count == 6 ? 104 : 112;
        int columns = width >= fieldWidth * count + 32 ? count : (count + 1) / 2;
        // Nếu đủ rộng, đặt hai nút vào cuối hàng thứ hai, tránh một hàng trắng.
        bool secondRow = 2 * columns > count && columns < count && width >= 112 * (count - columns) + actionWidth + 36;
        int key = columns * 3 + (inlineActions ? 1 : secondRow ? 2 : 0);
        if (key == lastLayout) return;
        lastLayout = key;
        for (auto* field : fields) grid->removeWidget(field);
        grid->removeWidget(actions);
        for (int i = 0; i < count; ++i) {
            grid->setColumnStretch(i, i < columns ? 1 : 0);
            grid->addWidget(fields[i], i / columns, i % columns);
        }
        if (inlineActions) grid->addWidget(actions, 0, columns, Qt::AlignBottom);
        else if (secondRow) grid->addWidget(actions, 1, count - columns, 1, 2 * columns - count,
                                            Qt::AlignRight | Qt::AlignBottom);
        else grid->addWidget(actions, (count + columns - 1) / columns, 0, 1, columns, Qt::AlignRight);
    }

protected:
    void resizeEvent(QResizeEvent* event) override {
        QFrame::resizeEvent(event);
        layoutFields(width());
    }
};

QFrame* createSearchPanel(QVector<QPair<QString, QWidget*>> fields,
                          function<void()> onSearch,
                          function<void()> onClear) {
    auto* panel = new AdaptiveSearchPanel;
    panel->setObjectName("managementSearchPanel");
    panel->setStyleSheet(
        "QFrame#managementSearchPanel{background:rgba(255,255,255,245);border:1px solid white;border-radius:14px;}"
        "QLineEdit,QComboBox{background:#FFFFFF;color:#14274B;border:1px solid #D6E0EF;"
        "border-radius:8px;padding:0 9px;font-size:13px;}"
        "QLineEdit:hover,QComboBox:hover{border-color:#9FB6DC;}"
        "QLineEdit:focus,QComboBox:focus{border:1px solid #376CE3;background:#F9FBFF;}"
        "QComboBox::drop-down{border:none;width:22px;}");
    panel->grid->setContentsMargins(15, 12, 15, 13);
    panel->grid->setSpacing(10);
    for (auto& field : fields) {
        auto* group = new QWidget(panel);
        auto* column = new QVBoxLayout(group);
        column->setContentsMargins(0, 0, 0, 0);
        column->setSpacing(5);
        auto* title = label(field.first, 12, true, TEXT_SUBTLE);
        title->setBuddy(field.second);
        field.second->setAccessibleName(field.first);
        field.second->setFixedHeight(36);
        field.second->setMinimumWidth(0);
        field.second->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        column->addWidget(title);
        column->addWidget(field.second);
        panel->fields.push_back(group);
    }
    panel->actions = new QWidget(panel);
    auto* actions = new QHBoxLayout(panel->actions);
    actions->setContentsMargins(0, 0, 0, 0);
    actions->setSpacing(8);
    auto* findButton = new QPushButton(QString::fromUtf8("Tìm kiếm"), panel);
    setLucide(findButton, "search", QColor("#FFFFFF"));
    findButton->setObjectName("managementSearchButton");
    findButton->setFixedSize(106, 36);
    findButton->setCursor(Qt::PointingHandCursor);
    findButton->setStyleSheet("QPushButton{background:#008E85;color:white;border:none;border-radius:8px;"
                              "font-size:13px;font-weight:600;}QPushButton:hover{background:#007871;}"
                              "QPushButton:pressed{background:#173F9E;}");
    auto* clearButton = new QPushButton("Xóa bộ lọc", panel);
    clearButton->setObjectName("managementClearButton");
    clearButton->setFixedSize(99, 36);
    setLucide(clearButton, "refresh-cw", QColor(TEXT_SUBTLE), 14);
    clearButton->setCursor(Qt::PointingHandCursor);
    clearButton->setStyleSheet("QPushButton{background:white;color:#485E7B;border:1px solid #D6E0EF;"
                               "border-radius:8px;font-size:12px;font-weight:600;}"
                               "QPushButton:hover{background:#F2F6FF;color:#2959DA;}");
    actions->addWidget(findButton);
    actions->addWidget(clearButton);
    panel->layoutFields(panel->width());
    QObject::connect(findButton, &QPushButton::clicked, panel, onSearch);
    QObject::connect(clearButton, &QPushButton::clicked, panel, onClear);
    for (auto& field : fields) {
        if (auto* edit = qobject_cast<QLineEdit*>(field.second)) {
            QObject::connect(edit, &QLineEdit::returnPressed, findButton, &QPushButton::click);
        }
    }
    return panel;
}

// Giữ ID đã chọn khi danh sách thay đổi sau thao tác thêm/xóa.
void syncIdFilter(QComboBox* box, QStringList ids) {
    if (!box) return;
    QString previous = box->currentData().toString();
    bool blocked = box->blockSignals(true);
    box->clear();
    box->addItem(QString::fromUtf8("Tất cả"), QString());
    for (auto& id : ids) box->addItem(id, id);
    int idx = box->findData(previous);
    box->setCurrentIndex(idx >= 0 ? idx : 0);
    box->blockSignals(blocked);
}

QString classGrade(TutoringClass& item) {
    string grade = item.getGrade();
    if (!GradeUtils::valid(grade)) grade = GradeUtils::fromTitle(item.getSubject());
    return GradeUtils::valid(grade) ? QString::fromStdString(grade) : QString("—");
}

// Bỏ khối trong tên lớp cũ, giữ nguyên dấu tiếng Việt và tên từng môn.
QString classSubjects(TutoringClass& item) {
    static const QRegularExpression prefix(R"(^[0-9]{1,2}\s*-\s*)");
    static const QRegularExpression suffix(R"(\s+(?:lớp|lop|khối|khoi)\s+[0-9]{1,2}$)",
                                           QRegularExpression::CaseInsensitiveOption);
    auto title = QString::fromStdString(item.getSubject()).normalized(QString::NormalizationForm_C).trimmed();
    return title.remove(prefix).remove(suffix).replace(",", ", ").simplified();
}

bool matchesSearch(QString value, QString query) {
    if (query.trimmed().isEmpty()) return true;
    string field = TextUtils::normalize(value.toStdString());
    string key = TextUtils::normalize(query.toStdString());
    return field.find(key) != string::npos;
}

void suggest(QLineEdit* field, QStringList entries) {
    entries.removeDuplicates();
    auto* completer = field->completer();
    if (!completer) {
        completer = new QCompleter(field);
        completer->setModel(new QStringListModel(completer));
        completer->setFilterMode(Qt::MatchContains);
        completer->setCaseSensitivity(Qt::CaseInsensitive);
        field->setCompleter(completer);
    }
    static_cast<QStringListModel*>(completer->model())->setStringList(entries);
}

QLineEdit* searchField(QString placeholder) {
    auto* edit = new QLineEdit;
    edit->setPlaceholderText(placeholder);
    edit->setClearButtonEnabled(true);
    return edit;
}

void applyBanner(QFrame* f, QString, QString) {
    f->setObjectName("pageBanner");
    f->setStyleSheet("QFrame#pageBanner{background:transparent;border:none;}");
}

void styleBannerButton(QPushButton* b) {
    b->setFixedHeight(40);
    b->setCursor(Qt::PointingHandCursor);
    b->setStyleSheet(
        "QPushButton{background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #1768EE,stop:1 #6241DF);"
        "color:white;border:none;border-radius:10px;"
        "padding:0 17px;font-size:13px;font-weight:600;}"
        "QPushButton:hover{background:#2049B8;}"
        "QPushButton:pressed{background:#193B9E;}"
        "QPushButton:disabled{background:#E1E7F1;color:#7889A6;}");
}

QFrame* infoTileWithLabel(QString titleText, QLabel*& valLabelOut, QString initialValue, QString color) {
    auto* f = card();
    QColor accent(color);
    f->setStyleSheet(QString("QFrame#appCard{background:qlineargradient(x1:0,y1:0,x2:1,y2:1,"
                            "stop:0 #FFFFFF,stop:1 %1);border:1px solid white;border-radius:14px;}")
                     .arg(QColor::fromRgbF(0.9 + accent.redF() * 0.1,
                                           0.9 + accent.greenF() * 0.1,
                                           0.9 + accent.blueF() * 0.1).name()));
    if (!initialValue.contains("đ")) f->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto* layout = new QVBoxLayout(f);
    layout->setContentsMargins(11, 9, 11, 9);
    layout->setSpacing(3);
    auto* heading = new QHBoxLayout;
    heading->setSpacing(6);
    auto* dot = new QLabel(f);
    dot->setFixedSize(7, 7);
    dot->setStyleSheet(QString("background:%1;border-radius:3px;").arg(color));
    heading->addWidget(dot);
    auto* title = label(titleText, 12, false, TEXT_SUBTLE);
    title->setWordWrap(true);
    heading->addWidget(title, 1);
    layout->addLayout(heading);
    valLabelOut = label(initialValue, initialValue.contains("đ") ? 17 : 21, true, accent.darker(145).name());
    valLabelOut->setAccessibleName(titleText);
    layout->addWidget(valLabelOut);
    return f;
}

QWidget* pager(QTableWidget* table, QString noun, QWidget* parent) {
    return new PagerBar(table, noun, parent);
}

void jumpToRow(QTableWidget* table, int row) {
    auto it = pagerJumpHooks().find(table);
    if (it != pagerJumpHooks().end()) it.value()(row);
}
}  // namespace ManagementUi
