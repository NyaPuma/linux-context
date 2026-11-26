#pragma once

#include "database.h"
#include "domain/automation_action.h"

#include <QList>

class AutomationRepository final {
  public:
    static constexpr int kMaxRuns = 50;

    explicit AutomationRepository(Database* database);

    [[nodiscard]] bool initialize(QString* error = nullptr);
    [[nodiscard]] bool saveRun(const AutomationRun& run, QString* error = nullptr);
    [[nodiscard]] QList<AutomationRun> history(QString* error = nullptr) const;

  private:
    Database* m_database = nullptr;
    bool m_initialized = false;
};
