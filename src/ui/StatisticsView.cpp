#include "StatisticsView.h"

#include "ClassService.h"
#include "ContractPage.h"
#include "ManagementUi.h"
#include "Student.h"
#include "SubjectCounts.h"
#include "Tutor.h"
#include "TutoringClass.h"

#include <QDate>
#include <QGridLayout>
#include <QPainterPath>
#include <QLocale>
#include <QPainter>
#include <QScrollArea>
#include <QVBoxLayout>
#include <algorithm>
#include <numeric>

using namespace std;

using namespace ManagementUi;

namespace {
const QString royal = "#315DF4";
const QString violet = "#8245F4";
const QString green = "#00A98E";
const QString amber = "#F18319";
const QString cyan = "#10BCEB";
const QString pink = "#EF51A1";

QString money(qint64 value) {
    return QLocale(QLocale::Vietnamese).toString(value) + " đ";
}

// Chia đều chiều rộng, tự xuống hàng khi thu nhỏ cửa sổ.
class PanelRow final : public QWidget {
    QGridLayout* grid_ = new QGridLayout(this);
    QList<QWidget*> panels_;
    int columns_ = 0;

    void reflow() {
        int count = static_cast<int>(panels_.size());
        int columns = count == 4 ? (width() >= 884 ? 4 : width() >= 458 ? 2 : 1)
                          : count == 3 ? (width() >= 765 ? 3 : 1)
                                       : (width() >= 760 ? 2 : 1);
        if (columns == columns_) return;
        columns_ = columns;
        for (auto* panel : panels_) grid_->removeWidget(panel);
        for (int i = 0; i < count; ++i) {
            grid_->setColumnStretch(i, i < columns ? 1 : 0);
            grid_->addWidget(panels_[i], i / columns, i % columns);
        }
    }

    void resizeEvent(QResizeEvent* event) override {
        QWidget::resizeEvent(event);
        reflow();
    }
public:
    explicit PanelRow(QList<QWidget*> panels, QSizePolicy::Policy widthPolicy = QSizePolicy::Ignored) {
        panels_.swap(panels);
        grid_->setContentsMargins(0, 0, 0, 0);
        grid_->setSpacing(14);
        for (auto* panel : panels_) panel->setSizePolicy(widthPolicy, QSizePolicy::Preferred);
        reflow();
    }
};

QVBoxLayout* panelBody(QFrame* frame, QString title, QString icon, QColor accent) {
    frame->setObjectName("statsCard");
    frame->setStyleSheet("QFrame#statsCard { background:rgba(255,255,255,231); "
                         "border:1px solid white; border-radius:17px; }");
    auto* layout = new QVBoxLayout(frame);
    layout->setContentsMargins(16, 12, 16, 14);
    layout->setSpacing(7);
    auto* row = new QHBoxLayout;
    row->setSpacing(9);
    auto* emblem = new QLabel;
    emblem->setFixedSize(30, 30);
    emblem->setStyleSheet(QString("border:none;border-radius:10px;background:rgba(%1,%2,%3,30);")
                          .arg(accent.red()).arg(accent.green()).arg(accent.blue()));
    setLucide(emblem, icon, accent.darker(112), 18);
    auto* heading = label(title, 15, true, TEXT_MAIN);
    heading->setWordWrap(true);
    row->addWidget(emblem);
    row->addWidget(heading, 1);
    layout->addLayout(row);
    return layout;
}

struct Status {
    QString name, color;
    bool hideWhenEmpty = false;
};

class Ring final : public QWidget {
    QVector<QColor> colors_;
    QVector<int> counts_;
    int total_ = 0;
public:
    explicit Ring(const QVector<Status>& states) {
        for (const auto& state : states) colors_.append(QColor(state.color));
        setFixedHeight(110);
    }
    void setCounts(const QVector<int>& counts, int total) {
        counts_ = counts;
        total_ = total;
        update();
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        auto center = QRectF(rect()).center();
        QRectF circle(center.x() - 45, center.y() - 45, 90, 90);
        if (!total_) {
            p.setPen(QPen(QColor("#E8EDF6"), 12));
            p.drawEllipse(circle);
        }
        // Tính góc theo số lượng gốc để các nhóm nhỏ vẫn có phần trên vòng tròn.
        constexpr int fullCircle = 360 * 16;
        int sum = 0, start = 0;
        for (int i = 0; i < counts_.size(); ++i) {
            if (!counts_[i]) continue;
            sum += counts_[i];
            int end = qRound(double(fullCircle) * sum / total_);
            int angle = end - start;
            QLinearGradient fill(circle.topLeft(), circle.bottomRight());
            fill.setColorAt(0, colors_[i].lighter(135));
            fill.setColorAt(1, colors_[i].darker(110));
            p.setPen(QPen(fill, 12, Qt::SolidLine, Qt::FlatCap));
            if (counts_[i] == total_) {
                p.drawEllipse(circle);
            } else {
                int gap = min(24, angle / 4);
                p.drawArc(circle, 90 * 16 - start - gap, -(angle - 2 * gap));
            }
            start = end;
        }
        QFont text = font();
        text.setPixelSize(11);
        p.setFont(text);
        p.setPen(QColor(TEXT_SUBTLE));
        p.drawText(rect().adjusted(0, 0, 0, -27), Qt::AlignCenter, "Tổng số");
        auto value = QString::number(total_);
        text.setBold(true);
        text.setPixelSize(value.size() > 4 ? 16 : 24);
        p.setFont(text);
        p.setPen(QColor(TEXT_MAIN));
        p.drawText(rect().adjusted(0, 19, 0, 0), Qt::AlignCenter, value);
    }
};

struct Category {
    QString name;
    qint64 value;
};

} // namespace

