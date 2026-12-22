#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

#include "controller.hpp"

int main(int argc, char* argv[]) {
    QGuiApplication application(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("OVERWATCH"));
    QQuickStyle::setStyle(QStringLiteral("Fusion"));

    // Phones cannot pass --demo, and there is no server connection yet, so Android starts in demo mode.
#ifdef Q_OS_ANDROID
    const bool demo = true;
#else
    const bool demo = application.arguments().contains(QStringLiteral("--demo"));
#endif
    Controller controller(demo);

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("backend"), &controller);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &application,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Overwatch", "Main");
    return application.exec();
}
