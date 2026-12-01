#include "infrastructure/settings.h"
#include "infrastructure/workspace_repository.h"
#include "presentation/settings_model.h"
#include "presentation/workspace_list_model.h"

#include <KConfig>
#include <QDir>
#include <QFile>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlExpression>
#include <QQmlProperty>
#include <QQuickItem>
#include <QScopedPointer>
#include <QTemporaryDir>
#include <QVariant>
#include <QtTest>
#include <functional>
#include <memory>

namespace {

// Devolve o texto recebido: os testes verificam comportamento, não traduções.
class TranslationStub final : public QObject {
    Q_OBJECT

  public:
    Q_INVOKABLE QString i18n(const QString& text) const {
        return text;
    }
    Q_INVOKABLE QString i18n(const QString& text, const QVariant&) const {
        return text;
    }
};

// LayoutEditor.qml só invoca este método; nenhuma lógica de produção é duplicada.
class ActivationServiceStub final : public QObject {
    Q_OBJECT

  public:
    Q_INVOKABLE void captureWorkspaceLayout(const QString&) {}
    Q_INVOKABLE void restoreWorkspaceLayout(const QString&) {}
    Q_INVOKABLE void restoreWorkspaceLayoutForProfile(const QString&, const QString&) {}
};

class EditorFixture final {
  public:
    explicit EditorFixture(const QString& qmlPath)
        : m_repository(m_directory.filePath(QStringLiteral("editor.sqlite3"))),
          m_model(&m_repository),
          m_config(m_directory.filePath(QStringLiteral("settings.rc")), KConfig::SimpleConfig),
          m_settings(&m_config), m_settingsModel(&m_settings, nullptr) {
        QString error;
        if (!m_repository.initialize(&error)) {
            m_error = error;
            return;
        }

        m_engine.rootContext()->setContextProperty(QStringLiteral("workspaceModel"), &m_model);
        m_engine.rootContext()->setContextProperty(QStringLiteral("settingsModel"),
                                                   &m_settingsModel);
        m_engine.rootContext()->setContextProperty(QStringLiteral("activationService"),
                                                   &m_activation);
        // QML calls i18n(...) as a function: context-object methods are exposed that way.
        m_engine.rootContext()->setContextObject(&m_translation);
        if (!setupModule()) {
            return;
        }

        QQmlComponent component(&m_engine, QUrl::fromLocalFile(qmlPath));
        if (component.isError()) {
            m_error = component.errorString();
            return;
        }
        m_editor.reset(component.create());
        if (!m_editor) {
            m_error = component.errorString();
            return;
        }
        m_engine.rootContext()->setContextProperty(QStringLiteral("testEditor"), m_editor.get());
        m_valid = true;
    }

    [[nodiscard]] bool isValid() const {
        return m_valid;
    }
    [[nodiscard]] QString error() const {
        return m_error;
    }
    [[nodiscard]] QObject* editor() const {
        return m_editor.get();
    }
    [[nodiscard]] WorkspaceRepository& repository() {
        return m_repository;
    }
    [[nodiscard]] WorkspaceListModel& model() {
        return m_model;
    }
    [[nodiscard]] SettingsModel* settingsModel() {
        return &m_settingsModel;
    }

    void setAux(const QString& name, QObject* value) {
        m_engine.rootContext()->setContextProperty(name, value);
    }

    QVariant evaluate(const QString& expression, QString* error = nullptr) {
        return evaluateIn(m_engine.rootContext(), m_editor.get(), expression, error);
    }

    // Attached properties such as Accessible only resolve in the item's own QML context.
    QVariant evaluateFor(QObject* item, const QString& expression, QString* error = nullptr) {
        return evaluateIn(m_engine.contextForObject(item), item, expression, error);
    }

  private:
    static QVariant evaluateIn(QQmlContext* context, QObject* scope, const QString& expression,
                               QString* error) {
        QQmlExpression expressionObject(context, scope, expression);
        const QVariant value = expressionObject.evaluate();
        if (expressionObject.hasError()) {
            if (error != nullptr) {
                *error = expressionObject.error().toString();
            }
            return {};
        }
        if (error != nullptr) {
            error->clear();
        }
        return value;
    }