class StatisticsView::StateCard final : public QFrame {
    struct Row {
        QWidget* line;
        QLabel* count;
        bool hideWhenEmpty;
    };
    Ring* ring_;
    QVector<Row> rows_;
    QLabel* empty_;

public:
    StateCard(QString title, QString icon, const QVector<Status>& states) {
        auto* body = panelBody(this, title, icon, states.first().color);
        ring_ = new Ring(states);
        ring_->setAccessibleName(title);
        body->addWidget(ring_);
        empty_ = label("Chưa thể đọc số liệu hợp đồng.", 13, false, TEXT_SUBTLE);
        empty_->setWordWrap(true);
        empty_->setAlignment(Qt::AlignCenter);
        empty_->setMinimumHeight(110);
        empty_->hide();
        body->addWidget(empty_);
        for (const auto& state : states) {
            auto* row = new QWidget;
            auto* line = new QHBoxLayout(row);
            line->setContentsMargins(0, 0, 0, 0);
            line->setSpacing(7);
            auto* dot = new QWidget;
            dot->setFixedSize(9, 9);
            dot->setStyleSheet("background:" + state.color + ";border-radius:4px;");
            line->addWidget(dot);
            auto* caption = label(state.name, 13, false, TEXT_SUBTLE);
            caption->setWordWrap(true);
            line->addWidget(caption, 1);
            auto* count = label("0", 13, true);
            line->addWidget(count);
            body->addWidget(row);
            rows_.push_back({row, count, state.hideWhenEmpty});
        }
        body->addStretch();
    }

    void setUnavailable() {
        ring_->hide();
        for (const auto& row : rows_) row.line->hide();
        empty_->show();
    }

