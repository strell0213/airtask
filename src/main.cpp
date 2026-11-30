#include "../src/ui/mainwindow.h"

#include <QApplication>
#include <QDir>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    a.setQuitOnLastWindowClosed(false);
    QDir::setCurrent(QCoreApplication::applicationDirPath());
    MainWindow w;
    w.show();
    if (w.isSavedMinimized()) {
        w.hide();
    } else {
        w.show();
    }
    return QCoreApplication::exec();
}


