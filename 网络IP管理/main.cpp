#include <QApplication>
#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    QApplication app(argc, argv);
    app.setApplicationName("networkipmanager");
    app.setApplicationVersion("1.0.0");

    MainWindow w;
    w.setWindowTitle("开发板 IP 管理");
    w.resize(840, 400);
    w.show();

    return app.exec();
}
