#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>

#include "SerialLink.h"

int main(int argc, char* argv[])
{
    QGuiApplication app(argc, argv);

    SerialLink serialLink;
    serialLink.refreshPorts();

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("serialLink", &serialLink);
    engine.loadFromModule("EspAuditController", "Main");

    if (engine.rootObjects().isEmpty())
        return -1;

    return app.exec();
}
