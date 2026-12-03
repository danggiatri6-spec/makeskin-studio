#include "app/MainWindow.h"
#include <QApplication>
#include <QSurfaceFormat>
#include <QSettings>
#include <QTranslator>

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

    QTranslator translator;
    const QString language = QSettings().value("ui/language", "en").toString();
    if (language != "en" && translator.load(QString(":/i18n/MakeSkinStudio_%1.qm").arg(language)))
        app.installTranslator(&translator);

    MainWindow window;
    window.show();
    return app.exec();
}