    void setCounts(const QVector<int>& counts) {
        empty_->hide();
        ring_->show();
        Q_ASSERT(counts.size() == rows_.size());
        const int total = accumulate(counts.begin(), counts.end(), 0);
        ring_->setCounts(counts, total);
        ring_->setAccessibleDescription(total ? QString("Tổng số %1").arg(total) : "Chưa có dữ liệu");

        // Chia phần trăm còn dư cho các nhóm có phần lẻ lớn nhất để tổng luôn bằng 100%.
        QVector<int> shares(counts.size()), remainders(counts.size());
        if (total) {
            int remaining = 100;
            for (int i = 0; i < counts.size(); ++i) {
                shares[i] = 100LL * counts[i] / total;
                remainders[i] = 100LL * counts[i] % total;
                remaining -= shares[i];
            }
            while (remaining-- > 0) {
                auto largest = max_element(remainders.begin(), remainders.end());
                ++shares[largest - remainders.begin()];
                *largest = -1;
            }
        }
        for (int i = 0; i < rows_.size(); ++i) {
            const auto& row = rows_[i];
            row.line->setVisible(!row.hideWhenEmpty || counts[i] > 0);
            row.count->setText(total ? QString("%1  ·  %2%").arg(counts[i]).arg(shares[i]) : QString("0   ·   —"));
        }
    }
};

// Cùng thang đo cho số học sinh và gia sư theo môn.
class StatisticsView::Bars final : public QFrame {
    class Track final : public QWidget {
        QColor color_;
        double fraction_ = 0;
    public:
        explicit Track(QColor color) : color_(color) {
            setMinimumHeight(8);
            setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        }
        void setFraction(double value) { fraction_ = value; update(); }
        void paintEvent(QPaintEvent*) override {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#E9ECFC"));
            QRectF track(0, (height() - 8) / 2, width(), 8);
            p.drawRoundedRect(track, 4, 4);
            if (fraction_ <= 0) return;
            QLinearGradient fill(0, 0, width() * fraction_, 0);
            fill.setColorAt(0, color_);
            fill.setColorAt(1, color_ == QColor(royal) ? QColor(cyan) : QColor(pink));
            p.setBrush(fill);
            p.drawRoundedRect(QRectF(track.x(), track.y(), width() * fraction_, track.height()), 4, 4);
        }
    };
    struct Row { QLabel* name; Track* bar; QLabel* amount; };
    QColor color_;
    QGridLayout* grid_;
    QLabel* summary_;
    QVector<Row> rows_;
public:
    Bars(QString title, QString color, QString icon) : color_(color) {
        auto* body = panelBody(this, title, icon, color_);
        summary_ = label("Chưa có dữ liệu", 12, false, TEXT_SUBTLE);
        summary_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        body->addWidget(summary_);
        auto* chart = new QWidget;
        grid_ = new QGridLayout(chart);
        grid_->setContentsMargins(0, 0, 0, 0);
        grid_->setHorizontalSpacing(10);
        grid_->setVerticalSpacing(7);
        grid_->setColumnStretch(1, 1);
        body->addWidget(chart, 1);
    }
    void setData(QVector<Category> values, QString summary, qint64 scale) {
        int nonEmpty = 0;
        for (auto& item : values) if (item.value > 0) ++nonEmpty;
        summary_->setText(nonEmpty ? summary.arg(nonEmpty) : QString("Chưa có dữ liệu"));
        while (rows_.size() > values.size()) {
            auto row = rows_.takeLast();
            grid_->setRowStretch(static_cast<int>(rows_.size()), 0);
            delete row.name;
            delete row.bar;
            delete row.amount;
        }
        for (int i = 0; i < values.size(); ++i) {
            if (i == rows_.size()) {
                Row row{label("", 13, false, TEXT_SUBTLE), new Track(color_), label("", 13, true)};
                row.name->setMinimumHeight(18);
                row.name->setTextFormat(Qt::PlainText);
                row.name->setWordWrap(true);
                row.name->setMinimumWidth(84);
                row.name->setMaximumWidth(104);
                grid_->addWidget(row.name, i, 0);
                grid_->addWidget(row.bar, i, 1);
                grid_->addWidget(row.amount, i, 2, Qt::AlignRight | Qt::AlignVCenter);
                grid_->setRowStretch(i, 1);
                rows_ << row;
            }
            auto& item = values[i];
            auto& row = rows_[i];
            row.name->setText(item.name);
            row.amount->setText(QString::number(item.value));
            row.bar->setFraction(scale ? double(item.value) / scale : 0.0);
            row.bar->setAccessibleName(item.name + "  ·  " + row.amount->text());
        }
    }
};

