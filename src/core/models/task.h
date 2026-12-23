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

enum class TaskRepeatMode : int {
    BeforeDeadline = 0,
    AfterDeadline = 1,
    BeforeAndAfter = 2
};

// repeat_value historically contained only the schedule value (for example
// "09:00" or "1;09:00").  The mode is now stored as a small prefix so old
// databases remain readable without a runtime schema migration.
TaskRepeatMode GetTaskRepeatMode(const QString &storedValue);
QString GetTaskRepeatScheduleValue(const QString &storedValue);
QString EncodeTaskRepeatValue(TaskRepeatMode mode, const QString &scheduleValue);
QString GetTaskRepeatModeText(TaskRepeatMode mode);

class task
{
private:

public:
    int id = 0;
    int project_id = -1;
    QString title;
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

