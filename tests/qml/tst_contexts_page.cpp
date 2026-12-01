#include "infrastructure/settings.h"
#include "infrastructure/workspace_repository.h"
#include "presentation/settings_model.h"
#include "presentation/workspace_list_model.h"

#include <KConfig>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScopedPointer>
#include <QTemporaryDir>
#include <QtTest>
#include <memory>

namespace {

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

class ActivationServiceStub final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString layoutStatus READ layoutStatus CONSTANT)
    Q_PROPERTY(QString layoutProgress READ layoutProgress CONSTANT)
    Q_PROPERTY(QString backendStatus READ backendStatus CONSTANT)
    Q_PROPERTY(QString backendId READ backendId CONSTANT)
    Q_PROPERTY(QString previewStatus READ previewStatus CONSTANT)
    Q_PROPERTY(QStringList previewList READ previewList CONSTANT)
    Q_PROPERTY(bool active READ active CONSTANT)
    Q_PROPERTY(QStringList resultList READ resultList CONSTANT)

  public:
    QString layoutStatus() const {
        return {};
    }
    QString layoutProgress() const {
        return {};
    }
    QString backendStatus() const {
        return QStringLiteral("supported");
    }
    QString backendId() const {
        return QStringLiteral("kwin-wayland");
    }
    QString previewStatus() const {
        return QStringLiteral("empty");
    }
    QStringList previewList() const {
        return {};
    }
    bool active() const {
        return false;
    }
    QStringList resultList() const {
        return {};
    }

    Q_INVOKABLE void activateWorkspace(const QString&) {}
    Q_INVOKABLE void captureWorkspaceLayout(const QString&) {}
    Q_INVOKABLE void restoreWorkspaceLayout(const QString&) {}
    Q_INVOKABLE void showPreview(const QString&) {}
    Q_INVOKABLE void cancelActivation() {}
};

QObject* findByObjectName(QObject* root, const QString& name) {
    if (root == nullptr)
        return nullptr;
    if (root->objectName() == name)
        return root;
    if (auto* item = qobject_cast<QQuickItem*>(root)) {
        for (QQuickItem* child : item->childItems()) {
            if (QObject* match = findByObjectName(child, name))
                return match;
        }
    }
    for (QObject* child : root->children()) {
        if (QObject* match = findByObjectName(child, name))
            return match;
    }
    return nullptr;
}

QObject* findByText(QObject* root, const QString& text) {
    if (root == nullptr)
        return nullptr;
    if (root->property("text").toString() == text)
        return root;
    if (auto* item = qobject_cast<QQuickItem*>(root)) {
        for (QQuickItem* child : item->childItems()) {
            if (QObject* match = findByText(child, text))
                return match;
        }
    }
    for (QObject* child : root->children()) {
        if (QObject* match = findByText(child, text))
            return match;
    }
    return nullptr;
}

QQuickItem* findTextField(QObject* root, const QString& placeholder) {
    if (root == nullptr)
        return nullptr;
    auto* item = qobject_cast<QQuickItem*>(root);
    if (item != nullptr &&
        QString::fromLatin1(item->metaObject()->className())
            .contains(QStringLiteral("TextField")) &&
        item->property("placeholderText").toString() == placeholder) {
        return item;
    }
    if (item != nullptr) {
        for (QQuickItem* child : item->childItems()) {
            if (QQuickItem* match = findTextField(child, placeholder))
                return match;
        }
    }
    for (QObject* child : root->children()) {
        if (QQuickItem* match = findTextField(child, placeholder))
            return match;
    }
    return nullptr;
}

class ContextsPageFixture final {
  public:
    ContextsPageFixture()
        : m_repository(m_dataDirectory.filePath(QStringLiteral("contexts.sqlite3"))),
          m_config(m_dataDirectory.filePath(QStringLiteral("settings.rc")), KConfig::SimpleConfig),
          m_settings(&m_config), m_settingsModel(&m_settings, nullptr) {
        QString error;
        if (!m_repository.initialize(&error)) {
            m_error = error;
            return;
        }
        m_workspaceModel = std::make_unique<WorkspaceListModel>(&m_repository);
        if (!setupModule())
            return;

        m_engine.addImportPath(m_moduleRoot.path());
        m_engine.rootContext()->setContextProperty(QStringLiteral("settingsModel"),
                                                   &m_settingsModel);
        m_engine.rootContext()->setContextProperty(QStringLiteral("workspaceModel"),
                                                   m_workspaceModel.get());
        m_engine.rootContext()->setContextProperty(QStringLiteral("activationService"),
                                                   &m_activationService);
        m_engine.rootContext()->setContextObject(&m_translation);
        m_valid = true;
    }

