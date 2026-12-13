// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Ember Launcher - a fork of Prism Launcher, not affiliated with or endorsed by it.
 *  Ember's own theme, written for Ember Launcher.
 */
#pragma once

#include "FusionTheme.h"

// Ember Launcher's own look: a dark, flat theme with ember orange highlights.
class EmberTheme : public FusionTheme {
   public:
    virtual ~EmberTheme() {}

    QString id() override;
    QString name() override;
    QString tooltip() override;
    bool hasStyleSheet() override;
    QString appStyleSheet() override;
    QPalette colorScheme() override;
    double fadeAmount() override;
    QColor fadeColor() override;
};
