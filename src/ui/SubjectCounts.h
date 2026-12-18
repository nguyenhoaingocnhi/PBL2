#pragma once

#include "SubjectUtils.h"
#include <QMap>
#include <QSet>
#include <QString>

using namespace std;

// A person contributes at most once per subject, even if an old profile
// lists multiple spellings, e.g. "Ly", "Lý" and "Vật lý".
struct SubjectCounts {
    QMap<QString, int> students, tutors;
    QMap<QString, QString> names;

    void count(Vector<string> subjects, QMap<QString, int>& target) {
        static const QMap<QString, QString> labels = {
            {"toan","Toán"}, {"van","Ngữ văn"}, {"anh","Tiếng Anh"}, {"ly","Vật lý"},
            {"hoa","Hóa học"}, {"sinh","Sinh học"}, {"su","Lịch sử"}, {"dia","Địa lý"},
            {"tieng viet","Tiếng Việt"}, {"tin hoc","Tin học"}, {"cong nghe","Công nghệ"},
            {"khoa hoc tu nhien","Khoa học tự nhiên"}, {"giao duc cong dan","Giáo dục công dân"},
            {"am nhac","Âm nhạc"}, {"my thuat","Mỹ thuật"}
        };
        QSet<QString> seen;
        for (auto& raw : subjects) {
            auto key = QString::fromStdString(SubjectUtils::canonical(raw));
            if (key.isEmpty() || seen.contains(key)) continue;
            seen.insert(key);
            if (!names.contains(key)) names[key] = labels.value(key, QString::fromStdString(raw).trimmed());
            ++target[key];
        }
    }
};
