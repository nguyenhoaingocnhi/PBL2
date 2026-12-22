#pragma once

#include "ScheduleUtils.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDate>
#include <QDateTime>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QStringList>
#include <QTimeEdit>
#include <QVBoxLayout>
#include <QVector>

#include <memory>
#include <vector>

using namespace std;

class ScheduleEditor : public QWidget {
public:
    explicit ScheduleEditor(QString initialSchedule, QWidget* parent = nullptr,
                            bool allowMultipleRanges = false)
        : QWidget(parent), schedule_(initialSchedule.trimmed()), original_(schedule_.toStdString()),
          allowMultipleRanges_(allowMultipleRanges) {
        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        preview_ = new QPlainTextEdit(this);
        preview_->setReadOnly(true);
        preview_->setTabChangesFocus(true);
        preview_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        preview_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        preview_->setStyleSheet("QPlainTextEdit{background:#FFFFFF;color:#0F1E4A;border:1px solid #D9E1F6;"
                                "border-radius:8px;padding:2px 5px;font-size:13px;}"
                                "QPlainTextEdit:focus{border-color:#2959DA;}");
        preview_->setPlaceholderText("Chưa chọn lịch");
        preview_->setAccessibleName("Ngày và giờ học");
        updatePreview();
        auto* edit = new QPushButton("Chọn giờ", this);
        edit->setObjectName("chooseSchedule");
        edit->setAutoDefault(false);
        edit->setCursor(Qt::PointingHandCursor);
        edit->setStyleSheet(buttonStyle());
        layout->addWidget(preview_, 1);
        layout->addWidget(edit);
        setFocusProxy(edit);
        connect(edit, &QPushButton::clicked, this, [this] { editSchedule(); });
    }

    QString text() { return schedule_; }
    QPlainTextEdit* preview() { return preview_; }

    // Gợi ý một buổi 90 phút để tránh đặt hết buổi hoặc cả ngày khi hai bên rảnh lâu.
    static string suggestLesson(string window, QDateTime now = QDateTime::currentDateTime()) {
        auto parsed = ScheduleUtils::parseSlots(window);
        if (parsed.size() != 1 || parsed[0].end - parsed[0].start < ScheduleUtils::kMinLessonMinutes)
            return {};
        return ScheduleUtils::formatSlot(defaultLesson(parsed[0], now));
    }

    // Chọn đúng thứ trong lịch tuần và bỏ qua giờ học đã trôi qua hôm nay.
    static QDate firstLesson(QString schedule, QDate from, QDateTime now = QDateTime::currentDateTime()) {
        if (!from.isValid() || !now.isValid()) return {};
        auto periods = ScheduleUtils::parseSlots(schedule.toStdString());
        int minute = (now.time().msecsSinceStartOfDay() + 59999) / 60000;
        QDate today = now.date();
        if (from < today) from = today;
        for (int i = 0; i <= 7; ++i) {
            QDate date = from.addDays(i);
            string day = dayKey(date);
            for (auto& period : periods) {
                if (period.day != day) continue;
                if (date == today && period.hasTime && period.start < minute) continue;
                return date;
            }
        }
        return {};
    }

    // Khi xếp lớp chỉ hiện những ngày hai bên còn giờ rảnh chung.
    void restrictTo(Vector<string> windows) {
        restricted_ = true;
        allowed_.clear();
        for (auto& value : windows) {
            auto parsed = ScheduleUtils::parseSlots(value);
            if (parsed.size() == 1 && parsed[0].end - parsed[0].start >= ScheduleUtils::kMinLessonMinutes)
                allowed_.push_back(parsed[0]);
        }
        setEnabled(!allowed_.empty());
    }

