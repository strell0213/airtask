#include "dbmanager.h"
#include <QFileInfo>
#include <QCoreApplication>
#include <QDir>

dbmanager::dbmanager(QString nameDB)
{
    m_nameDB = nameDB;
    connectDatabase();
}

dbmanager::~dbmanager()
{
    if (m_db.isOpen()) {
        m_db.close();
    }
}

void dbmanager::connectDatabase()
{
    QString dbPath = m_nameDB;
    if (QFileInfo(dbPath).isRelative()) {
        dbPath = QDir(QCoreApplication::applicationDirPath()).filePath(m_nameDB);
    }

    QFileInfo fi(dbPath);
    QDir().mkpath(fi.absolutePath());

    if (QSqlDatabase::contains(QSqlDatabase::defaultConnection)) {
        m_db = QSqlDatabase::database(QSqlDatabase::defaultConnection);
    } else {
        m_db = QSqlDatabase::addDatabase("QSQLITE");
    }

    m_db.setDatabaseName(dbPath);

    if (!m_db.open()) {
        qDebug() << "Ошибка подключения: " << m_db.lastError().text();
        return;
    }

    QSqlQuery initQuery(m_db);
    initQuery.exec(
        "CREATE TABLE IF NOT EXISTS telegram_users ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  chat_id INTEGER UNIQUE NOT NULL,"
        "  username TEXT,"
        "  first_name TEXT,"
        "  auth_date DATETIME DEFAULT CURRENT_TIMESTAMP"
        ");"
    );
    initQuery.exec(
        "CREATE TABLE IF NOT EXISTS telegram_users_categories ("
        "  IDTUC INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  IDTgUsers INTEGER NOT NULL,"
        "  IDCategory INTEGER NOT NULL,"
        "  Active BOOLEAN DEFAULT 1"
        ");"
    );

    // Миграция таблицы tasks: добавление полей для повторения уведомлений
    QSqlQuery checkColQuery(m_db);
    checkColQuery.exec("PRAGMA table_info(tasks)");
    QSet<QString> taskCols;
    while (checkColQuery.next()) {
        taskCols.insert(checkColQuery.value("name").toString().toLower());
    }
    if (!taskCols.contains("repeat_type")) {
        initQuery.exec("ALTER TABLE tasks ADD COLUMN repeat_type INTEGER DEFAULT 0");
    }
    if (!taskCols.contains("repeat_value")) {
        initQuery.exec("ALTER TABLE tasks ADD COLUMN repeat_value TEXT DEFAULT ''");
    }
    if (!taskCols.contains("last_notified")) {
        initQuery.exec("ALTER TABLE tasks ADD COLUMN last_notified DATETIME DEFAULT NULL");
    }

    qDebug() << "Путь к БД:" << QFileInfo(m_db.databaseName()).absoluteFilePath();
    qDebug() << "База данных успешно подключена!";
}

QString dbmanager::GetDatabaseFilePath() const
{
    QString path = m_nameDB;
    if (QFileInfo(path).isRelative()) {
        path = QDir(QCoreApplication::applicationDirPath()).filePath(m_nameDB);
    }
    return QFileInfo(path).absoluteFilePath();
}

QString dbmanager::GetDatabaseDirPath() const
{
    return QFileInfo(GetDatabaseFilePath()).absolutePath();
}

