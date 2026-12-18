#include "serverwidget.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    a.setApplicationName("ChatServer");
    ServerWidget w;
    w.show();
    return a.exec();
}