    // Gộp các ngày trùng giờ để hiển thị. Tệp dữ liệu vẫn lưu riêng từng ngày.
    static QString summary(QString schedule) {
        QStringList hours, groups;
        for (auto& entry : ScheduleUtils::parseWindows(schedule.toStdString())) {
            auto value = QString::fromStdString(ScheduleUtils::formatSlot(entry));
            auto day = value.section(' ', 0, 0);
            auto range = value.mid(day.size());
            auto index = hours.indexOf(range);
            if (index < 0) {
                hours << range;
                groups << day;
            } else {
                groups[index] += ", " + day;
            }
        }
        if (groups.isEmpty()) return schedule.trimmed();
        for (qsizetype i = 0; i < groups.size(); ++i) groups[i] += hours[i];
        return groups.join(" · ");
    }

private:
    QString schedule_;
    const string original_;
    QPlainTextEdit* preview_;
    bool restricted_ = false;
    bool allowMultipleRanges_ = false;
    Vector<ScheduleUtils::Slot> allowed_;

    static string dayKey(QDate date) {
        return date.dayOfWeek() == 7 ? "cn" : "t" + to_string(date.dayOfWeek() + 1);
    }

    static ScheduleUtils::Slot defaultLesson(ScheduleUtils::Slot lesson, QDateTime now) {
        if (!lesson.hasTime) lesson.start = 18 * 60;
        // Giờ đầu của khoảng có thể đã qua nhưng hôm nay vẫn còn đủ một buổi.
        if (lesson.day == dayKey(now.date())) {
            int nextMinute = now.time().msecsSinceStartOfDay() / 60000 + 1;
            if (nextMinute > lesson.start && lesson.end - nextMinute >= ScheduleUtils::kMinLessonMinutes)
                lesson.start = nextMinute;
        }
        lesson.hasTime = true;
        lesson.end = qMin(lesson.end, lesson.start + 90);
        return lesson;
    }

    static QTime clockTime(int minutes) {
        return QTime(minutes / 60, minutes % 60);
    }

    static bool containsLesson(const ScheduleUtils::Slot& window, const ScheduleUtils::Slot& lesson) {
        if (window.day != lesson.day) return false;
        if (!lesson.hasTime) return !window.hasTime;
        return window.start <= lesson.start && lesson.end <= window.end;
    }

    static QString buttonStyle() {
        return "QPushButton { background:white; color:#2458E6; font-weight:600; "
               "border:1px solid #D9E1F6; border-radius:8px; padding:7px 12px; }"
               "QPushButton:hover, QPushButton:focus { background:#E6EEFF; border-color:#8AA9FF; }"
               "QPushButton:default { color:white; background:#2458E6; border-color:#2458E6; }"
               "QPushButton:default:hover { background:#1E4FD0; }"
               "QPushButton:disabled { color:#7F8BB0; background:#EEF2FC; border-color:#D9E1F6; }";
    }

    void updatePreview() {
        const auto lines = summary(schedule_).split(" · ");
        preview_->setFixedHeight(17 + qBound(1, int(lines.size()), 4) * 18);
        preview_->setPlainText(lines.join('\n'));
        preview_->moveCursor(QTextCursor::Start);
        preview_->setAccessibleDescription(preview_->toPlainText());
    }

