#ifndef TASK_H
#define TASK_H

#include <QString>
#include <QDateTime>

enum class TaskRepeatType : int {
    Standard = 0,   // "По стандарту"
    Every10Min = 1,  // "Каждые 10 минут"
    Every30Min = 2,  // "Каждые 30 минут"
    Every1Hour = 3,  // "Каждый час"
    Every3Hours = 4, // "Каждые 3 часа"
    Daily = 5,       // "Каждый день"
    Weekly = 6,      // "Каждую неделю"
    Monthly = 7      // "Каждый месяц"
};

class task
{
private:

public:
    int id;
    int project_id;
    int id = 0;
    int project_id = -1;
    QString title;
    int numpp;
    bool is_completed;
    int numpp = 0;
    bool is_completed = false;
    QDateTime deadline;
    QString tags;
    int repeat_type = 0;
    QString repeat_value;
    QDateTime last_notified;

    task();

    QString getDeadlineText() const;
    QString getRepeatText() const;
};

#endif // TASK_H

