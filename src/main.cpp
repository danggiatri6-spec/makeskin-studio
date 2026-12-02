#include "app/MainWindow.h"
#include <QApplication>
#include <QSurfaceFormat>

int main(int argc, char *argv[])
{
    QSurfaceFormat format;
    format.setRenderableType(QSurfaceFormat::OpenGL);
    format.setVersion(3, 3);
    format.setProfile(QSurfaceFormat::CoreProfile);
    QSurfaceFormat::setDefaultFormat(format);

    QApplication app(argc, argv);
    QApplication::setApplicationName("MakeSkin Studio");
    QApplication::setOrganizationName("MakeSkinStudio");
    QApplication::setApplicationVersion("0.1.0");

    MainWindow window;
    window.show();
    return app.exec();
}