    void editSchedule() {
        if (allowMultipleRanges_) {
            editAvailabilitySchedule();
            return;
        }
        struct DayRow {
            string key;
            QCheckBox* day;
            QCheckBox* timed;
            QTimeEdit* start;
            QTimeEdit* end;
            bool timeRequired = false;
            QVector<ScheduleUtils::Slot> ranges;
            QComboBox* picker = nullptr;
            int keepIndex = -1;

            string value() const {
                return ScheduleUtils::formatSlot({
                    key, start->time().msecsSinceStartOfDay() / 60000,
                    end->time().msecsSinceStartOfDay() / 60000, timed->isChecked()});
            }

            bool keeping() const {
                return keepIndex >= 0 && (!picker || picker->currentIndex() == keepIndex);
            }
        };
        QVector<DayRow> rows;
        QDialog dialog(this);
        dialog.setWindowTitle(restricted_ ? "Chọn lịch học" : "Chọn lịch rảnh");
        dialog.setStyleSheet(buttonStyle() +
            "QCheckBox { color:#0F1E4A; }"
            "QCheckBox::indicator { width:15px; height:15px; background:white; "
            "border:1px solid #AFC3FF; border-radius:4px; }"
            "QCheckBox::indicator:checked { image:url(:/lucide/check.png); background:#C9D8FF; }"
            "QCheckBox::indicator:disabled { image:none; background:#EEF2FC; border-color:#D9E1F6; }"
            "QCheckBox::indicator:focus, QCheckBox::indicator:hover { border-color:#2458E6; }"
            "QTimeEdit { background:white; color:#0F1E4A; border:1px solid #D9E1F6; "
            "border-radius:7px; padding:6px; min-width:75px; }"
            "QTimeEdit:focus { border-color:#8AA9FF; }"
            "QTimeEdit:disabled { background:#EEF2FC; color:transparent; }");
        auto* layout = new QVBoxLayout(&dialog);
        layout->setContentsMargins(20, 18, 20, 18);
        layout->setSpacing(10);
        auto* hint = new QLabel(restricted_
            ? "Chọn một khung giờ cho mỗi ngày học. Mỗi buổi mới cần ít nhất 60 phút."
            : "Chọn ngày rảnh. Đánh dấu “Đặt giờ” để giới hạn thời gian trong ngày.");
        hint->setWordWrap(true);
        layout->addWidget(hint);
        auto* scroll = new QScrollArea;
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setStyleSheet("QScrollArea { background:transparent; }");
        scroll->setWidgetResizable(true);
        layout->addWidget(scroll, 1);
        auto* body = new QWidget;
        auto* grid = new QGridLayout(body);
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setAlignment(Qt::AlignTop);
        grid->setHorizontalSpacing(18);
        grid->setVerticalSpacing(8);
        grid->addWidget(new QLabel(restricted_ ? "Ngày học" : "Ngày rảnh"), 0, 0);
        bool showTimeOption = !restricted_;
        for (auto& slot : allowed_) if (!slot.hasTime) showTimeOption = true;
        if (showTimeOption) grid->addWidget(new QLabel("Đặt giờ"), 0, 1, Qt::AlignCenter);
        grid->addWidget(new QLabel("Bắt đầu"), 0, 2, Qt::AlignCenter);
        grid->addWidget(new QLabel("Kết thúc"), 0, 3, Qt::AlignCenter);
        if (restricted_) grid->addWidget(new QLabel("Khung giờ"), 0, 4, Qt::AlignCenter);

        auto entries = ScheduleUtils::parseSlots(schedule_.toStdString());
        auto selectRange = [&](DayRow& row, int index) {
            const auto& range = row.ranges[index];
            auto start = clockTime(range.start);
            auto end = clockTime(range.end);
            row.start->setTimeRange(start, end.addSecs(-60));
            row.end->setTimeRange(start.addSecs(60), end);
            row.timeRequired = range.hasTime;
            row.timed->setVisible(!row.timeRequired);
            row.start->setReadOnly(row.keeping());
            row.end->setReadOnly(row.keeping());
            auto lesson = defaultLesson(range, QDateTime::currentDateTime());
            for (const auto& entry : entries) {
                if (containsLesson(range, entry)) {
                    lesson = entry;
                    break;
                }
            }
            row.timed->setChecked(lesson.hasTime);
            if (!lesson.hasTime) lesson = defaultLesson(range, QDateTime::currentDateTime());
            row.start->setTime(clockTime(lesson.start));
            row.end->setTime(clockTime(lesson.end));
        };
        for (int i = 0; i < 7; ++i) {
            auto key = i == 6 ? "cn" : "t" + to_string(i + 2);
            const ScheduleUtils::Slot* current = nullptr;
            for (const auto& entry : entries)
                if (entry.day == key) current = &entry;
            QVector<ScheduleUtils::Slot> ranges;
            int selectedRange = -1;
            for (const auto& option : allowed_) {
                if (option.day != key) continue;
                if (current && containsLesson(option, *current)) selectedRange = ranges.size();
                ranges.append(option);
            }
            // Buổi cũ có thể ngắn hơn 60 phút. Không cắt giờ cũ để ép vào một khoảng khác.
            bool keepCurrent = restricted_ && current && selectedRange < 0;
            if (keepCurrent) {
                selectedRange = ranges.size();
                ranges.append(*current);
            }
            if (selectedRange < 0) selectedRange = 0;
            const auto* window = ranges.isEmpty() ? nullptr : &ranges[selectedRange];
            if (restricted_ && !window) continue;
            QString name = i == 6 ? QString("Chủ nhật") : QString("Thứ %1").arg(i + 2);
            DayRow row{key, new QCheckBox(name, body), new QCheckBox(body),
                       new QTimeEdit(QTime(18, 0), body), new QTimeEdit(QTime(20, 0), body), false, {}, nullptr, -1};
            QString suffix = QString::fromStdString(key);
            row.day->setObjectName("day_" + suffix);
            row.timed->setObjectName("timed_" + suffix);
            row.start->setObjectName("start_" + suffix);
            row.end->setObjectName("end_" + suffix);
            row.timed->setAccessibleName("Đặt giờ " + name);
            row.start->setAccessibleName("Giờ bắt đầu " + name);
            row.end->setAccessibleName("Giờ kết thúc " + name);
            for (auto* time : {row.start, row.end}) {
                time->setDisplayFormat("HH:mm");
                time->setAlignment(Qt::AlignCenter);
                time->setButtonSymbols(QAbstractSpinBox::UpDownArrows);
            }
            row.day->setChecked(current != nullptr);
            if (window) {
                row.ranges = ranges;
                if (keepCurrent) row.keepIndex = selectedRange;
                QStringList labels;
                for (const auto& option : ranges) {
                    if (labels.size() == row.keepIndex) labels << "Giữ lịch cũ";
                    else if (!option.hasTime) labels << "Linh hoạt";
                    else labels << clockTime(option.start).toString("HH:mm") + " – " +
                                   clockTime(option.end).toString("HH:mm");
                }
                if (ranges.size() > 1) {
                    row.picker = new QComboBox;
                    row.picker->setObjectName("window_" + suffix);
                    row.picker->setAccessibleName("Khung giờ " + name);
                    row.picker->addItems(labels);
                    row.picker->setCurrentIndex(selectedRange);
                    grid->addWidget(row.picker, i + 1, 4);
                } else {
                    grid->addWidget(new QLabel(labels.first()), i + 1, 4, Qt::AlignCenter);
                }
                selectRange(row, selectedRange);
            } else if (current && current->hasTime) {
                row.timed->setChecked(true);
                row.start->setTime(clockTime(current->start));
                row.end->setTime(clockTime(current->end));
            }
            rows.append(row);
            grid->addWidget(row.day, i + 1, 0);
            grid->addWidget(row.timed, i + 1, 1, Qt::AlignCenter);
            row.timed->setVisible(!row.timeRequired);
            grid->addWidget(row.start, i + 1, 2);
            grid->addWidget(row.end, i + 1, 3);
        }

        scroll->setWidget(body);
        body->setAutoFillBackground(false);
        auto* copy = new QPushButton;
        auto* clear = new QPushButton("Bỏ chọn tất cả");
        auto* cancel = new QPushButton("Hủy");
        auto* apply = new QPushButton("Áp dụng");
        apply->setObjectName("applySchedule");
        auto* error = new QLabel;
        error->setWordWrap(true);
        layout->addWidget(copy);
        layout->addWidget(error);
        auto* actions = new QHBoxLayout;
        layout->addLayout(actions);
        actions->addWidget(clear);
        actions->addStretch();
        actions->addWidget(cancel);
        actions->addWidget(apply);
        for (auto* button : {copy, clear, cancel, apply}) {
            button->setCursor(Qt::PointingHandCursor);
            button->setAutoDefault(false);
        }
        apply->setDefault(true);

        // Chọn dòng có giờ đầu tiên làm nguồn khi sao chép lịch.
        DayRow* source = nullptr;
        auto refresh = [&] {
            int selected = 0;
            bool blocksDay = false;
            bool enoughTime = false;
            QString message;
            source = nullptr;
            for (auto& row : rows) {
                bool active = row.day->isChecked();
                bool timed = active && row.timed->isChecked();
                row.timed->setEnabled(active && !row.timeRequired && !row.keeping());
                if (row.picker) row.picker->setEnabled(active);
                row.start->setEnabled(timed);
                row.end->setEnabled(timed);
                if (active) ++selected;
                if (restricted_ && active && !timed) blocksDay = true;
                const int duration = row.start->time().secsTo(row.end->time()) / 60;
                if (active && (!timed || duration >= ScheduleUtils::kMinLessonMinutes)) enoughTime = true;
                if (!timed) continue;
                if (!source) source = &row;
                if (row.start->time() >= row.end->time() && message.isEmpty())
                    message = row.day->text() + " cần giờ kết thúc sau giờ bắt đầu.";
                if (restricted_ && message.isEmpty() &&
                    !ScheduleUtils::validLessonDurations(row.value(), original_))
                    message = row.day->text() + " cần ít nhất 60 phút cho một buổi mới hoặc đổi giờ.";
            }
            copy->setText(source ? QString("Dùng giờ %1 cho các ngày đã chọn").arg(source->day->text())
                                 : QString("Dùng chung giờ cho các ngày đã chọn"));
            bool canCopy = source && source->start->time() < source->end->time() && selected > 1;
            if (canCopy) {
                for (auto& row : rows) {
                    if (row.day->isChecked() && (row.keeping() || source->start->time() < row.start->minimumTime() ||
                                                source->end->time() > row.end->maximumTime())) canCopy = false;
                }
            }
            copy->setEnabled(canCopy);
            clear->setEnabled(selected > 0);
            if (!message.isEmpty()) {
                error->setStyleSheet("color:#C62848;");
                error->setText(message);
            } else {
                error->setStyleSheet("color:#4A587F;");
                if (blocksDay) error->setText("Ngày không đặt giờ sẽ giữ lịch cả ngày cho lớp này.");
                else if (!restricted_ && selected && !enoughTime)
                    error->setText("Chưa có khoảng rảnh đủ 60 phút để ghép lớp mới.");
                else error->clear();
            }
            error->setVisible(!error->text().isEmpty());
            apply->setEnabled(message.isEmpty() && (!restricted_ || selected > 0));
        };
        for (auto& row : rows) {
            if (row.picker) {
                connect(row.picker, &QComboBox::currentIndexChanged, &dialog, [&, target = &row](int index) {
                    selectRange(*target, index);
                    refresh();
                });
            }
            connect(row.day, &QCheckBox::toggled, &dialog, refresh);
            connect(row.timed, &QCheckBox::toggled, &dialog, refresh);
            connect(row.start, &QTimeEdit::timeChanged, &dialog, refresh);
            connect(row.end, &QTimeEdit::timeChanged, &dialog, refresh);
        }
        refresh();
        connect(copy, &QPushButton::clicked, &dialog, [&] {
            // Chốt giờ trước vì mỗi lần đổi ô chọn sẽ tìm lại dòng nguồn.
            QTime start = source->start->time(), end = source->end->time();
            for (auto& row : rows) {
                if (!row.day->isChecked()) continue;
                row.timed->setChecked(true);
                row.start->setTime(start);
                row.end->setTime(end);
            }
        });
        connect(clear, &QPushButton::clicked, &dialog, [&] {
            for (auto& row : rows) row.day->setChecked(false);
        });
        connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
        connect(apply, &QPushButton::clicked, &dialog, &QDialog::accept);
        // Trên màn hình thấp chỉ cuộn phần chọn giờ, luôn giữ các nút thao tác bên dưới.
        dialog.ensurePolished();
        const auto available = dialog.screen()->availableGeometry().size() - QSize(32, 64);
        const auto extra = layout->sizeHint() - scroll->sizeHint();
        const int width = qMin(available.width(), qMax(556, grid->sizeHint().width() + extra.width() + 12));
        dialog.resize(width, qMin(available.height(), grid->sizeHint().height() + extra.height() + 12));
        if (dialog.exec() != QDialog::Accepted) return;

        QStringList values;
        for (auto& row : rows) {
            if (!row.day->isChecked()) continue;
            values << QString::fromStdString(row.value());
        }
        // Chỉ xem và bấm Áp dụng không làm thay đổi thứ tự lịch cũ hoặc ngày bắt đầu lớp.
        bool unchanged = entries.size() == static_cast<size_t>(values.size());
        for (const auto& entry : entries)
            if (!values.contains(QString::fromStdString(ScheduleUtils::formatSlot(entry)))) unchanged = false;
        if (unchanged) return;
        schedule_ = values.join(',');
        updatePreview();
    }