bool dbmanager::ChangeDatabasePath(const QString &newDir)
{
    QDir targetDir(newDir);
    if (!targetDir.exists()) {
        if (!targetDir.mkpath(".")) {
            qDebug() << "Не удалось создать целевую папку:" << newDir;
            return false;
        }
    }

    QString currentFilePath = GetDatabaseFilePath();
    QString targetFilePath = QFileInfo(targetDir.filePath("airtask.db")).absoluteFilePath();

    if (QFileInfo(currentFilePath).absoluteFilePath() == targetFilePath) {
        return true;
    }

    // Close current connection
    if (m_db.isOpen()) {
        m_db.close();
    }
    m_db = QSqlDatabase();
    QSqlDatabase::removeDatabase(QSqlDatabase::defaultConnection);

    // If the new folder already has airtask.db, connect to it directly without transferring
    if (QFile::exists(targetFilePath)) {
        qDebug() << "В выбранной папке уже существует база данных, подключаемся к ней:" << targetFilePath;
    } else if (QFile::exists(currentFilePath)) {
        // Otherwise transfer existing database file to the new destination
        if (QFile::copy(currentFilePath, targetFilePath)) {
            QFile::remove(currentFilePath);
            qDebug() << "База данных успешно перемещена в:" << targetFilePath;
        } else {
            qDebug() << "Ошибка копирования базы данных в:" << targetFilePath;
            // Rollback
            m_nameDB = currentFilePath;
            connectDatabase();
            return false;
        }
    }

    m_nameDB = targetFilePath;
    connectDatabase();
    return m_db.isOpen();
}

void dbmanager::UpdateTasks(QVector<task> &tasks, int orderProjectId)
{
    tasks.clear();
    QSqlQuery query;
    query.prepare(
        "SELECT "
        "  t.id, "
        "  t.project_id, "
        "  t.title, "
        "  COALESCE(o.numpp, -1) AS numpp, "
        "  t.is_completed, "
        "  t.deadline, "
        "  t.tags "
        "  t.tags, "
        "  t.repeat_type, "
        "  t.repeat_value, "
        "  t.last_notified "
        "FROM tasks t "
        "LEFT JOIN task_order o "
        "  ON o.task_id = t.id AND o.project_id = :order_pid "
        "ORDER BY "
        "  (o.numpp IS NULL) ASC, "
        "  o.numpp ASC, "
        "  t.id ASC");
    query.bindValue(":order_pid", orderProjectId);

    if (!query.exec()) {
        qDebug() << "Ошибка запроса:" << query.lastError().text();
        return;
    }

    while(query.next())
    {
        task taskNew;
        taskNew.id = query.value("id").toInt();
        taskNew.project_id = query.value("project_id").toInt();
        taskNew.title = query.value("title").toString();
        taskNew.numpp = query.value("numpp").toInt();
        taskNew.is_completed = query.value("is_completed").toBool();
        taskNew.deadline = query.value("deadline").toDateTime();
        taskNew.tags = query.value("tags").toString();
        taskNew.repeat_type = query.value("repeat_type").toInt();
        taskNew.repeat_value = query.value("repeat_value").toString();
        taskNew.last_notified = query.value("last_notified").toDateTime();

        tasks.push_back(taskNew);
    }
}

bool dbmanager::GetTaskById(int id, task &outTask)
{
    QSqlQuery query(m_db);
    query.prepare("SELECT id, project_id, title, is_completed, deadline, tags FROM tasks WHERE id = :id LIMIT 1");
    query.prepare("SELECT id, project_id, title, is_completed, deadline, tags, repeat_type, repeat_value, last_notified FROM tasks WHERE id = :id LIMIT 1");
    query.bindValue(":id", id);
    if (query.exec() && query.next()) {
        outTask.id = query.value("id").toInt();
        outTask.project_id = query.value("project_id").toInt();
        outTask.title = query.value("title").toString();
        outTask.is_completed = query.value("is_completed").toBool();
        outTask.deadline = query.value("deadline").toDateTime();
        outTask.tags = query.value("tags").toString();
        outTask.repeat_type = query.value("repeat_type").toInt();
        outTask.repeat_value = query.value("repeat_value").toString();
        outTask.last_notified = query.value("last_notified").toDateTime();
        return true;
    }
    return false;
}

QString dbmanager::GetProjectNameById(int projectId)
{
    if (projectId <= 0) return "Без категории";
    QSqlQuery query(m_db);
    query.prepare("SELECT name FROM projects WHERE id = :id LIMIT 1");
    query.bindValue(":id", projectId);
    if (query.exec() && query.next()) {
        QString name = query.value("name").toString().trimmed();
        if (!name.isEmpty()) return name;
    }
    return "Без категории";
}