// Dãy khối 1–12 và 12 tháng đều có thứ tự cố định trên trục ngang.
class StatisticsView::Plot final : public QFrame {
public:
    enum Kind { Grades, Starts, Revenue };

private:
    class Graph final : public QWidget {
        QVector<Category> entries_;
        Kind kind_;
        QColor color_;
        qint64 largest_ = 0;
        qint64 unit_ = 1;

        QString detail(int index) {
            auto& item = entries_[index];
            QString amount = kind_ == Revenue ? money(item.value) : QString::number(item.value);
            return item.name + "  ·  " + amount;
        }

        void paintEvent(QPaintEvent*) override {
            if (entries_.isEmpty()) return;
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            int baseline = height() - 25;
            int span = baseline - 24;
            double step = double(width()) / entries_.size();

            // Các vạch ngang chia đều khoảng từ 0 đến giá trị cao nhất.
            p.setPen(QPen(QColor("#E8EDF5"), 1));
            for (int i = 0; i <= 4; ++i) {
                int y = baseline - span * i / 4;
                p.drawLine(0, y, width(), y);
            }

            QVector<QPointF> points;
            for (int i = 0; i < entries_.size(); ++i) {
                double fraction = largest_ ? double(entries_[i].value) / largest_ : 0;
                points.append(QPointF((i + 0.5) * step, baseline - fraction * span));
            }
            if (kind_ == Revenue) {
                QPainterPath curve(points.first());
                for (int i = 1; i < points.size(); ++i) curve.lineTo(points[i]);
                QPainterPath area(curve);
                area.lineTo(points.last().x(), baseline);
                area.lineTo(points.first().x(), baseline);
                QLinearGradient fade(0, 24, 0, baseline);
                QColor top("#08D5A2"), bottom("#28CAFF");
                top.setAlpha(102);
                bottom.setAlpha(12);
                fade.setColorAt(0, top);
                fade.setColorAt(1, bottom);
                p.fillPath(area, fade);
                QLinearGradient stroke(0, 0, width(), 0);
                stroke.setColorAt(0, color_);
                stroke.setColorAt(1, QColor("#008FE5"));
                p.setPen(QPen(stroke, 2.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p.drawPath(curve);
                p.setBrush(Qt::white);
                for (auto point : points) p.drawEllipse(point, 3.7, 3.7);
            } else {
                double barWidth = min(26.0, step * 0.56);
                p.setPen(Qt::NoPen);
                for (auto point : points) {
                    if (point.y() >= baseline) continue;
                    QLinearGradient fill(0, point.y(), 0, baseline);
                    fill.setColorAt(0, kind_ == Grades ? QColor("#30C8FF") : QColor("#B384FF"));
                    fill.setColorAt(1, color_);
                    p.setBrush(fill);
                    p.drawRoundedRect(QRectF(point.x() - barWidth / 2, point.y(), barWidth,
                                             baseline - point.y()), 4, 4);
                }
            }

            QFont text = font();
            text.setPixelSize(step >= 25 ? 12 : 11);
            for (int i = 0; i < entries_.size(); ++i) {
                auto& item = entries_[i];
                QString name = kind_ == Grades ? QString::number(i + 1) : item.name.left(2);
                text.setBold(false);
                p.setFont(text);
                p.setPen(QColor(TEXT_SUBTLE));
                p.drawText(QRectF(i * step, baseline + 5, step, 18), Qt::AlignCenter, name);
                // Hiển thị cùng đơn vị cho cả 12 tháng. Giữ số chính xác trong phần mô tả.
                QString amount = QString::number(item.value / unit_);
                if (item.value % unit_ != 0) {
                    const double scaled = double(item.value) / unit_;
                    amount = scaled < 0.1 ? "<0,1" :
                        QLocale(QLocale::Vietnamese).toString(scaled, 'f', scaled < 10 ? 1 : 0);
                }
                text.setBold(true);
                p.setFont(text);
                auto amountWidth = p.fontMetrics().horizontalAdvance(amount);
                if (amountWidth >= step - 1) continue;
                QRectF box(i * step, points[i].y() - 23, step, 18);
                if (kind_ == Revenue) {
                    // Giữ nhãn số dễ đọc kể cả khi đường nối đi sát nhãn.
                    double gap = max(0.0, (step - amountWidth - 4) / 2);
                    p.fillRect(box.adjusted(gap, 1, -gap, -1), QColor(255, 255, 255, 240));
                }
                p.setPen(QColor(TEXT_MAIN));
                p.drawText(box, Qt::AlignCenter, amount);
            }
        }

    public:
        Graph(Kind kind, QColor color) : kind_(kind), color_(color) {
            setMinimumHeight(kind == Grades ? 148 : 184);
        }
        void showData(QVector<Category> values, qint64 unit) {
            entries_.swap(values);
            unit_ = unit;
            largest_ = 0;
            QStringList details;
            for (int i = 0; i < entries_.size(); ++i) {
                largest_ = max(largest_, entries_[i].value);
                details << detail(i);
            }
            setAccessibleDescription(details.join(", "));
            update();
        }
    };
    Graph* graph_;
    QLabel* summary_;
    Kind kind_;
public:
    Plot(QString title, QString color, Kind kind) : kind_(kind) {
        QString icon = kind == Grades ? "chart-column" : kind == Revenue ? "wallet" : "book-open";
        auto* body = panelBody(this, title, icon, color);
        summary_ = label("", 12, false, TEXT_SUBTLE);
        summary_->setWordWrap(true);
        body->addWidget(summary_);
        graph_ = new Graph(kind, color);
        graph_->setAccessibleName(title);
        body->addWidget(graph_, 1);
    }

    void setUnavailable() {
        graph_->showData({}, 1);
        summary_->setText("Chưa thể tính doanh thu vì dữ liệu hợp đồng chưa được nạp đầy đủ.");
    }

    void setData(QVector<Category> values, QString summary) {
        qint64 total = 0;
        int nonEmpty = 0;
        qint64 largest = 0;
        for (auto& item : values) {
            if (item.value > 0) ++nonEmpty;
            largest = max(largest, item.value);
            total += item.value;
        }
        QString amount = kind_ == Revenue ? money(total)
                                         : QString::number(kind_ == Starts ? total : nonEmpty);
        QString caption = nonEmpty ? summary.arg(amount) : "Chưa có dữ liệu";
        qint64 unit = 1;
        if (kind_ == Revenue && nonEmpty) {
            const QStringList units = {"đồng", "nghìn đồng", "triệu đồng", "tỷ đồng", "nghìn tỷ đồng", "triệu tỷ đồng", "tỷ tỷ đồng"};
            int index = 0;
            while (largest / unit >= 1000 && index + 1 < units.size()) {
                unit *= 1000;
                ++index;
            }
            caption += "   ·   Đơn vị " + units[index];
            for (const auto& entry : values) {
                if (entry.value % unit) {
                    caption += " (làm tròn)";
                    break;
                }
            }
        }
        summary_->setText(caption);
        graph_->showData(values, unit);
    }
};

StatisticsView::StatisticsView(QWidget* parent) : QWidget(parent) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet("QScrollArea { background:transparent; border:none; }");
    scroll->viewport()->setAutoFillBackground(false);
    root->addWidget(scroll);
    auto* content = new QWidget;
    auto* stack = new QVBoxLayout(content);
    stack->setContentsMargins(24, 10, 24, 18);
    stack->setSpacing(14);

