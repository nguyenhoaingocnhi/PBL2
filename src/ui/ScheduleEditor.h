#pragma once

#include "ScheduleUtils.h"

#include <QCheckBox>
#include <QDialog>
#include <QDate>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStringList>
#include <QTimeEdit>
#include <QVBoxLayout>
#include <QVector>

using namespace std;

class ScheduleEditor : public QWidget {
public:
    explicit ScheduleEditor(QString initialSchedule, QWidget* parent = nullptr)
        : QWidget(parent), schedule_(initialSchedule.trimmed()) {
        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        preview_ = new QLineEdit(this);
        preview_->setReadOnly(true);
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
    QLineEdit* preview() { return preview_; }

    // Gợi ý một buổi 90 phút để tránh đặt hết buổi hoặc cả ngày khi hai bên rảnh lâu.
    static string suggestLesson(string window) {
        auto parsed = ScheduleUtils::parseSlots(window);
        if (parsed.size() != 1) return {};
        return ScheduleUtils::formatSlot(defaultLesson(parsed[0]));
    }

    // Chọn đúng thứ trong lịch tuần và bỏ qua giờ học đã trôi qua hôm nay.
    static QDate firstLesson(QString schedule, QDate from) {
        auto periods = ScheduleUtils::parseSlots(schedule.toStdString());
        int now = QTime::currentTime().msecsSinceStartOfDay() / 60000;
        QDate today = QDate::currentDate();
        for (int i = 0; i <= 7; ++i) {
            QDate date = from.addDays(i);
            string day = date.dayOfWeek() == 7 ? "cn" : "t" + to_string(date.dayOfWeek() + 1);
            for (auto& period : periods) {
                if (period.day != day) continue;
                if (date == today && period.hasTime && period.start < now) continue;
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
            if (parsed.size() == 1) allowed_.push_back(parsed[0]);
        }
        setEnabled(!allowed_.empty());
    }

    // Gộp các ngày trùng giờ để hiển thị. Tệp dữ liệu vẫn lưu riêng từng ngày.
    static QString summary(QString schedule) {
        QStringList hours, groups;
        for (auto& entry : ScheduleUtils::parseSlots(schedule.toStdString())) {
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
    QLineEdit* preview_;
    bool restricted_ = false;
    Vector<ScheduleUtils::Slot> allowed_;

    static ScheduleUtils::Slot defaultLesson(ScheduleUtils::Slot lesson) {
        if (!lesson.hasTime) lesson.start = 18 * 60;
        lesson.hasTime = true;
        lesson.end = qMin(lesson.end, lesson.start + 90);
        return lesson;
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
        preview_->setText(summary(schedule_));
        preview_->setCursorPosition(0);
        preview_->setToolTip(preview_->text());
    }

    void editSchedule() {
        struct DayRow {
            string key;
            QCheckBox* day;
            QCheckBox* timed;
            QTimeEdit* start;
            QTimeEdit* end;
            bool timeRequired = false;
        };
        QVector<DayRow> rows;
        QDialog dialog(this);
        dialog.setWindowTitle("Chọn ngày và giờ học");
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
        layout->addWidget(new QLabel(restricted_
            ? "Chọn một hoặc nhiều buổi trong giờ rảnh chung."
            : "Chọn ngày và đặt giờ. Bỏ chọn Đặt giờ nếu rảnh cả ngày."));
        auto* grid = new QGridLayout;
        layout->addLayout(grid);
        grid->setHorizontalSpacing(18);
        grid->setVerticalSpacing(8);
        grid->addWidget(new QLabel("Ngày học"), 0, 0);
        bool showTimeOption = !restricted_;
        for (auto& slot : allowed_) if (!slot.hasTime) showTimeOption = true;
        if (showTimeOption) grid->addWidget(new QLabel("Đặt giờ"), 0, 1, Qt::AlignCenter);
        grid->addWidget(new QLabel("Bắt đầu"), 0, 2, Qt::AlignCenter);
        grid->addWidget(new QLabel("Kết thúc"), 0, 3, Qt::AlignCenter);
        if (restricted_) grid->addWidget(new QLabel("Giờ rảnh chung"), 0, 4, Qt::AlignCenter);

        auto entries = ScheduleUtils::parseSlots(schedule_.toStdString());
        for (int i = 0; i < 7; ++i) {
            auto key = i == 6 ? "cn" : "t" + to_string(i + 2);
            ScheduleUtils::Slot* window = nullptr;
            for (auto& candidate : allowed_)
                if (candidate.day == key) window = &candidate;
            if (restricted_ && !window) continue;
            QString name = i == 6 ? QString("Chủ nhật") : QString("Thứ %1").arg(i + 2);
            DayRow row{key, new QCheckBox(name), new QCheckBox,
                       new QTimeEdit(QTime(18, 0)), new QTimeEdit(QTime(20, 0))};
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
            if (window) {
                row.timeRequired = window->hasTime;
                row.timed->setChecked(true);
                QString range = "Linh hoạt";
                if (window->hasTime) {
                    auto start = QTime(0, 0).addSecs(window->start * 60);
                    auto end = QTime(0, 0).addSecs(window->end * 60);
                    row.start->setTimeRange(start, end.addSecs(-60));
                    row.end->setTimeRange(start.addSecs(60), end);
                    range = start.toString("HH:mm") + " – " + end.toString("HH:mm");
                }
                auto lesson = defaultLesson(*window);
                row.start->setTime(QTime(0, 0).addSecs(lesson.start * 60));
                row.end->setTime(QTime(0, 0).addSecs(lesson.end * 60));
                grid->addWidget(new QLabel(range), i + 1, 4, Qt::AlignCenter);
            }
            for (auto& entry : entries) {
                if (entry.day != key) continue;
                row.day->setChecked(true);
                row.timed->setChecked(row.timeRequired || entry.hasTime);
                if (entry.hasTime) {
                    row.start->setTime(QTime(0, 0).addSecs(entry.start * 60));
                    row.end->setTime(QTime(0, 0).addSecs(entry.end * 60));
                }
            }
            rows.append(row);
            grid->addWidget(row.day, i + 1, 0);
            grid->addWidget(row.timed, i + 1, 1, Qt::AlignCenter);
            row.timed->setVisible(!row.timeRequired);
            grid->addWidget(row.start, i + 1, 2);
            grid->addWidget(row.end, i + 1, 3);
        }

        auto* copy = new QPushButton;
        auto* clear = new QPushButton("Bỏ chọn tất cả");
        auto* cancel = new QPushButton("Hủy");
        auto* apply = new QPushButton("Áp dụng");
        apply->setObjectName("applySchedule");
        auto* error = new QLabel;
        error->setStyleSheet("color:#C62848;");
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
            QString message;
            source = nullptr;
            for (auto& row : rows) {
                bool active = row.day->isChecked();
                bool timed = active && row.timed->isChecked();
                row.timed->setEnabled(active && !row.timeRequired);
                row.start->setEnabled(timed);
                row.end->setEnabled(timed);
                if (active) ++selected;
                if (restricted_ && active && !timed) blocksDay = true;
                if (!timed) continue;
                if (!source) source = &row;
                if (row.start->time() >= row.end->time() && message.isEmpty())
                    message = row.day->text() + " cần giờ kết thúc sau giờ bắt đầu.";
            }
            copy->setText(source ? QString("Dùng giờ %1 cho các ngày đã chọn").arg(source->day->text())
                                 : QString("Dùng chung giờ cho các ngày đã chọn"));
            bool canCopy = source && source->start->time() < source->end->time() && selected > 1;
            if (canCopy) {
                for (auto& row : rows) {
                    if (row.day->isChecked() && (source->start->time() < row.start->minimumTime() ||
                                                source->end->time() > row.end->maximumTime())) canCopy = false;
                }
            }
            copy->setEnabled(canCopy);
            clear->setEnabled(selected > 0);
            QString hint = message;
            if (hint.isEmpty() && blocksDay) hint = "Ngày không đặt giờ sẽ giữ lịch cả ngày cho lớp này.";
            error->setText(hint);
            error->setVisible(!hint.isEmpty());
            apply->setEnabled(message.isEmpty() && (!restricted_ || selected > 0));
        };
        for (auto& row : rows) {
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
        if (dialog.exec() != QDialog::Accepted) return;

        QStringList values;
        for (auto& row : rows) {
            if (!row.day->isChecked()) continue;
            values << QString::fromStdString(ScheduleUtils::formatSlot({
                row.key, row.start->time().msecsSinceStartOfDay() / 60000,
                row.end->time().msecsSinceStartOfDay() / 60000, row.timed->isChecked()}));
        }
        schedule_ = values.join(',');
        updatePreview();
    }
};