QVector<QString> dbmanager::GetListNameProjects()
{
    QVector<QString> names;

    QSqlQuery query;
    if (!query.exec("SELECT DISTINCT name FROM projects WHERE name IS NOT NULL AND TRIM(name) != '' ORDER BY id ASC")) {
        qDebug() << "Ошибка запроса:" << query.lastError().text();
        return {};
    }

    while(query.next())
    {
        QString name = query.value("name").toString().trimmed();
        if (!name.isEmpty()) {
            names.push_back(name);
        }
    }

    return names;
}

void dbmanager::AddTaskToDB(task newTask)
{
    QSqlQuery query;
    QSqlQuery query(m_db);

    query.prepare("INSERT INTO tasks (title, project_id, tags, deadline) "
                  "VALUES (:title, :project_id, :tags, :deadline)");
    query.prepare("INSERT INTO tasks (title, project_id, tags, deadline, repeat_type, repeat_value, last_notified) "
                  "VALUES (:title, :project_id, :tags, :deadline, :repeat_type, :repeat_value, :last_notified)");

    query.bindValue(":title", newTask.title);
    query.bindValue(":project_id", newTask.project_id);
    query.bindValue(":tags", newTask.tags);
    query.bindValue(":deadline", newTask.deadline);
    query.bindValue(":deadline", newTask.deadline.isValid() ? newTask.deadline : QVariant(QMetaType(QMetaType::QDateTime)));
    query.bindValue(":repeat_type", newTask.repeat_type);
    query.bindValue(":repeat_value", newTask.repeat_value);
    query.bindValue(":last_notified", newTask.last_notified.isValid() ? newTask.last_notified : QVariant(QMetaType(QMetaType::QDateTime)));

    if (!query.exec()) {
        qDebug() << "INSERT Error:" << query.lastError().text();
    } else {
        qDebug() << "Task added successfully!";

        int taskId = query.lastInsertId().toInt();
        int next = GetNextNumpp(newTask.project_id);
        AddTaskOrder(taskId, newTask.project_id, next);
        if (newTask.project_id != OrderProjectAll) {
            AddTaskOrder(taskId, OrderProjectAll, GetNextNumpp(OrderProjectAll));
        }
    }
}

void dbmanager::UpdateTaskChanged(task t)
{
    QSqlQuery query;
    QSqlQuery query(m_db);

    query.prepare("UPDATE tasks SET "
                  "title = :title,"
                  "tags = :tags,"
                  "deadline = :deadline"
                  "deadline = :deadline,"
                  "repeat_type = :repeat_type,"
                  "repeat_value = :repeat_value"
                  " WHERE id = :id");

    query.bindValue(":title", t.title);
    query.bindValue(":tags", t.tags);
    query.bindValue(":deadline", t.deadline);
    query.bindValue(":deadline", t.deadline.isValid() ? t.deadline : QVariant(QMetaType(QMetaType::QDateTime)));
    query.bindValue(":repeat_type", t.repeat_type);
    query.bindValue(":repeat_value", t.repeat_value);
    query.bindValue(":id", t.id);

    if(!query.exec())
    {
        qDebug() << "UPDATE Error:" << query.lastError().text();
    }
    else return;
}

void dbmanager::UpdateTaskLastNotified(int taskId, const QDateTime &dt)
{
    QSqlQuery query(m_db);
    query.prepare("UPDATE tasks SET last_notified = :last_notified WHERE id = :id");
    query.bindValue(":last_notified", dt.isValid() ? dt : QVariant(QMetaType(QMetaType::QDateTime)));
    query.bindValue(":id", taskId);
    if (!query.exec()) {
        qDebug() << "UpdateTaskLastNotified Error:" << query.lastError().text();
    }
}