    auto* banner = new QFrame;
    applyBanner(banner, BLUE, violet);
    auto* top = new QHBoxLayout(banner);
    top->setContentsMargins(0, 0, 0, 0);
    top->setSpacing(12);
    top->addWidget(pageIcon("chart-column"));
    top->addWidget(label("Thống kê", 24, true), 1);
    auto* reload = new QPushButton("Làm mới", banner);
    connect(reload, &QPushButton::clicked, this, &StatisticsView::refreshRequested);
    reload->setObjectName("statsRefresh");
    styleBannerButton(reload);
    setLucide(reload, "refresh-cw", Qt::white);
    top->addWidget(reload);
    stack->addWidget(banner);

    ledgerNotice_ = label("", 13, true);
    ledgerNotice_->setObjectName("statsLedgerNotice");
    ledgerNotice_->setWordWrap(true);
    ledgerNotice_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    ledgerNotice_->setStyleSheet("color:#8E420A;background:#FFF4D8;border:1px solid #FED58C;"
                                 "padding:10px 14px;border-radius:10px;font-size:13px;font-weight:600;");
    ledgerNotice_->hide();
    stack->addWidget(ledgerNotice_);

    auto metric = [](QString title, QString id, QLabel*& value, QString color, QString initial = "0") {
        auto* tile = infoTileWithLabel(title, value, initial, color);
        value->setObjectName(id);
        return tile;
    };
    // Cho thẻ tiền nhận thêm chiều rộng khi số lớn, tránh cắt mất chữ số.
    stack->addWidget(new PanelRow({
        metric("Tỷ lệ ghép đủ môn", "statMatchRate", matchRate_, royal),
        metric("Gia sư sẵn sàng", "statAvailTutors", receiving_, violet),
        metric("Tổng hợp đồng", "statContractsCount", contractCount_, amber),
        metric("Thực thu tháng này", "statMonthlyRevenue", monthlyPaid_, green, "0 đ")
    }, QSizePolicy::Preferred));
    const QString lockedColor = "#FA6282";
    students_ = new StateCard("Học sinh", "users", {
        {STUDENT_MATCHED, royal}, {STUDENT_NEEDS_TUTOR, cyan},
        {STUDENT_NO_SCHEDULE, violet}, {STUDENT_LOCKED, lockedColor}
    });
    tutors_ = new StateCard("Gia sư", "graduation-cap", {
        {TUTOR_READY, violet}, {TUTOR_LOCKED, lockedColor},
        {TUTOR_UNAVAILABLE, amber, true}
    });
    classes_ = new StateCard("Lớp học", "book-open", {
        {TutoringClass::OPEN, green}, {CLASS_LOCKED, lockedColor}
    });
    contracts_ = new StateCard("Hợp đồng", "file-text", {
        {CONTRACT_ACTIVE, amber}, {CONTRACT_CANCELLED, lockedColor}
    });
    stack->addWidget(new PanelRow({students_, tutors_, classes_, contracts_}));

