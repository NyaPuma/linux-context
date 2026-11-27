#pragma once

#include <QObject>
#include <QString>

class InstanceController final : public QObject {
    Q_OBJECT

  public:
    explicit InstanceController(QString serviceName, QObject* parent = nullptr);
    ~InstanceController() override;

    [[nodiscard]] bool tryAcquire();
    void requestRaise();

  Q_SIGNALS:
    void raiseRequested();

  private:
    QString m_serviceName;
    bool m_acquired = false;
};
