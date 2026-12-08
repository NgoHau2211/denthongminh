#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QUrl>

#include <cstdlib>

int main(int argc, char *argv[])
{
    setenv("QT_QUICK_CONTROLS_STYLE", "Basic", 1);

    QGuiApplication application(argc, argv);
    QQmlApplicationEngine engine;
    engine.load(QUrl(QStringLiteral(
        "qrc:/SmartLightDashboard/qml/SmartLightPreview.qml")));

    if (engine.rootObjects().isEmpty())
        return 1;
    return application.exec();
}