    grades_ = new Plot("Học sinh theo khối", royal, Plot::Grades);
    studentSubjects_ = new Bars("Học sinh theo môn", royal, "users");
    tutorSubjects_ = new Bars("Gia sư theo môn", violet, "graduation-cap");
    stack->addWidget(new PanelRow({grades_, studentSubjects_, tutorSubjects_}));
    auto* periodHeader = new QHBoxLayout;
    periodHeader->addWidget(label("12 tháng gần nhất", 16, true), 1);
    period_ = label("", 13, false, TEXT_SUBTLE);
    periodHeader->addWidget(period_);
    stack->addLayout(periodHeader);
    starts_ = new Plot("Lớp theo tháng bắt đầu", violet, Plot::Starts);
    revenue_ = new Plot("Thực thu theo tháng thanh toán", green, Plot::Revenue);
    stack->addWidget(new PanelRow({starts_, revenue_}));
    stack->addStretch();
    scroll->setWidget(content);
    content->setAutoFillBackground(false);
}

void StatisticsView::refresh(Vector<Student*>& students, Vector<Tutor*>& tutors,
                             Vector<TutoringClass*>& classes, int receivingTutors,
                             int lockedClassCount, ContractPage* contractPage) {
    const QDate today = QDate::currentDate();
    QDate first = QDate(today.year(), today.month(), 1).addMonths(-11);
    const int open = static_cast<int>(classes.size());
    int matched = 0;
    int unmatched = 0;
    int noSchedule = 0;
    int studentCount = 0;
    int lockedTutors = 0;
    ClassService assignments(students, tutors, classes);
    QVector<int> grades(12), starts(12);
    SubjectCounts subjects;
    for (auto* student : students) {
        int grade = QString::fromStdString(student->getGrade()).toInt();
        if (grade >= 1 && grade <= 12) ++grades[grade - 1];
        const auto state = assignments.studentState(*student);
        if (state == ClassService::StudentState::Locked) continue;
        ++studentCount;
        if (state == ClassService::StudentState::Matched) {
            ++matched;
        } else if (state == ClassService::StudentState::NoSchedule) {
            ++noSchedule;
        } else {
            ++unmatched;
        }
        subjects.count(student->getNeedSubjects(), subjects.students);
    }
    for (auto* tutor : tutors) {
        if (!tutor->getIsAvailable()) ++lockedTutors;
        subjects.count(tutor->getSubjects(), subjects.tutors);
    }
    for (auto* item : classes) {
        auto start = QDate::fromString(QString::fromStdString(item->getStartDate()), "dd/MM/yyyy");
        if (start.isValid() && start >= first && start <= today)
            ++starts[(start.year() - first.year()) * 12 + start.month() - first.month()];
    }
    int percent = studentCount ? qRound(100.0 * matched / studentCount) : 0;
    matchRate_->setText(QString::number(percent) + "%");
    receiving_->setText(QString::number(receivingTutors));
    const int lockedStudents = static_cast<int>(students.size()) - studentCount;
    const int unavailable = static_cast<int>(tutors.size()) - receivingTutors - lockedTutors;
    students_->setCounts({matched, unmatched, noSchedule, lockedStudents});
    tutors_->setCounts({receivingTutors, lockedTutors, unavailable});
    classes_->setCounts({open, lockedClassCount});
    const bool ledgerReady = contractPage && contractPage->ledgerAvailable();
    ledgerNotice_->setText(contractPage ? contractPage->ledgerNotice() : "Chưa nạp sổ hợp đồng.");
    ledgerNotice_->setVisible(!ledgerNotice_->text().isEmpty());
    if (ledgerReady) {
        int active = contractPage->activeContractCount();
        contractCount_->setText(QString::number(contractPage->contractCount()));
        monthlyPaid_->setText(money(contractPage->paidThisMonth(today.year(), today.month())));
        contracts_->setCounts({active, contractPage->contractCount() - active});
    } else {
        contractCount_->setText("—");
        monthlyPaid_->setText("—");
        contracts_->setUnavailable();
    }

    // Sắp xếp hai biểu đồ theo cùng thứ tự môn học.
    auto keys = subjects.names.keys();
    stable_sort(keys.begin(), keys.end(), [&](auto& a, auto& b) {
        return subjects.students.value(a) + subjects.tutors.value(a) >
               subjects.students.value(b) + subjects.tutors.value(b);
    });
    QVector<Category> demand, supply, byGrade, byMonth, payments;
    int scale = 0;
    for (auto& key : keys) {
        int s = subjects.students.value(key), t = subjects.tutors.value(key);
        demand.push_back({subjects.names.value(key), s});
        supply.push_back({subjects.names.value(key), t});
        scale = max({scale, s, t});
    }
    for (int i = 0; i < 12; ++i) {
        auto month = first.addMonths(i);
        auto name = month.toString("MM/yyyy");
        byGrade.push_back({QString("Khối %1").arg(i + 1), grades[i]});
        byMonth.push_back({name, starts[i]});
        if (ledgerReady) payments.push_back({name, contractPage->monthlyRevenue(month.year(), month.month())});
    }
    grades_->setData(byGrade, "%1 khối có học sinh");
    studentSubjects_->setData(demand, "%1 môn có học sinh đăng ký", scale);
    tutorSubjects_->setData(supply, "%1 môn có gia sư", scale);
    period_->setText(first.toString("MM/yyyy") + "  –  " + today.toString("MM/yyyy"));
    starts_->setData(byMonth, "%1 lớp đang mở đã bắt đầu");
    if (ledgerReady) revenue_->setData(payments, "Tổng thu %1");
    else revenue_->setUnavailable();
}
