#include <QQmlComponent>
#include <QQmlEngine>
#include <QtTest>

class QmlLoadTest : public QObject {
    Q_OBJECT
private slots:
    void loadProductionEditor() {
        QQmlEngine engine;
        QQmlComponent component(&engine, QUrl::fromLocalFile(
            QStringLiteral("/home/puma/.local/share/opencode/worktree/c6eb2c/phase10-integration/src/qml/LayoutEditor.qml")));
        if (component.isError()) {
            qCritical() << "LOAD_ERROR:" << component.errorString();
        }
        QVERIFY2(!component.isError(), qPrintable(component.errorString()));
        QScopedPointer<QObject> instance(component.create());
        if (!instance) { qCritical() << "CREATE_ERROR:" << component.errorString(); }
        QVERIFY2(instance != nullptr, qPrintable(component.errorString()));
    }
};
QTEST_MAIN(QmlLoadTest)
#include "tst_qml_load.moc"