void dbmanager::DeleteTaskFromDB(task t)
{
    QSqlQuery query;

    DeleteTaskOrder(t.id, t.project_id);
    DeleteTaskOrder(t.id, OrderProjectAll);

    query.prepare("DELETE FROM tasks WHERE id = :id");

    query.bindValue(":id", t.id);

    if (!query.exec()) {
        qDebug() << "DELETE Error:" << query.lastError().text();
    } else {
        qDebug() << "Task deleted successfully!";
    }

    NormalizeTaskOrder(t.project_id);
    NormalizeTaskOrder(OrderProjectAll);
}

void dbmanager::CompleteTask(bool complete, task &ctask)
{
    QSqlQuery query;
    query.prepare("UPDATE tasks "
                  "SET is_completed = :is_completed "
                  "WHERE id = :id");
    query.bindValue(":is_completed", complete);
    query.bindValue(":id", ctask.id);


    if (!query.exec()) {
        qDebug() << "UPDATE tasks Error:" << query.lastError().text();
    }
    else
    {
        ctask.is_completed = complete;
        return;
    }
}

void dbmanager::SetTaskOrder(int taskId, int orderProjectId, int numpp)
{
    QSqlQuery check;
    check.prepare(
        "SELECT 1 FROM task_order "
        "WHERE task_id = :tid AND project_id = :pid LIMIT 1");
    check.bindValue(":tid", taskId);
    check.bindValue(":pid", orderProjectId);

    if (!check.exec()) {
        qDebug() << "SELECT task_order Error:" << check.lastError().text();
        return;
    }

    if (check.first())
        UpdateTaskOrder(taskId, orderProjectId, numpp);
    else
        AddTaskOrder(taskId, orderProjectId, numpp);
}

void dbmanager::AddTaskOrder(int taskId, int projectId, int numpp)
{
    QSqlQuery query;
    query.prepare("INSERT INTO task_order (task_id, project_id, numpp) "
                  "VALUES (:tid, :pid, :numpp)");
    query.bindValue(":tid", taskId);
    query.bindValue(":pid", projectId);
    query.bindValue(":numpp", numpp);

    if (!query.exec()) {
        qDebug() << "INSERT task_order Error:" << query.lastError().text();
    }
}

void dbmanager::DeleteTaskOrder(int taskId, int projectId)
{
    QSqlQuery query;
    query.prepare("DELETE FROM task_order WHERE task_id = :tid AND project_id = :pid");
    query.bindValue(":tid", taskId);
    query.bindValue(":pid", projectId);

    if (!query.exec()) {
        qDebug() << "DELETE task_order Error:" << query.lastError().text();
    }
}

void dbmanager::UpdateTaskOrder(int taskId, int projectId, int order)
{
    QSqlQuery query;
    query.prepare("UPDATE task_order "
                  "SET numpp = :numpp "
                  "WHERE task_id = :tid AND project_id = :pid");
    query.bindValue(":numpp", order);
    query.bindValue(":tid", taskId);
    query.bindValue(":pid", projectId);

    if (!query.exec()) {
        qDebug() << "UPDATE task_order Error:" << query.lastError().text();
    }
}

int dbmanager::GetNextNumpp(int projectId)
{
    QSqlQuery query;
    query.prepare("SELECT MAX(numpp) AS max_numpp FROM task_order WHERE project_id = :pid");
    query.bindValue(":pid", projectId);

    if (!query.exec()) {
        qDebug() << "SELECT MAX(numpp) Error:" << query.lastError().text();
        return 0;
    }

    if (!query.first()) return 0;
    if (query.isNull("max_numpp")) return 0;

    return query.value("max_numpp").toInt() + 1;
}