    bool isValid() const {
        return m_valid;
    }
    QString error() const {
        return m_error;
    }
    WorkspaceListModel* workspaceModel() {
        return m_workspaceModel.get();
    }
    SettingsModel* settingsModel() {
        return &m_settingsModel;
    }

    QQuickItem* createPage(const QSize& size) {
        return createPage(QStringLiteral("ContextsPage"), size);
    }

    QQuickItem* createPage(const QString& typeName, const QSize& size) {
        m_window.resize(size);
        QQmlComponent component(&m_engine, QStringLiteral("org.linuxcontext.app"), typeName);
        if (component.status() == QQmlComponent::Loading)
            component.loadUrl(component.url());
        if (component.isError()) {
            m_error = component.errorString();
            return nullptr;
        }

        QObject* object = component.create();
        if (object == nullptr) {
            m_error = component.errorString();
            return nullptr;
        }
        m_page.reset(object);

        auto* item = qobject_cast<QQuickItem*>(object);
        if (item == nullptr) {
            m_error = QStringLiteral("ContextsPage did not create a QQuickItem");
            return nullptr;
        }
        item->setParentItem(m_window.contentItem());
        item->setWidth(size.width());
        item->setHeight(size.height());
        m_window.show();
        QCoreApplication::processEvents();
        return item;
    }

    bool click(QObject* target) {
        auto* item = qobject_cast<QQuickItem*>(target);
        if (item == nullptr || !item->isVisible() || item->width() <= 0 || item->height() <= 0)
            return false;
        const QPointF center = item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
        QTest::mouseClick(&m_window, Qt::LeftButton, Qt::NoModifier, center.toPoint());
        QCoreApplication::processEvents();
        return true;
    }

    void typeSearch(QQuickItem* field, const QString& text) {
        const QPointF center = field->mapToScene(QPointF(field->width() / 2, field->height() / 2));
        QTest::mouseClick(&m_window, Qt::LeftButton, Qt::NoModifier, center.toPoint());
        for (const QChar character : text)
            QTest::keyClick(&m_window, character.toLatin1());
        QCoreApplication::processEvents();
    }

  private:
    bool setupModule() {
        const QString modulePath =
            QDir(m_moduleRoot.path()).filePath(QStringLiteral("org/linuxcontext/app"));
        if (!QDir().mkpath(modulePath)) {
            m_error = QStringLiteral("Could not create temporary QML module");
            return false;
        }

        const QString sourceRoot = QString::fromUtf8(P13_QML_SRC_DIR);
        QFile qmldir(QDir(modulePath).filePath(QStringLiteral("qmldir")));
        if (!qmldir.open(QIODevice::WriteOnly | QIODevice::Text)) {
            m_error = QStringLiteral("Could not write temporary qmldir");
            return false;
        }
        qmldir.write("module org.linuxcontext.app\n");

        auto linkDirectory = [&](const QString& directory) {
            const QDir sourceDirectory(QDir(sourceRoot).filePath(directory));
            const QStringList entries =
                sourceDirectory.entryList({QStringLiteral("*.qml")}, QDir::Files, QDir::Name);
            for (const QString& entry : entries) {
                const QString destination = QDir(modulePath).filePath(entry);
                QFile::remove(destination);
                if (!QFile::link(sourceDirectory.filePath(entry), destination)) {
                    m_error = QStringLiteral("Could not link QML component: ") + entry;
                    return false;
                }
                const QString type = QFileInfo(entry).baseName();
                const QString declaration =
                    directory == QStringLiteral("theme")
                        ? QStringLiteral("singleton %1 254.0 %2\n").arg(type, entry)
                        : QStringLiteral("%1 254.0 %2\n").arg(type, entry);
                qmldir.write(declaration.toUtf8());
            }
            return true;
        };

        if (!linkDirectory(QStringLiteral("theme")) ||
            !linkDirectory(QStringLiteral("components")) ||
            !linkDirectory(QStringLiteral("dialogs")) || !linkDirectory(QStringLiteral("pages"))) {
            return false;
        }
        return true;
    }

    QTemporaryDir m_moduleRoot;
    QTemporaryDir m_dataDirectory;
    WorkspaceRepository m_repository;
    std::unique_ptr<WorkspaceListModel> m_workspaceModel;
    KConfig m_config;
    Settings m_settings;
    SettingsModel m_settingsModel;
    TranslationStub m_translation;
    ActivationServiceStub m_activationService;
    QQmlEngine m_engine;
    QQuickWindow m_window;
    QScopedPointer<QObject> m_page;
    bool m_valid = false;
    QString m_error;
};

} // namespace

class ContextsPageTest final : public QObject {
    Q_OBJECT

