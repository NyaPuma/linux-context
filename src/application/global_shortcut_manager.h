#pragma once

#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

class QAction;
class QKeySequence;

class GlobalShortcutManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)

  public:
    explicit GlobalShortcutManager(QObject* parent = nullptr);
    ~GlobalShortcutManager() override;

    [[nodiscard]] QStringList workspaceIds() const;
    [[nodiscard]] QVariantList contexts() const;
    [[nodiscard]] QString shortcut(const QString& workspaceId) const;
    [[nodiscard]] QString errorMessage() const;

    void setWorkspaceName(const QString& workspaceId, const QString& name);
    bool setShortcut(const QString& workspaceId, const QString& sequence);
    bool clearShortcut(const QString& workspaceId);
    void sync(const QStringList& workspaceIds);
    // Remove as sequências de todos os contextos, mas mantém os QAction. Só para testes:
    // remoção/arquivação em produção usa sync()/removeAction().
    void unregisterAll();

  Q_SIGNALS:
    void globalActivationRequested(const QString& workspaceId);
    void shortcutChanged(const QString& workspaceId, const QString& sequence);
    void errorMessageChanged();
    void contextsChanged();

  protected:
    // Testes substituem esta verificação sem registar atalhos de outros processos.
    [[nodiscard]] virtual bool isGlobalShortcutAvailable(const QKeySequence& sequence,
                                                         const QString& component) const;
    virtual bool registerShortcut(QAction* action, const QKeySequence& sequence);
    // Costuras para testes sem daemon: leitura, restauro e remoção no KGlobalAccel.
    [[nodiscard]] virtual QList<QKeySequence> storedShortcut(QAction* action) const;
    virtual void autoloadShortcut(QAction* action);
    virtual void removeStoredShortcuts(QAction* action);

  private:
    void removeAction(const QString& workspaceId);
    void setError(const QString& message);

    QHash<QString, QAction*> m_actions;
    QHash<QString, QMetaObject::Connection> m_triggerConnections;
    QHash<QString, QString> m_sequences;
    QHash<QString, QString> m_names;
    QString m_errorMessage;
};