void dbmanager::NormalizeTaskOrder(int orderProjectId)
{
    {
        QSqlQuery cleanup;
        if (orderProjectId == OrderProjectAll) {
            cleanup.prepare(
                "DELETE FROM task_order "
                "WHERE project_id = :pid "
                "  AND task_id NOT IN (SELECT id FROM tasks)");
        } else {
            cleanup.prepare(
                "DELETE FROM task_order "
                "WHERE project_id = :pid "
                "  AND task_id NOT IN (SELECT id FROM tasks WHERE project_id = :pid)");
        }
        cleanup.bindValue(":pid", orderProjectId);
        if (!cleanup.exec()) {
            qDebug() << "CLEANUP task_order Error:" << cleanup.lastError().text();
        }
    }

    QSqlQuery query;
    if (orderProjectId == OrderProjectAll) {
        query.prepare(
            "SELECT "
            "  t.id AS task_id, "
            "  o.numpp AS numpp "
            "FROM tasks t "
            "LEFT JOIN task_order o "
            "  ON o.task_id = t.id AND o.project_id = :pid "
            "ORDER BY "
            "  (o.numpp IS NULL) ASC, "
            "  o.numpp ASC, "
            "  t.id ASC");
    } else {
        query.prepare(
            "SELECT "
            "  t.id AS task_id, "
            "  o.numpp AS numpp "
            "FROM tasks t "
            "LEFT JOIN task_order o "
            "  ON o.task_id = t.id AND o.project_id = :pid "
            "WHERE t.project_id = :pid "
            "ORDER BY "
            "  (o.numpp IS NULL) ASC, "
            "  o.numpp ASC, "
            "  t.id ASC");
    }
    query.bindValue(":pid", orderProjectId);

    if (!query.exec()) {
        qDebug() << "NormalizeTaskOrder SELECT Error:" << query.lastError().text();
        return;
    }

    int idx = 0;
    while (query.next()) {
        int tid = query.value("task_id").toInt();
        SetTaskOrder(tid, orderProjectId, idx);
        idx++;
    }
}

void dbmanager::UpdateProjects(QVector<projects> &m_projects)
{
    m_projects.clear();
    QSqlQuery query;
    if (!query.exec("SELECT * FROM projects")) {
        qDebug() << "Ошибка запроса:" << query.lastError().text();
        return;
    }

    while(query.next())
    {
        projects p;
        p.id = query.value("id").toInt();
        p.name = query.value("name").toString();
        p.color = query.value("color").toString();

        m_projects.push_back(p);
    }
}

int dbmanager::GetFindProjectOrCreateID(QString name)
{
    QString trimmedName = name.trimmed();
    if (trimmedName.isEmpty()) return -1;

    int findId = GetFindProject(trimmedName);
    if(findId >= 0) return findId;

    int createId = CreateProjectByName(trimmedName);
    if(createId >= 0) return createId;

    return -1;
}

int dbmanager::GetFindProject(QString name)
{
    QString trimmedName = name.trimmed();
    if (trimmedName.isEmpty()) return -1;

    QSqlQuery query;
    query.prepare("SELECT id FROM projects WHERE TRIM(name) = :name COLLATE NOCASE LIMIT 1");
    query.bindValue(":name", trimmedName);
    if (!query.exec()) {
        qDebug() << "Ошибка запроса:" << query.lastError().text();
        return -1;
    }

    if (!query.first()) return -1;

    int res = query.value("id").toInt();
    return res;
}

int dbmanager::CreateProjectByName(QString name)
{
    QString trimmedName = name.trimmed();
    if (trimmedName.isEmpty()) return -1;

    QSqlQuery query;
    query.prepare("INSERT INTO projects (name) VALUES (:name)");
    query.bindValue(":name", trimmedName);

    if (!query.exec()) {
        qDebug() << "INSERT Error:" << query.lastError().text();
        return -1;
    } else {
        return query.lastInsertId().toInt();
    }
}

void dbmanager::DeleteProjectFromDB(int pId)
{
    QSqlQuery query;
    query.prepare("DELETE FROM projects WHERE id = :id");
    query.bindValue(":id", pId);

    if (!query.exec()) {
        qDebug() << "DELETE Error:" << query.lastError().text();
        return;
    }
}