  private Q_SLOTS:
    void onlyArchivedContextsOfferShowArchivedAction() {
        ContextsPageFixture fixture;
        QVERIFY2(fixture.isValid(), qPrintable(fixture.error()));
        QVERIFY(fixture.workspaceModel()->createWorkspace(QStringLiteral("Arquivado"), QString()));
        const QString workspaceId =
            fixture.workspaceModel()
                ->data(fixture.workspaceModel()->index(0, 0), WorkspaceListModel::WorkspaceIdRole)
                .toString();
        QVERIFY(fixture.workspaceModel()->archiveWorkspace(workspaceId, true));
        QCOMPARE(fixture.workspaceModel()->count(), 0);
        QCOMPARE(fixture.workspaceModel()->totalCount(), 1);

        QQuickItem* page = fixture.createPage(QSize(720, 600));
        QVERIFY2(page != nullptr, qPrintable(fixture.error()));
        QObject* emptyState = findByObjectName(page, QStringLiteral("contextsEmptyState"));
        QVERIFY(emptyState != nullptr);
        QCOMPARE(emptyState->property("title").toString(),
                 QStringLiteral("Só existem contextos arquivados."));
        QCOMPARE(emptyState->property("actionText").toString(),
                 QStringLiteral("Mostrar arquivados"));

        QObject* showArchived = findByText(page, QStringLiteral("Mostrar arquivados"));
        QVERIFY(showArchived != nullptr);
        QVERIFY(fixture.click(showArchived));
        QTRY_VERIFY(fixture.workspaceModel()->showArchived());
        QTRY_COMPARE(fixture.workspaceModel()->count(), 1);
        QTRY_VERIFY(!emptyState->property("visible").toBool());
    }

    void clearFiltersAlsoHidesArchivedAgain() {
        ContextsPageFixture fixture;
        QVERIFY2(fixture.isValid(), qPrintable(fixture.error()));
        QVERIFY(fixture.workspaceModel()->createWorkspace(QStringLiteral("Activo"), QString()));
        QVERIFY(fixture.workspaceModel()->createWorkspace(QStringLiteral("Arquivado"), QString()));
        const QString archivedId =
            fixture.workspaceModel()
                ->data(fixture.workspaceModel()->index(1, 0), WorkspaceListModel::WorkspaceIdRole)
                .toString();
        QVERIFY(fixture.workspaceModel()->archiveWorkspace(archivedId, true));
        fixture.workspaceModel()->setShowArchived(true);
        QCOMPARE(fixture.workspaceModel()->count(), 2);

        QQuickItem* page = fixture.createPage(QSize(720, 600));
        QVERIFY2(page != nullptr, qPrintable(fixture.error()));
        QQuickItem* searchField = findTextField(page, QStringLiteral("Pesquisar contextos..."));
        QVERIFY(searchField != nullptr);
        fixture.typeSearch(searchField, QStringLiteral("sem resultados"));
        QTRY_COMPARE(fixture.workspaceModel()->count(), 0);

        QObject* emptyState = findByObjectName(page, QStringLiteral("contextsEmptyState"));
        QVERIFY(emptyState != nullptr);
        QCOMPARE(emptyState->property("actionText").toString(), QStringLiteral("Limpar filtros"));
        QObject* clearButton = findByText(page, QStringLiteral("Limpar filtros"));
        QVERIFY(clearButton != nullptr);
        QVERIFY(fixture.click(clearButton));

        QTRY_VERIFY(!fixture.workspaceModel()->showArchived());
        QTRY_COMPARE(fixture.workspaceModel()->count(), 1);
        QTRY_COMPARE(searchField->property("text").toString(), QString());
        QTRY_VERIFY(!emptyState->property("visible").toBool());
    }

    void overviewKeepsFavoritesDuringUnmatchedSearch() {
        ContextsPageFixture fixture;
        QVERIFY2(fixture.isValid(), qPrintable(fixture.error()));
        QVERIFY(fixture.workspaceModel()->createWorkspace(QStringLiteral("Favorito"), QString()));
        const QString workspaceId =
            fixture.workspaceModel()
                ->data(fixture.workspaceModel()->index(0, 0), WorkspaceListModel::WorkspaceIdRole)
                .toString();
        QVERIFY(fixture.workspaceModel()->toggleFavorite(workspaceId));
        fixture.workspaceModel()->setSearchFilter(QStringLiteral("sem resultados"));
        QCOMPARE(fixture.workspaceModel()->count(), 0);

        QQuickItem* page = fixture.createPage(QStringLiteral("OverviewPage"), QSize(720, 600));
        QVERIFY2(page != nullptr, qPrintable(fixture.error()));
        QObject* favoritesList = findByObjectName(page, QStringLiteral("overviewFavoritesList"));
        QObject* noFavorites = findByObjectName(page, QStringLiteral("overviewNoFavoritesState"));
        QObject* noContexts = findByObjectName(page, QStringLiteral("overviewNoContextsState"));
        QVERIFY(favoritesList != nullptr);
        QVERIFY(noFavorites != nullptr);
        QVERIFY(noContexts != nullptr);
        QTRY_VERIFY(favoritesList->property("visible").toBool());
        QObject* favoriteCard = findByObjectName(page, QStringLiteral("overviewFavoriteCard"));
        QTRY_VERIFY(favoriteCard != nullptr);
        QTRY_VERIFY(findByText(favoriteCard, QStringLiteral("Favorito")) != nullptr);
        QVERIFY(!noFavorites->property("visible").toBool());
        QVERIFY(!noContexts->property("visible").toBool());
    }

