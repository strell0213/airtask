#ifndef DBMANAGER_H
#define DBMANAGER_H

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QDebug>

#include "../src/core/models/task.h"
#include "../src/core/models/projects.h"
#include "../src/core/models/setting.h"

class dbmanager
{
public:
    // Порядок для вкладки «Все» (отдельно от порядка внутри проекта)
    static constexpr int OrderProjectAll = -1;

private:
    QSqlDatabase m_db;
    void connectDatabase();
    QString m_nameDB;

public:
    dbmanager(QString nameDB);
    ~dbmanager();

    QString GetDatabaseFilePath() const;
    QString GetDatabaseDirPath() const;
    bool ChangeDatabasePath(const QString &newDir);

    void UpdateTasks(QVector<task> &m_tasks, int orderProjectId = OrderProjectAll);
    bool GetTaskById(int id, task &outTask);
    QString GetProjectNameById(int projectId);
    void AddTaskToDB(task newTask);
    void CompleteTask(bool complete, task &cTask);
    void UpdateTaskChanged(task t);
    void UpdateTaskLastNotified(int taskId, const QDateTime &dt);
    void DeleteTaskFromDB(task t);

    void AddTaskOrder(int taskId, int projectId, int numpp);
    void DeleteTaskOrder(int taskId, int projectId);
    void UpdateTaskOrder(int taskId, int orderProjectId, int order);
    void SetTaskOrder(int taskId, int orderProjectId, int numpp);
    int GetNextNumpp(int projectId);
    void NormalizeTaskOrder(int projectId);

    void UpdateProjects(QVector<projects> &projects);
    QVector<QString> GetListNameProjects();
    int GetFindProjectOrCreateID(QString name);
    int GetFindProject(QString name);
    int CreateProjectByName(QString name);
    void DeleteProjectFromDB(int pId);

    void UpdateSettings(QVector<setting> &settings);
    void CheckSettings(QVector<setting> &settings);
    void AddSetting(QString name, QString value);
    void UpdateSetting(setting s);

    // Telegram Bot Users
    struct TelegramUserInfo {
        int id = 0;
        qint64 chatId = 0;
        QString username;
        QString firstName;
        QString authDate;
    };

    QVector<qint64> GetTelegramSubscribers();
    QVector<TelegramUserInfo> GetTelegramUsers();
    bool AddTelegramUser(qint64 chatId, const QString &username, const QString &firstName);
    bool RemoveTelegramUser(qint64 chatId);
    bool IsTelegramUserAuthorized(qint64 chatId);

    // Telegram Category Notification Settings
    int GetTelegramUserIdByChatId(qint64 chatId);
    bool IsCategoryActiveForTelegramUser(qint64 chatId, int categoryId);
    bool SetCategoryActiveForTelegramUser(qint64 chatId, int categoryId, bool active);
    bool ToggleCategoryActiveForTelegramUser(qint64 chatId, int categoryId);
    QVector<qint64> GetTelegramSubscribersForCategory(int categoryId);
};

#endif // DBMANAGER_H