    bool setupModule() {
        const QDir root(m_moduleRoot.path());
        const QString modPath = root.filePath(QStringLiteral("org/linuxcontext/app"));
        if (!QDir().mkpath(modPath)) {
            m_error = QStringLiteral("mkpath failed");
            return false;
        }
        const QString src =
            QDir(QString::fromUtf8(P11_QML_DIR)).absoluteFilePath(QStringLiteral(".."));
        QFile qmldir(modPath + QStringLiteral("/qmldir"));
        if (!qmldir.open(QIODevice::WriteOnly | QIODevice::Text)) {
            m_error = QStringLiteral("qmldir open failed");
            return false;
        }
        qmldir.write("module org.linuxcontext.app\n");

        auto linkQml = [&](const QString& rel, bool singleton) -> bool {
            const QString fileName = QFileInfo(rel).fileName();
            const QString name = QFileInfo(rel).baseName();
            const QString dst = modPath + QLatin1Char('/') + fileName;
            QFile::remove(dst);
            if (!QFile::link(src + QLatin1Char('/') + rel, dst)) {
                m_error = QStringLiteral("link ") + name + QStringLiteral(" failed");
                return false;
            }
            const QString line = (singleton ? QStringLiteral("singleton ") : QString()) + name +
                                 QStringLiteral(" 254.0 ") + fileName + QStringLiteral("\n");
            qmldir.write(line.toUtf8());
            return true;
        };

        if (!linkQml(QStringLiteral("theme/AppTheme.qml"), true))
            return false;
        const QDir componentsDir(src + QStringLiteral("/components"));
        const auto components =
            componentsDir.entryList({QStringLiteral("*.qml")}, QDir::Files, QDir::Name);
        for (const QString& entry : components) {
            if (!linkQml(QStringLiteral("components/") + entry, false))
                return false;
        }
        qmldir.close();
        m_engine.addImportPath(m_moduleRoot.path());
        return true;
    }

    QTemporaryDir m_moduleRoot;
    QTemporaryDir m_directory;
    WorkspaceRepository m_repository;
    WorkspaceListModel m_model;
    KConfig m_config;
    Settings m_settings;
    SettingsModel m_settingsModel;
    TranslationStub m_translation;
    ActivationServiceStub m_activation;
    QQmlEngine m_engine;
    QScopedPointer<QObject> m_editor;
    bool m_valid = false;
    QString m_error;
};

QQuickItem* findItem(QQuickItem* root, const std::function<bool(QQuickItem*)>& predicate) {
    for (QQuickItem* child : root->childItems()) {
        if (predicate(child)) {
            return child;
        }
        if (QQuickItem* match = findItem(child, predicate)) {
            return match;
        }
    }
    return nullptr;
}

QVariantMap validProfileDraft() {
    return {{QStringLiteral("id"), QString()},
            {QStringLiteral("name"), QStringLiteral("Perfil A")},
            {QStringLiteral("outputKey"), QStringLiteral("eDP-1")},
            {QStringLiteral("outputSerial"), QString()},
            {QStringLiteral("width"), 1920},
            {QStringLiteral("height"), 1080},
            {QStringLiteral("scalePercent"), 100},
            {QStringLiteral("isDefault"), true},
            {QStringLiteral("rules"), QVariantList()}};
}

} // namespace

class LayoutEditorTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void init();

    void editorLoadsEmptyState();
    void removeProfileButtonUsesAccessibleName();
    void removeUserRuleCardUsesAccessibleName();
    void danglingUserRuleIdShowsError();
    void densityChangesAffectEditorSpacing();

  private:
    static QString qmlPath() {
        return QString::fromUtf8(P11_QML_DIR) + QStringLiteral("/LayoutEditor.qml");
    }

    void loadWorkspace(const QString& workspaceId);

    std::unique_ptr<EditorFixture> m_fixture;
};

void LayoutEditorTest::init() {
    m_fixture = std::make_unique<EditorFixture>(qmlPath());
    QVERIFY2(m_fixture->isValid(), qPrintable(m_fixture->error()));
}