    void overviewShowsOnlyEmptyDatabaseStateWhenEmpty() {
        ContextsPageFixture fixture;
        QVERIFY2(fixture.isValid(), qPrintable(fixture.error()));
        QCOMPARE(fixture.workspaceModel()->totalCount(), 0);

        QQuickItem* page = fixture.createPage(QStringLiteral("OverviewPage"), QSize(720, 600));
        QVERIFY2(page != nullptr, qPrintable(fixture.error()));
        QObject* noFavorites = findByObjectName(page, QStringLiteral("overviewNoFavoritesState"));
        QObject* noContexts = findByObjectName(page, QStringLiteral("overviewNoContextsState"));
        QVERIFY(noFavorites != nullptr);
        QVERIFY(noContexts != nullptr);
        QVERIFY(!noFavorites->property("visible").toBool());
        QVERIFY(noContexts->property("visible").toBool());
    }

    void overviewShowsModelErrorInsteadOfEmptyStates() {
        ContextsPageFixture fixture;
        QVERIFY2(fixture.isValid(), qPrintable(fixture.error()));
        QVERIFY(!fixture.workspaceModel()->createWorkspace(QString(), QString()));
        const QString errorMessage = fixture.workspaceModel()->errorMessage();
        QVERIFY(!errorMessage.isEmpty());

        QQuickItem* page = fixture.createPage(QStringLiteral("OverviewPage"), QSize(720, 600));
        QVERIFY2(page != nullptr, qPrintable(fixture.error()));
        QObject* favoritesList = findByObjectName(page, QStringLiteral("overviewFavoritesList"));
        QObject* noFavorites = findByObjectName(page, QStringLiteral("overviewNoFavoritesState"));
        QObject* noContexts = findByObjectName(page, QStringLiteral("overviewNoContextsState"));
        QObject* errorState = findByObjectName(page, QStringLiteral("overviewErrorState"));
        QVERIFY(favoritesList != nullptr);
        QVERIFY(noFavorites != nullptr);
        QVERIFY(noContexts != nullptr);
        QVERIFY(errorState != nullptr);
        QVERIFY(!favoritesList->property("visible").toBool());
        QVERIFY(!noFavorites->property("visible").toBool());
        QVERIFY(!noContexts->property("visible").toBool());
        QVERIFY(errorState->property("visible").toBool());
        QCOMPARE(errorState->property("message").toString(), errorMessage);
        QCOMPARE(errorState->property("actionText").toString(), QStringLiteral("Abrir contextos"));

        QSignalSpy openContextsSpy(page, SIGNAL(openContexts()));
        QVERIFY(openContextsSpy.isValid());
        QObject* openContexts = findByText(page, QStringLiteral("Abrir contextos"));
        QVERIFY(openContexts != nullptr);
        QVERIFY(fixture.click(openContexts));
        QCOMPARE(openContextsSpy.count(), 1);
    }

    void gridCardNeverExceedsNarrowContentWidth() {
        ContextsPageFixture fixture;
        QVERIFY2(fixture.isValid(), qPrintable(fixture.error()));
        QVERIFY(fixture.workspaceModel()->createWorkspace(QStringLiteral("Project"), QString()));
        fixture.settingsModel()->setViewMode(QStringLiteral("Grid"));
        QTRY_COMPARE(fixture.settingsModel()->viewMode(), QStringLiteral("Grid"));

        QQuickItem* page = fixture.createPage(QSize(340, 500));
        QVERIFY2(page != nullptr, qPrintable(fixture.error()));
        auto* card =
            qobject_cast<QQuickItem*>(findByObjectName(page, QStringLiteral("contextCard")));
        QTRY_VERIFY(card != nullptr);
        QTRY_VERIFY(card->width() <= card->parentItem()->width());
    }
};

QTEST_MAIN(ContextsPageTest)

#include "tst_contexts_page.moc"
