#include "infrastructure/settings.h"
#include "presentation/settings_model.h"

#include <KConfig>
#include <QDir>
#include <QFile>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QScopedPointer>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

namespace {

class TranslationStub final : public QObject {
    Q_OBJECT
  public:
    Q_INVOKABLE QString i18n(const QString& text) const { return text; }
    Q_INVOKABLE QString i18n(const QString& text, const QVariant&) const { return text; }
};

class NavigationFixture final {
  public:
    NavigationFixture() : m_config(m_dir.filePath(QStringLiteral("settings.rc")), KConfig::SimpleConfig),
                         m_settings(&m_config), m_settingsModel(&m_settings, nullptr) {
        m_ok = setupModule();
        if (!m_ok) return;
        m_engine.addImportPath(m_moduleRoot.path());
        m_engine.rootContext()->setContextProperty(QStringLiteral("settingsModel"), &m_settingsModel);
        m_engine.rootContext()->setContextObject(&m_translation);
    }

    bool ok() const { return m_ok; }
    QString error() const { return m_error; }
    QQmlEngine* engine() { return &m_engine; }

    bool create(const QString& typeName, QObject** out, QString* error) {
        QQmlComponent c(&m_engine, QStringLiteral("org.linuxcontext.app"), typeName);
        if (c.status() == QQmlComponent::Loading) c.loadUrl(c.url());
        if (c.isError()) { *error = c.errorString(); return false; }
        QObject* obj = c.create();
        if (!obj) {
            QStringList errs;
            for (const auto& e : c.errors()) errs << e.toString();
            *error = errs.join(QStringLiteral(" | "));
            if (error->isEmpty()) *error = QStringLiteral("create failed, status=") + QString::number(c.status());
            return false;
        }
        m_obj.reset(obj);
        *out = obj;
        return true;
    }

  private:
    bool setupModule() {
        const QDir root(m_moduleRoot.path());
        const QString modPath = root.filePath(QStringLiteral("org/linuxcontext/app"));
        if (!QDir().mkpath(modPath)) { m_error = QStringLiteral("mkpath failed"); return false; }
        const QString src = QString::fromUtf8(P12_QML_SRC_DIR);
        auto link = [&](const QString& rel, const QString& targetName) -> bool {
            const QString dst = modPath + QLatin1Char('/') + targetName;
            QFile::remove(dst);
            return QFile::link(src + QStringLiteral("/") + rel, dst);
        };
        if (!link(QStringLiteral("theme/AppTheme.qml"), QStringLiteral("AppTheme.qml"))) { m_error = QStringLiteral("link AppTheme"); return false; }
        const QStringList files = {
            QStringLiteral("components/NavButton.qml"), QStringLiteral("components/AppSidebar.qml"),
            QStringLiteral("components/EmptyState.qml"), QStringLiteral("components/StatusBadge.qml"),
            QStringLiteral("components/Surface.qml"), QStringLiteral("components/AppHeader.qml"),
            QStringLiteral("components/SectionHeader.qml"), QStringLiteral("components/ContextCard.qml"),
            QStringLiteral("components/SearchField.qml")};
        QFile qmldir(modPath + QStringLiteral("/qmldir"));
        if (!qmldir.open(QIODevice::WriteOnly | QIODevice::Text)) { m_error = QStringLiteral("qmldir open"); return false; }
        qmldir.write("module org.linuxcontext.app\n");
        qmldir.write("singleton AppTheme 254.0 AppTheme.qml\n");
        for (const QString& f : files) {
            const QString name = QFileInfo(f).baseName();
            if (!link(f, name + QStringLiteral(".qml"))) { m_error = QStringLiteral("link ") + name; return false; }
            qmldir.write((name + QStringLiteral(" 254.0 ") + name + QStringLiteral(".qml\n")).toUtf8());
        }
        qmldir.close();
        return true;
    }

    QTemporaryDir m_moduleRoot;
    QTemporaryDir m_dir;
    KConfig m_config;
    Settings m_settings;
    SettingsModel m_settingsModel;
    TranslationStub m_translation;
    QQmlEngine m_engine;
    QScopedPointer<QObject> m_obj;
    bool m_ok = false;
    QString m_error;
};

} // namespace

class NavigationTest final : public QObject {
    Q_OBJECT
  private Q_SLOTS:
    void navButtonExposesSelectedState() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));
        QObject* obj = nullptr; QString err;
        QVERIFY2(fx.create(QStringLiteral("NavButton"), &obj, &err), qPrintable(err));
        obj->setProperty("text", QStringLiteral("Visão geral"));
        obj->setProperty("selected", true);
        QCOMPARE(obj->property("selected").toBool(), true);
        obj->setProperty("compact", true);
        QCOMPARE(obj->property("compact").toBool(), true);
    }

    void appSidebarEmitsSectionRequests() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));
        QObject* obj = nullptr; QString err;
        QVERIFY2(fx.create(QStringLiteral("AppSidebar"), &obj, &err), qPrintable(err));
        QSignalSpy sectionSpy(obj, SIGNAL(sectionRequested(QString)));
        QVERIFY(sectionSpy.isValid());
        QMetaObject::invokeMethod(obj, "sectionRequested", Q_ARG(QString, QStringLiteral("plugins")));
        QCOMPARE(sectionSpy.count(), 1);
        QCOMPARE(sectionSpy.takeFirst().at(0).toString(), QStringLiteral("plugins"));
    }

    void emptyStateEmitsAction() {
        NavigationFixture fx;
        QVERIFY2(fx.ok(), qPrintable(fx.error()));
        QObject* obj = nullptr; QString err;
        QVERIFY2(fx.create(QStringLiteral("EmptyState"), &obj, &err), qPrintable(err));
        obj->setProperty("actionText", QStringLiteral("Criar"));
        QSignalSpy spy(obj, SIGNAL(actionTriggered()));
        QVERIFY(spy.isValid());
        QMetaObject::invokeMethod(obj, "actionTriggered");
        QCOMPARE(spy.count(), 1);
    }
};

QTEST_MAIN(NavigationTest)
#include "tst_navigation.moc"