void LayoutEditorTest::loadWorkspace(const QString& workspaceId) {
    m_fixture->editor()->setProperty("workspaceId", workspaceId);
    QString error;
    m_fixture->evaluate(QStringLiteral("testEditor.load()"), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void LayoutEditorTest::editorLoadsEmptyState() {
    QObject* editor = m_fixture->editor();
    QVERIFY(!QQmlProperty::read(editor, QStringLiteral("loading")).toBool());
    QVERIFY(QQmlProperty::read(editor, QStringLiteral("notice")).toString().isEmpty());

    QString error;
    const QVariant profiles =
        m_fixture->evaluate(QStringLiteral("testEditor.draftProfiles()"), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(profiles.toList().isEmpty());

    const QVariant rules =
        m_fixture->evaluate(QStringLiteral("testEditor.draftUserRules()"), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(rules.toList().isEmpty());
}

void LayoutEditorTest::removeProfileButtonUsesAccessibleName() {
    const auto workspace =
        m_fixture->repository().create(QStringLiteral("Ws"), QStringLiteral("Desc"));
    QVERIFY(workspace.has_value());
    QVERIFY(m_fixture->model().saveProfile(workspace->id, validProfileDraft()));
    loadWorkspace(workspace->id);

    QString error;
    const QVariant profiles =
        m_fixture->evaluate(QStringLiteral("testEditor.draftProfiles()"), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(profiles.toList().size(), 1);

    auto* root = qobject_cast<QQuickItem*>(m_fixture->editor());
    QVERIFY(root != nullptr);
    QQuickItem* button = findItem(root, [](QQuickItem* item) {
        return QQmlProperty::read(item, QStringLiteral("text")).toString() ==
               QStringLiteral("Remover perfil");
    });
    QVERIFY(button != nullptr);
    m_fixture->setAux(QStringLiteral("testButton"), button);
    QCOMPARE(m_fixture->evaluateFor(button, QStringLiteral("testButton.Accessible.name"), &error)
                 .toString(),
             QStringLiteral("Remover perfil"));
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(
        m_fixture->evaluateFor(button, QStringLiteral("testButton.Accessible.description"), &error)
            .toString(),
        QStringLiteral("Remove este perfil e recarrega a lista de perfis."));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    QVERIFY(QMetaObject::invokeMethod(button, "clicked"));

    QString repositoryError;
    QVERIFY(m_fixture->repository().profiles(workspace->id, &repositoryError).isEmpty());
    QVERIFY2(repositoryError.isEmpty(), qPrintable(repositoryError));
}

void LayoutEditorTest::removeUserRuleCardUsesAccessibleName() {
    const auto workspace =
        m_fixture->repository().create(QStringLiteral("Ws"), QStringLiteral("Desc"));
    QVERIFY(workspace.has_value());
    const QVariantMap rule{
        {QStringLiteral("desktopFileName"), QStringLiteral("org.example.Editor.desktop")},
        {QStringLiteral("enabled"), true}};
    QVERIFY(m_fixture->model().saveUserRule(workspace->id, rule));
    loadWorkspace(workspace->id);

    auto* root = qobject_cast<QQuickItem*>(m_fixture->editor());
    QVERIFY(root != nullptr);
    QQuickItem* button = findItem(root, [](QQuickItem* item) {
        return QQmlProperty::read(item, QStringLiteral("text")).toString() ==
               QStringLiteral("Remover regra do utilizador");
    });
    QVERIFY(button != nullptr);

    QString error;
    m_fixture->setAux(QStringLiteral("testButton"), button);
    QCOMPARE(m_fixture->evaluateFor(button, QStringLiteral("testButton.Accessible.name"), &error)
                 .toString(),
             QStringLiteral("Remover regra do utilizador"));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    QVERIFY(QMetaObject::invokeMethod(button, "clicked"));
    QString repositoryError;
    QVERIFY(m_fixture->repository().userRules(workspace->id, &repositoryError).isEmpty());
    QVERIFY2(repositoryError.isEmpty(), qPrintable(repositoryError));
}

void LayoutEditorTest::danglingUserRuleIdShowsError() {
    const auto workspace =
        m_fixture->repository().create(QStringLiteral("Ws"), QStringLiteral("Desc"));
    QVERIFY(workspace.has_value());
    QVERIFY(m_fixture->model().saveProfile(workspace->id, validProfileDraft()));
    loadWorkspace(workspace->id);

    QString error;
    m_fixture->evaluate(QStringLiteral("testEditor.addRule(0)"), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    m_fixture->evaluate(
        QStringLiteral("testEditor.changeRuleField(0, 0, 'userRuleId', 'dangling-rule', false)"),
        &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    m_fixture->evaluate(QStringLiteral("testEditor.saveDraft()"), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));

    QVERIFY2(m_fixture->model().errorMessage().contains(QStringLiteral(
                 "A regra de utilizador referenciada por um perfil não existe neste contexto.")),
             qPrintable(m_fixture->model().errorMessage()));
}

void LayoutEditorTest::densityChangesAffectEditorSpacing() {
    auto* root = qobject_cast<QQuickItem*>(m_fixture->editor());
    QVERIFY(root != nullptr);
    QQuickItem* column = findItem(root, [](QQuickItem* item) {
        return item->objectName() == QStringLiteral("editorRootColumn");
    });
    QVERIFY2(column != nullptr, "editorRootColumn not found");

    m_fixture->settingsModel()->setDensity(QStringLiteral("Comfortable"));
    QTRY_VERIFY(column->property("spacing").toDouble() > 0.0);
    const double comfortable = column->property("spacing").toDouble();

    m_fixture->settingsModel()->setDensity(QStringLiteral("Compact"));
    QTRY_VERIFY(column->property("spacing").toDouble() > 0.0);
    const double compact = column->property("spacing").toDouble();

    QVERIFY2(compact < comfortable,
             qPrintable(QStringLiteral("compact=%1 comfortable=%2").arg(compact).arg(comfortable)));
}

QTEST_MAIN(LayoutEditorTest)
#include "tst_layout_editor.moc"
