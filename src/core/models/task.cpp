#include "task.h"

task::task() {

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
        return "Каждые 10 минут";
    case TaskRepeatType::Every30Min:
        return "Каждые 30 минут";
    case TaskRepeatType::Every1Hour:
        return "Каждый час";
    case TaskRepeatType::Every3Hours:
        return "Каждые 3 часа";
    case TaskRepeatType::Daily:
        return QString("Каждый день (%1)").arg(repeat_value.isEmpty() ? "время не указано" : repeat_value);
    case TaskRepeatType::Weekly: {
        QStringList parts = repeat_value.split(';');
        int day = parts.value(0).toInt();
        QString time = parts.size() > 1 ? parts.value(1) : "";
        static const QStringList days = {"", "Пн", "Вт", "Ср", "Чт", "Пт", "Сб", "Вс"};
        QString dayName = (day >= 1 && day <= 7) ? days[day] : "";
        return QString("Каждую неделю (%1 %2)").arg(dayName, time).trimmed();
    }
    case TaskRepeatType::Monthly: {
        QStringList parts = repeat_value.split(';');
        int dayOfMonth = parts.value(0).toInt();
        QString time = parts.size() > 1 ? parts.value(1) : "";
        return QString("Каждый месяц (%1-го в %2)").arg(dayOfMonth).arg(time);
    }
    case TaskRepeatType::Standard:
    default:
        return "По стандарту";
    }
}