    void editAvailabilitySchedule() {
        struct WindowRow {
            QWidget* container = nullptr;
            QComboBox* day = nullptr;
            QCheckBox* fullDay = nullptr;
            QTimeEdit* start = nullptr;
            QTimeEdit* end = nullptr;
        };
        const QStringList dayNames{"Thứ 2", "Thứ 3", "Thứ 4", "Thứ 5",
                                   "Thứ 6", "Thứ 7", "Chủ nhật"};
        const QStringList dayKeys{"t2", "t3", "t4", "t5", "t6", "t7", "cn"};
        std::vector<std::unique_ptr<WindowRow>> rows;
        QDialog dialog(this);
        dialog.setWindowTitle("Chọn lịch rảnh");
        dialog.setStyleSheet(buttonStyle() +
            "QCheckBox { color:#0F1E4A; }"
            "QCheckBox::indicator { width:15px; height:15px; background:white; "
            "border:1px solid #AFC3FF; border-radius:4px; }"
            "QCheckBox::indicator:checked { image:url(:/lucide/check.png); background:#C9D8FF; }"
            "QTimeEdit { background:white; color:#0F1E4A; border:1px solid #D9E1F6; "
            "border-radius:7px; padding:6px; min-width:75px; }");
        auto* layout = new QVBoxLayout(&dialog);
        layout->setContentsMargins(20, 18, 20, 18);
        layout->setSpacing(10);
        auto* hint = new QLabel("Có thể chọn nhiều khung cùng ngày hoặc đánh dấu Cả ngày. "
                                "Khi tạo hồ sơ, mỗi môn cần 2 khung rảnh từ 60 phút.");
        hint->setWordWrap(true);
        layout->addWidget(hint);

        auto* scroll = new QScrollArea;
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        auto* body = new QWidget;
        auto* rowsLayout = new QVBoxLayout(body);
        rowsLayout->setContentsMargins(0, 0, 0, 0);
        rowsLayout->setAlignment(Qt::AlignTop);
        scroll->setWidget(body);
        layout->addWidget(scroll, 1);

        auto* error = new QLabel;
        error->setWordWrap(true);
        layout->addWidget(error);
        auto* actions = new QHBoxLayout;
        auto* add = new QPushButton("Thêm khung giờ");
        auto* clear = new QPushButton("Bỏ chọn tất cả");
        auto* cancel = new QPushButton("Hủy");
        auto* apply = new QPushButton("Áp dụng");
        apply->setObjectName("applySchedule");
        apply->setDefault(true);
        for (auto* button : {add, clear, cancel, apply}) {
            button->setCursor(Qt::PointingHandCursor);
            button->setAutoDefault(false);
        }
        actions->addWidget(add);
        actions->addWidget(clear);
        actions->addStretch();
        actions->addWidget(cancel);
        actions->addWidget(apply);
        layout->addLayout(actions);

        auto values = [&] {
            QStringList result;
            for (const auto& row : rows) {
                const auto day = row->day->currentData().toString().toStdString();
                if (row->fullDay->isChecked()) {
                    result << QString::fromStdString(ScheduleUtils::formatSlot({day, 0, 1439, false}));
                } else {
                    result << QString::fromStdString(ScheduleUtils::formatSlot({
                        day, row->start->time().hour() * 60 + row->start->time().minute(),
                        row->end->time().hour() * 60 + row->end->time().minute(), true}));
                }
            }
            return result;
        };
        auto refresh = [&] {
            const auto joined = values().join(',');
            const bool valid = ScheduleUtils::validAvailability(joined.toStdString());
            error->setStyleSheet(valid ? "color:#4A587F;" : "color:#C62848;");
            const auto windows = ScheduleUtils::parseWindows(joined.toStdString());
            error->setText(valid ? QString("%1/%2 khung đủ 60 phút.")
                                     .arg(ScheduleUtils::freeSlots(windows, {}).size()).arg(rows.size())
                                 : "Khung giờ bị trùng, sai ngày hoặc giờ kết thúc không sau giờ bắt đầu.");
            apply->setEnabled(valid);
        };
        auto addRow = [&](ScheduleUtils::Slot initial) {
            auto row = std::make_unique<WindowRow>();
            row->container = new QWidget(body);
            auto* rowLayout = new QHBoxLayout(row->container);
            rowLayout->setContentsMargins(0, 0, 0, 0);
            rowLayout->setSpacing(8);
            row->day = new QComboBox(row->container);
            for (int i = 0; i < dayKeys.size(); ++i)
                row->day->addItem(dayNames[i], dayKeys[i]);
            row->day->setCurrentIndex(row->day->findData(QString::fromStdString(initial.day)));
            row->fullDay = new QCheckBox("Cả ngày", row->container);
            row->fullDay->setChecked(!initial.hasTime);
            row->start = new QTimeEdit(clockTime(initial.start), row->container);
            row->end = new QTimeEdit(clockTime(initial.end), row->container);
            for (auto* time : {row->start, row->end}) {
                time->setDisplayFormat("HH:mm");
                time->setAlignment(Qt::AlignCenter);
                time->setButtonSymbols(QAbstractSpinBox::UpDownArrows);
            }
            auto* remove = new QPushButton("Xóa", row->container);
            rowLayout->addWidget(row->day, 2);
            rowLayout->addWidget(row->fullDay);
            rowLayout->addWidget(row->start);
            rowLayout->addWidget(row->end);
            rowLayout->addWidget(remove);
            rowsLayout->addWidget(row->container);

            auto* added = row.get();
            rows.push_back(std::move(row));
            auto updateEnabled = [added, &refresh] {
                const bool timed = !added->fullDay->isChecked();
                added->start->setEnabled(timed);
                added->end->setEnabled(timed);
                refresh();
            };
            connect(added->day, &QComboBox::currentIndexChanged, &dialog, refresh);
            connect(added->fullDay, &QCheckBox::toggled, &dialog, updateEnabled);
            connect(added->start, &QTimeEdit::timeChanged, &dialog, refresh);
            connect(added->end, &QTimeEdit::timeChanged, &dialog, refresh);
            connect(remove, &QPushButton::clicked, &dialog, [&, added] {
                for (auto it = rows.begin(); it != rows.end(); ++it) {
                    if (it->get() != added) continue;
                    rowsLayout->removeWidget(added->container);
                    delete added->container;
                    rows.erase(it);
                    refresh();
                    return;
                }
            });
            updateEnabled();
        };
        auto nextAvailable = [&] {
            const int starts[] = {6 * 60, 8 * 60, 10 * 60, 13 * 60, 15 * 60,
                                  17 * 60, 19 * 60, 21 * 60};
            for (const auto& day : dayKeys) {
                for (int start : starts) {
                    ScheduleUtils::Slot candidate{day.toStdString(), start, start + 120, true};
                    bool overlaps = false;
                    for (const auto& row : rows) {
                        if (row->day->currentData().toString().toStdString() != candidate.day) continue;
                        if (row->fullDay->isChecked()) {
                            overlaps = true;
                            break;
                        }
                        int rowStart = row->start->time().hour() * 60 + row->start->time().minute();
                        int rowEnd = row->end->time().hour() * 60 + row->end->time().minute();
                        if (candidate.start < rowEnd && rowStart < candidate.end) {
                            overlaps = true;
                            break;
                        }
                    }
                    if (!overlaps) return candidate;
                }
            }
            return ScheduleUtils::Slot{"t2", 18 * 60, 20 * 60, true};
        };

        for (const auto& entry : ScheduleUtils::parseWindows(schedule_.toStdString()))
            addRow(entry);
        connect(add, &QPushButton::clicked, &dialog, [&] { addRow(nextAvailable()); });
        connect(clear, &QPushButton::clicked, &dialog, [&] {
            while (!rows.empty()) {
                auto* container = rows.back()->container;
                rowsLayout->removeWidget(container);
                delete container;
                rows.pop_back();
            }
            refresh();
        });
        connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
        connect(apply, &QPushButton::clicked, &dialog, &QDialog::accept);
        refresh();
        dialog.resize(720, 560);
        if (dialog.exec() != QDialog::Accepted) return;

        const auto updated = values().join(',');
        if (updated == schedule_) return;
        schedule_ = updated;
        updatePreview();
    }
};
