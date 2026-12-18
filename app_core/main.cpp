#include <QFont>
#include <QGuiApplication>
#include <QQmlApplicationEngine>

#include "AppCore.h"
#include <QQmlContext>
#include <QQuickStyle>
#include <QSettings>

using namespace dec_n;

int main(int argc, char *argv[])
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
#endif

    // На X11 штатный потоковый render loop Qt Quick при уменьшении высоты окна
    // на один кадр показывает смещённое содержимое (мерцание при сворачивании
    // панелей). Для небольшого интерфейса достаточно однопоточного render loop.
    if (!qEnvironmentVariableIsSet("QSG_RENDER_LOOP"))
        qputenv("QSG_RENDER_LOOP", "basic");

    QGuiApplication app(argc, argv);

    // На Linux используем Noto Sans как системный шрифт приложения (диалоги,
    // подсказки и элементы без явного семейства). На Windows остаётся Segoe UI.
#ifdef Q_OS_LINUX
    QFont linuxFont = QGuiApplication::font();
    linuxFont.setFamilies({QStringLiteral("Noto Sans"), QStringLiteral("DejaVu Sans")});
    QGuiApplication::setFont(linuxFont);
#endif

    // Принудительно устанавливаем стиль, поддерживающий кастомизацию
    QQuickStyle::setStyle("Basic");

    qRegisterMetaType<QVector<dec_n::Decimal>>("QVector<dec_n::Decimal>");

    qmlRegisterUncreatableMetaObject(OperationEnums::staticMetaObject,
                                     "operation.enums",
                                     1,
                                     0,
                                     "OperationEnums",
                                     "Error: only enums");

    AppCore appCore; // Экземпляр с маленькой буквы во избежание конфликтов имен

    // Регистрируем как синглтон для QML
    qmlRegisterSingletonInstance("AppCoreBackend", 1, 0, "AppCore", &appCore);

    QQmlApplicationEngine engine;

    // Читаем сохраненную точность из QSettings, дефолт берем из C++
    QSettings settings("MyHome", "DecimalCalculator");
    bool ok = false;
    int saved_width = settings.value("DecimalWidth", AppCore::DEFAULT_DISPLAY_WIDTH).toInt(&ok);
    int initial_width = ok ? std::clamp(saved_width, 0, 18) : AppCore::DEFAULT_DISPLAY_WIDTH;

    // Читаем сохранённый режим округления: 0 — отбрасывание, 1 — 5/4, 2 — вверх.
    ok = false;
    int saved_mode = settings.value("RoundingMode", AppCore::DEFAULT_ROUNDING_MODE).toInt(&ok);
    int initial_mode = ok ? std::clamp(
                                saved_mode,
                                static_cast<int>(dec_n::RoundingMode::TRUNCATE),
                                static_cast<int>(dec_n::RoundingMode::UP))
                          : AppCore::DEFAULT_ROUNDING_MODE;

    // Инициализируем AppCore пользовательской точностью и режимом округления
    appCore.change_decimal_width(initial_width, true);
    appCore.setRoundingMode(initial_mode, QString());

    auto ctx = engine.rootContext();
    ctx->setContextProperty("AppCore", &appCore);

    const QUrl url(QStringLiteral("qrc:/main.qml"));
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreated,
                     &app, [url](QObject *obj) {
                         if (!obj)
                             QCoreApplication::exit(-1);
                     }, Qt::QueuedConnection);

    engine.load(url);

    return app.exec();
}
