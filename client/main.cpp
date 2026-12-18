#include "clientwidget.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    a.setApplicationName("ChatClient");
    ClientWidget w;
    w.show();
    return a.exec();
}