void dbmanager::UpdateSettings(QVector<setting> &settings)
{
    settings.clear();

    QSqlQuery query;
    if (!query.exec("SELECT * FROM settings")) {
        qDebug() << "Ошибка запроса:" << query.lastError().text();
        return;
    }

    while(query.next())
    {
        setting s;
        s.ID = query.value("ID").toInt();
        s.SKey = query.value("SKey").toString();
        s.SValue = query.value("SValue").toString();

        settings.push_back(s);
    }

    CheckSettings(settings);
}

void dbmanager::CheckSettings(QVector<setting> &settings)
{
    Q_UNUSED(settings);
    // Локальные настройки (OpacityApp, PosWindowX, PosWindowY, Notify, StartUp)
    // теперь хранятся в Settings.ini через settingsmanager.
}

void dbmanager::AddSetting(QString name, QString value)
{
    QSqlQuery query;

    query.prepare("INSERT INTO settings (SKey, SValue) VALUES (:key, :value)");
    query.bindValue(":key", name);
    query.bindValue(":value", value);

    if (!query.exec()) {
        qDebug() << "INSERT Error:" << query.lastError().text();
        return;
    } else {
        return;
    }
}

void dbmanager::UpdateSetting(setting s)
{
    QSqlQuery query;

    query.prepare("UPDATE settings SET SValue = :value WHERE SKey = :key");
    query.bindValue(":key", s.SKey);
    query.bindValue(":value", s.SValue);

    if (!query.exec()) {
        qDebug() << "UPDATE Error:" << query.lastError().text();
        return;
    } else {
        return;
    }
}

QVector<qint64> dbmanager::GetTelegramSubscribers()
{
    QVector<qint64> list;
    QSqlQuery query(m_db);
    query.prepare("SELECT chat_id FROM telegram_users");
    if (query.exec()) {
        while (query.next()) {
            list.append(query.value("chat_id").toLongLong());
        }
    } else {
        qDebug() << "GetTelegramSubscribers Error:" << query.lastError().text();
    }
    return list;
}

QVector<dbmanager::TelegramUserInfo> dbmanager::GetTelegramUsers()
{
    QVector<TelegramUserInfo> list;
    QSqlQuery query(m_db);
    query.prepare("SELECT id, chat_id, username, first_name, auth_date FROM telegram_users ORDER BY id DESC");
    if (query.exec()) {
        while (query.next()) {
            TelegramUserInfo user;
            user.id = query.value("id").toInt();
            user.chatId = query.value("chat_id").toLongLong();
            user.username = query.value("username").toString();
            user.firstName = query.value("first_name").toString();
            user.authDate = query.value("auth_date").toString();
            list.append(user);
        }
    } else {
        qDebug() << "GetTelegramUsers Error:" << query.lastError().text();
    }
    return list;
}

bool dbmanager::AddTelegramUser(qint64 chatId, const QString &username, const QString &firstName)
{
    QSqlQuery query(m_db);
    query.prepare("INSERT OR REPLACE INTO telegram_users (chat_id, username, first_name, auth_date) "
                  "VALUES (:chat_id, :username, :first_name, datetime('now', 'localtime'))");
    query.bindValue(":chat_id", chatId);
    query.bindValue(":username", username);
    query.bindValue(":first_name", firstName);

    if (!query.exec()) {
        qDebug() << "AddTelegramUser Error:" << query.lastError().text();
        return false;
    }
    return true;
}

bool dbmanager::RemoveTelegramUser(qint64 chatId)
{
    QSqlQuery query(m_db);
    query.prepare("DELETE FROM telegram_users WHERE chat_id = :chat_id");
    query.bindValue(":chat_id", chatId);

    if (!query.exec()) {
        qDebug() << "RemoveTelegramUser Error:" << query.lastError().text();
        return false;
    }
    return true;
}

