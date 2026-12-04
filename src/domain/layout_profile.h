#pragma once

#include "domain/display_snapshot.h"
#include "domain/window_layout.h"

#include <QList>
#include <QString>

// Profile belongs to the workspace: recapturing the raw layout never deletes the other profiles.
struct LayoutProfile final {
    QString id;
    QString workspaceId;
    QString name;
    QString outputKey;
    QString outputSerial;
    int width = 0;
    int height = 0;
    int scalePercent = 100;
    bool isDefault = false;
    QList<WindowRule> rules;
    QList<DisplaySnapshot> displays;
};

// Minimal legacy profile normalization: 1 snapshot from scalars, without inventing an origin.
[[nodiscard]] inline DisplaySnapshot legacyDisplaySnapshot(const LayoutProfile& profile) {
    DisplaySnapshot snapshot;
    snapshot.name = profile.outputKey;
    snapshot.serialNumber = profile.outputSerial;
    snapshot.width = profile.width;
    snapshot.height = profile.height;
    snapshot.scalePercent = profile.scalePercent;
    snapshot.hasLogicalOrigin = false;
    return snapshot;
}
