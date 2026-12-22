#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QVector>
#include <QMap>
#include <QSet>
#include <QVBoxLayout>
#include <QLineEdit>
#include <QComboBox>
#include <QDateTimeEdit>
#include <QSystemTrayIcon>
#include <QCloseEvent>
#include "../src/core/models/task.h"
#include "../src/core/models/projects.h"
#include "../src/core/models/tags.h"
#include "../src/core/models/setting.h"
#include "../src/core/dbmanager.h"
#include "../src/core/traymanager.h"
#include "../src/core/inotifier.h"
#include "../src/core/consolenotifier.h"
#include "../src/core/telegrambot.h"
#include "../src/ui/telegramdialog.h"
#include "../src/ui/taskitem.h"
#include "../src/core/settingsmanager.h"
#include <QStackedWidget>
#include <QScrollArea>
#include <QTimer>
#include <QTimeEdit>
#include <QSpinBox>
#include <QLabel>


QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;
    void UpdateListTask(bool updateDB = true);
    void UpdateProjectTabs();
    void UpdateAllList();
    void UpdateSettings();
    void UpdateCategorySettings();
    void ReorderTasks(QList<taskItem*> items, int projectId);

    bool isSavedMinimized() const;
    void showWindow();
    void hideWindow();
    void saveWindowState(bool minimized);
private slots:
    void onTaskOrderChanged();
protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
#if defined(Q_OS_WIN)
    bool nativeEvent(const QByteArray &eventType, void *message, qintptr *result) override;
#endif
private:
    Ui::MainWindow *ui;
    QVBoxLayout *scrollLayout;
    QVBoxLayout *mainLayout;
    QStackedWidget *stackedWidget;
    QScrollArea *taskListScreen;
    QWidget *m_scrollContent = nullptr;
    QWidget *settingsScreen;
    QScrollArea *settingsScrollArea = nullptr;
    QWidget *settingsContent = nullptr;
    QVBoxLayout *m_categoryTabsLayout = nullptr;
    QVBoxLayout *m_categoryAllLayout = nullptr;

    //форма добавления
    QWidget *inputContainer;
    QLineEdit *taskInput;
    QLineEdit *labelInput;
    QComboBox *categoryCombo;
    QDateTimeEdit *deadlineInput;
    QPushButton *btnCalendar;
    QComboBox *repeatCombo = nullptr;
    QComboBox *repeatModeCombo = nullptr;
    QWidget *repeatDetailsWidget = nullptr;
    QTimeEdit *repeatTimeEdit = nullptr;
    QComboBox *repeatDayOfWeekCombo = nullptr;
    QSpinBox *repeatDayOfMonthSpin = nullptr;
    QLabel *repeatDetailsLabel = nullptr;
    QHBoxLayout *tabsLayout;
    QButtonGroup *m_filterGroup;

    //трей и уведомления (полиморфизм)
    traymanager *m_traymanager;
    TelegramBot *m_telegramBot = nullptr;
    TelegramDialog *m_telegramDialog = nullptr;
    QVector<INotifier*> m_notifiers; // Список полиморфных уведомителей (INotifier*)

    void SendMesToNotifiers(const QString &mes, int projectId = -1);
    void onTelegramButtonOnClick();

    //перемещение окна
    bool m_dragging = false;
    QPoint m_dragPos;

    //projects
    int m_currentProjectId = -1;  // -1 = все проекты

    //settings
    setting GetSettingByKey(QString key);

    void initMainWindow();
    void initSettings();
    void initAddLayout();
    void loadStyle();
    void loadProjectsAddComboBox();

    void onAddTaskButtonOnClick();
    void onAddTaskButtonToDBOnClick();
    void onMoveMainLabel();

    QVector<task> m_task;   //Список задач
    QVector<projects> m_projects;  //Список проектов
    QVector<tags> m_tags;   //Список меток
    QVector<setting> m_settings; //Список настроек

    dbmanager *m_dbmanager; //Движок для работы с базой

    settingsmanager *m_settingManager;

    void ShowDatePickerPopup();
    void ShowProjectContextMenu(int btnId, const QPoint &pos);
    void ShowAirTaskContextMenu(const QPoint &pos);
    QList<taskItem*> collectVisibleTaskItems() const;

    QTimer *m_updateTimer;
    void UpdateAllTimer();

    //уведомления
    bool m_notify;
    QTimer *m_notifyTimer;
    void CheckDeadlines();
    struct RepeatNotificationDue {
        bool due = false;
        QDateTime occurrence;
    };
    RepeatNotificationDue GetRepeatNotificationDue(const task &t, const QDateTime &now) const;
    QMap<int, QSet<int>> m_notifiedTasks;
    QSet<int> m_pendingRepeatNotifications;
};
#endif // MAINWINDOW_H
