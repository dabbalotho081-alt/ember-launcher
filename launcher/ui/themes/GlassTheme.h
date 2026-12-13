// SPDX-License-Identifier: GPL-3.0-only
// Ember Launcher: the Liquid Glass theme, drawn by Ember. Not made by or affiliated with Apple.
#pragma once

#include "EmberTheme.h"

class GlassTheme : public EmberTheme {
   public:
    virtual ~GlassTheme() {}

    QString id() override;
    QString name() override;
    QString tooltip() override;
    QString appStyleSheet() override;
    QPalette colorScheme() override;
    QColor fadeColor() override;
};
