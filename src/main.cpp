#include "mainwindow.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("ThreeBody"));
    app.setStyle(QStringLiteral("Fusion"));

    MainWindow window;
    window.show();

    return app.exec();
}
