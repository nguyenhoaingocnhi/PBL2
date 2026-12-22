#pragma once

#include "Vector.h"
#include <QWidget>

class Student;
class Tutor;
class TutoringClass;
class ContractPage;
class QLabel;

class StatisticsView final : public QWidget {
    Q_OBJECT
public:
    explicit StatisticsView(QWidget* parent = nullptr);
    void refresh(Vector<Student*>& students, Vector<Tutor*>& tutors,
                 Vector<TutoringClass*>& classes, int receivingTutors,
                 int lockedClassCount, ContractPage* contractPage);

signals:
    void refreshRequested();

private:
    class StateCard;
    class Bars;
    class Plot;
    QLabel *matchRate_, *receiving_, *contractCount_, *monthlyPaid_;
    StateCard *students_, *tutors_, *classes_, *contracts_;
    Bars *studentSubjects_, *tutorSubjects_;
    Plot *grades_, *starts_, *revenue_;
    QLabel* period_;
    QLabel* ledgerNotice_;
};
