#include "task.h"

task::task() {

}

namespace {
constexpr const char *kRepeatModePrefix = "mode=";

QString modeToToken(TaskRepeatMode mode)
{
    switch (mode) {
    case TaskRepeatMode::BeforeDeadline:
        return "before";
    case TaskRepeatMode::AfterDeadline:
        return "after";
    case TaskRepeatMode::BeforeAndAfter:
        return "both";
    }
    return "after";
}
}

TaskRepeatMode GetTaskRepeatMode(const QString &storedValue)
{
    if (!storedValue.startsWith(kRepeatModePrefix)) {
        // Values written by older versions had only the schedule and behaved
        // as post-deadline reminders.
        return TaskRepeatMode::AfterDeadline;
    }

    const int separator = storedValue.indexOf('|');
    if (separator < 0) {
        return TaskRepeatMode::AfterDeadline;
    }

    const QString token = storedValue.mid(QString::fromLatin1(kRepeatModePrefix).size(),
                                          separator - QString::fromLatin1(kRepeatModePrefix).size());
    if (token == "before") return TaskRepeatMode::BeforeDeadline;
    if (token == "both") return TaskRepeatMode::BeforeAndAfter;
    return TaskRepeatMode::AfterDeadline;
}

QString GetTaskRepeatScheduleValue(const QString &storedValue)
{
    if (!storedValue.startsWith(kRepeatModePrefix)) {
        return storedValue;
    }

    const int separator = storedValue.indexOf('|');
    return separator >= 0 ? storedValue.mid(separator + 1) : QString();
}

QString EncodeTaskRepeatValue(TaskRepeatMode mode, const QString &scheduleValue)
{
    return QStringLiteral("mode=%1|%2").arg(modeToToken(mode), scheduleValue);
}

QString GetTaskRepeatModeText(TaskRepeatMode mode)
{
    switch (mode) {
    case TaskRepeatMode::BeforeDeadline:
        return "до дедлайна";
    case TaskRepeatMode::AfterDeadline:
        return "после дедлайна";
    case TaskRepeatMode::BeforeAndAfter:
        return "до и после дедлайна";
    }
    return "после дедлайна";
}

QString task::getDeadlineText() const
{
    QDateTime nowDate(QDateTime::currentDateTime());

    qint64 secs = nowDate.secsTo(deadline);

    int days = secs / 86400;
    int hours = (secs % 86400) / 3600;
    int mins = (secs % 3600) / 60;

    return QString("%1д %2ч %3м").arg(days).arg(hours).arg(mins);
}

QString task::getRepeatText() const
{
    switch (static_cast<TaskRepeatType>(repeat_type)) {
    case TaskRepeatType::Every10Min:
        return QString("Каждые 10 минут (%1)").arg(GetTaskRepeatModeText(GetTaskRepeatMode(repeat_value)));
    case TaskRepeatType::Every30Min:
        return QString("Каждые 30 минут (%1)").arg(GetTaskRepeatModeText(GetTaskRepeatMode(repeat_value)));
    case TaskRepeatType::Every1Hour:
        return QString("Каждый час (%1)").arg(GetTaskRepeatModeText(GetTaskRepeatMode(repeat_value)));
    case TaskRepeatType::Every3Hours:
        return QString("Каждые 3 часа (%1)").arg(GetTaskRepeatModeText(GetTaskRepeatMode(repeat_value)));
    case TaskRepeatType::Daily:
        return QString("Каждый день (%1, %2)")
            .arg(GetTaskRepeatScheduleValue(repeat_value).isEmpty() ? "время не указано" : GetTaskRepeatScheduleValue(repeat_value),
                 GetTaskRepeatModeText(GetTaskRepeatMode(repeat_value)));
    case TaskRepeatType::Weekly: {
        QStringList parts = GetTaskRepeatScheduleValue(repeat_value).split(';');
        int day = parts.value(0).toInt();
        QString time = parts.size() > 1 ? parts.value(1) : "";
        static const QStringList days = {"", "Пн", "Вт", "Ср", "Чт", "Пт", "Сб", "Вс"};
        QString dayName = (day >= 1 && day <= 7) ? days[day] : "";
        return QString("Каждую неделю (%1 %2, %3)")
            .arg(dayName, time, GetTaskRepeatModeText(GetTaskRepeatMode(repeat_value))).trimmed();
    }
    case TaskRepeatType::Monthly: {
        QStringList parts = GetTaskRepeatScheduleValue(repeat_value).split(';');
        int dayOfMonth = parts.value(0).toInt();
        QString time = parts.size() > 1 ? parts.value(1) : "";
        return QString("Каждый месяц (%1-го в %2, %3)")
            .arg(dayOfMonth).arg(time).arg(GetTaskRepeatModeText(GetTaskRepeatMode(repeat_value)));
    }
    case TaskRepeatType::Standard:
    default:
        return "По стандарту";
    }
}

