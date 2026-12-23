#ifndef TELEGRAMBOT_H
#define TELEGRAMBOT_H

#include <QObject>
#include <QString>
#include <QVector>
#include <QTimer>
#include <QDateTime>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <functional>

#include <QHash>
#include "inotifier.h"
#include "dbmanager.h"
#include "settingsmanager.h"

enum class BotState {
    Stopped,
    Connecting,
    Running,
    Reconnecting
};

enum class TaskCreationStep {
    None,
    WaitingForTitle,
    WaitingForTags,
    WaitingForCategory,
    WaitingForDeadline,
    WaitingForRepeat
};

struct TaskCreationSession {
    TaskCreationStep step = TaskCreationStep::None;
    QString title;
    QString tags;
    int projectId = -1;
    QString projectName;
    QDateTime deadline;
    QVector<projects> availableProjects;
};

enum class TaskEditField {
    None,
    Title,
    Tags,
    Deadline,
    Repeat
};

struct TaskEditSession {
    int taskId = 0;
    TaskEditField field = TaskEditField::None;
};

class TelegramBot : public QObject, public INotifier
{
    Q_OBJECT

public:
    static constexpr int MAX_RECONNECT_ATTEMPTS = 5;
    static constexpr int RECONNECT_DELAY_SEC = 3;

    explicit TelegramBot(dbmanager *dbMgr, settingsmanager *settingsMgr, QObject *parent = nullptr);
    ~TelegramBot() override;

    // Реализация полиморфного интерфейса INotifier
    void ShowMessage(const QString &title, const QString &message) override;
    void ShowMessage(const QString &title, const QString &message, int projectId) override;
    bool SendTaskReminder(const QString &title,
                          const QString &message,
                          int projectId,
                          const std::function<void(bool)> &completion);
    void NotifyTaskCreated(const task &newTask, const QString &categoryName);

    void StartBot();
    void StopBot();
    bool IsRunning() const;

    BotState GetState() const { return m_state; }
    QString GetStatusText() const { return m_statusText; }
    QString GetAuthCode() const { return m_authCode; }
    int GetRemainingCodeSeconds() const;
    QString GetBotUsername() const { return m_botUsername; }

    void SetToken(const QString &token);
    QString GetToken() const;

    void GenerateNewAuthCode();
    void UnbindUser(qint64 chatId);
    QVector<QString> GetLogHistory() const { return m_logHistory; }

signals:
    void stateChanged(BotState state, const QString &statusText);
    void authCodeChanged(const QString &newCode, int remainingSeconds);
    void userSubscribed(const QString &username, qint64 chatId);
    void logMessage(const QString &msg);
    void taskAdded();

private slots:
    void onPollFinished();
    void onPollTimeout();
    void onCodeTimerTick();

private:
    void pollUpdates();
    void scheduleRetry(int delayMs);
    void restartApplication();
    void fetchBotInfo();
    void processUpdate(const QJsonObject &updateObj);
    void processMessage(const QJsonObject &msgObj);
    void sendMessage(qint64 chatId, const QString &text, const QJsonObject &customReplyMarkup = QJsonObject());
    void sendMessageWithResult(qint64 chatId,
                               const QString &text,
                               const QJsonObject &customReplyMarkup,
                               const std::function<void(bool)> &completion);
    QString getRepeatHelpText() const;
    void setState(BotState state, const QString &statusText);
    void log(const QString &text);

    QJsonObject getMainReplyKeyboard() const;
    QJsonObject getCancelReplyKeyboard() const;
    QJsonObject getDeadlineSuggestionReplyKeyboard() const;
    QJsonObject getCategoriesInlineKeyboard(int page = 1) const;
    QVector<QPair<int, QString>> getAvailableCategories() const;
    void handleTaskCreationStep(qint64 chatId, const QString &text);
    void cancelTaskCreation(qint64 chatId, bool notifyUser = true);

    void processCallbackQuery(const QJsonObject &cbObj);
    void answerCallbackQuery(const QString &callbackQueryId, const QString &text = QString());
    void showTaskDetails(qint64 chatId, int taskId, int userIndex);
    QJsonObject getTaskInlineKeyboard(int taskId, bool isCompleted = false) const;
    QJsonObject getSettingsInlineKeyboard() const;
    QJsonObject getCategorySettingsInlineKeyboard(qint64 chatId) const;
    void editMessageText(qint64 chatId, qint64 messageId, const QString &text, const QJsonObject &replyMarkup = QJsonObject());
    void editMessageReplyMarkup(qint64 chatId, qint64 messageId, const QJsonObject &replyMarkup);
    void handleTaskEditStep(qint64 chatId, const QString &text);

    dbmanager *m_dbManager = nullptr;
    settingsmanager *m_settingsManager = nullptr;
    QNetworkAccessManager *m_networkManager = nullptr;
    QNetworkReply *m_currentPollReply = nullptr;

    QString m_token;
    QString m_botUsername;
    QString m_authCode;
    QDateTime m_codeExpiresAt;

    QTimer *m_authCodeTimer = nullptr;
    QTimer *m_pollRetryTimer = nullptr;
    QTimer *m_watchdogTimer = nullptr;

    qint64 m_lastUpdateId = 0;
    bool m_isRunning = false;
    int m_consecutiveErrors = 0;

    BotState m_state = BotState::Stopped;
    QString m_statusText = "Выключен";

    QVector<QString> m_logHistory;
    QHash<qint64, TaskCreationSession> m_taskCreationSessions;
    QHash<qint64, QVector<int>> m_userLastTaskList;
    QHash<qint64, TaskEditSession> m_taskEditSessions;
};

#endif // TELEGRAMBOT_H