bool dbmanager::IsTelegramUserAuthorized(qint64 chatId)
{
    QSqlQuery query(m_db);
    query.prepare("SELECT COUNT(*) FROM telegram_users WHERE chat_id = :chat_id");
    query.bindValue(":chat_id", chatId);

    if (query.exec() && query.next()) {
        return query.value(0).toInt() > 0;
    }
    return false;
}

int dbmanager::GetTelegramUserIdByChatId(qint64 chatId)
{
    QSqlQuery query(m_db);
    query.prepare("SELECT id FROM telegram_users WHERE chat_id = :chat_id LIMIT 1");
    query.bindValue(":chat_id", chatId);
    if (query.exec() && query.next()) {
        return query.value("id").toInt();
    }
    return -1;
}

bool dbmanager::IsCategoryActiveForTelegramUser(qint64 chatId, int categoryId)
{
    int userId = GetTelegramUserIdByChatId(chatId);
    if (userId <= 0) return true;

    QSqlQuery query(m_db);
    query.prepare("SELECT Active FROM telegram_users_categories WHERE IDTgUsers = :userId AND IDCategory = :categoryId");
    query.bindValue(":userId", userId);
    query.bindValue(":categoryId", categoryId);

    if (query.exec() && query.next()) {
        return query.value("Active").toBool();
    }

    // Если нет записи в telegram_users_categories по пользователю телеграма и категории - значит запись добавляется и автоматически активна
    QSqlQuery insertQuery(m_db);
    insertQuery.prepare("INSERT INTO telegram_users_categories (IDTgUsers, IDCategory, Active) VALUES (:userId, :categoryId, 1)");
    insertQuery.bindValue(":userId", userId);
    insertQuery.bindValue(":categoryId", categoryId);
    insertQuery.exec();

    return true;
}

bool dbmanager::SetCategoryActiveForTelegramUser(qint64 chatId, int categoryId, bool active)
{
    int userId = GetTelegramUserIdByChatId(chatId);
    if (userId <= 0) return false;

    QSqlQuery checkQuery(m_db);
    checkQuery.prepare("SELECT IDTUC FROM telegram_users_categories WHERE IDTgUsers = :userId AND IDCategory = :categoryId");
    checkQuery.bindValue(":userId", userId);
    checkQuery.bindValue(":categoryId", categoryId);

    if (checkQuery.exec() && checkQuery.next()) {
        QSqlQuery updateQuery(m_db);
        updateQuery.prepare("UPDATE telegram_users_categories SET Active = :active WHERE IDTgUsers = :userId AND IDCategory = :categoryId");
        updateQuery.bindValue(":active", active ? 1 : 0);
        updateQuery.bindValue(":userId", userId);
        updateQuery.bindValue(":categoryId", categoryId);
        return updateQuery.exec();
    } else {
        QSqlQuery insertQuery(m_db);
        insertQuery.prepare("INSERT INTO telegram_users_categories (IDTgUsers, IDCategory, Active) VALUES (:userId, :categoryId, :active)");
        insertQuery.bindValue(":userId", userId);
        insertQuery.bindValue(":categoryId", categoryId);
        insertQuery.bindValue(":active", active ? 1 : 0);
        return insertQuery.exec();
    }
}

bool dbmanager::ToggleCategoryActiveForTelegramUser(qint64 chatId, int categoryId)
{
    bool current = IsCategoryActiveForTelegramUser(chatId, categoryId);
    bool next = !current;
    SetCategoryActiveForTelegramUser(chatId, categoryId, next);
    return next;
}

QVector<qint64> dbmanager::GetTelegramSubscribersForCategory(int categoryId)
{
    QVector<qint64> result;
    QVector<qint64> allSubs = GetTelegramSubscribers();
    for (qint64 cid : allSubs) {
        if (categoryId <= 0 || IsCategoryActiveForTelegramUser(cid, categoryId)) {
            result.append(cid);
        }
    }
    return result;
}