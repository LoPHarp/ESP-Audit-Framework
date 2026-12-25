#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QIcon>

#include "SerialLink.h"

int main(int argc, char* argv[])
{
    QGuiApplication app(argc, argv);

    // Иконка приложения (панель задач / док / Alt-Tab). Окно у нас без системной
    // рамки, поэтому именно это — «лицо» приложения в системе.
    app.setWindowIcon(QIcon(":/icons/appicon.png"));

    // Неоновый интерфейс рисует свои контролы сам (QtQuick.Controls.Basic);
    // стиль Basic не навязывает системное оформление поверх наших компонентов.
    QQuickStyle::setStyle("Basic");

    SerialLink serialLink;
    serialLink.refreshPorts();

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("serialLink", &serialLink);
    engine.loadFromModule("EspAuditController", "Main");

    if (engine.rootObjects().isEmpty())
        return -1;

    return app.exec();
}
