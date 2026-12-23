#include "traymanager.h"
#include "../src/ui/mainwindow.h" // <--- КРИТИЧЕСКИ ВАЖНО: теперь компилятор "увидит" MainWindow
#include <QMenu>         // Чтобы работал QMenu
#include <QAction>       // Чтобы работал QAction
#include <QApplication>  // Чтобы работал qApp


traymanager::traymanager() {}

void traymanager::createTrayIcon(MainWindow *mainWindow) {
    // 1. Устанавливаем родителя (mainWindow), чтобы иконка удалилась вместе с окном
    trayIcon = new QSystemTrayIcon(mainWindow);
    trayIcon->setIcon(QIcon(":/icon.ico"));
    trayIcon->setToolTip("AirTask");

    // 2. Создаем меню. Родителем ставим окно.
    QMenu *trayMenu = new QMenu(mainWindow);
    QAction *restoreAction = new QAction("Открыть AirTask", trayMenu);
    QAction *quitAction = new QAction("Выход", trayMenu);

    // 3. Соединяем сигналы. Используем mainWindow (указатель)
    QAction::connect(restoreAction, &QAction::triggered, mainWindow, [mainWindow]() {
        mainWindow->show();
        mainWindow->raise();
        mainWindow->activateWindow();
        mainWindow->showWindow();
    });
    QAction::connect(quitAction, &QAction::triggered, qApp, &QCoreApplication::quit);
    QAction::connect(quitAction, &QAction::triggered, mainWindow, [mainWindow]() {
        mainWindow->saveWindowState(!mainWindow->isVisible() || mainWindow->isMinimized());
        qApp->quit();
    });

    trayMenu->addAction(restoreAction);
    trayMenu->addSeparator();
    trayMenu->addAction(quitAction);

    trayIcon->setContextMenu(trayMenu);

    // 4. Логика клика. Захватываем mainWindow в лямбду [mainWindow]
    QAction::connect(trayIcon, &QSystemTrayIcon::activated, [mainWindow](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) {
            if (mainWindow->isVisible() && !mainWindow->isMinimized()) {
                mainWindow->hide();
                mainWindow->hideWindow();
            } else {
                mainWindow->show();
                mainWindow->raise();
                mainWindow->activateWindow();
                mainWindow->showWindow();
            }
        }
    });

    trayIcon->show();
}

bool traymanager::checkIcon() {
    // Проверяем, активна ли иконка в трее
    return (this->trayIcon && this->trayIcon->isVisible());
}

void traymanager::ShowMessage(const QString &title, const QString &message)
{
    if (trayIcon && trayIcon->isVisible()) {
        trayIcon->showMessage(
            title,
            message,
            QSystemTrayIcon::Information,
            5000
        );
    }
}

void traymanager::ShowMessage(QString mes)
{
    ShowMessage("AirTask", mes);
}