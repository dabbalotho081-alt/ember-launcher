// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QString>

class QWidget;

// Ember: Lossless Scaling is a separate paid frame generation app on Steam. When you've installed it and turned this on,
// Ember keeps an "Ember (Minecraft)" profile in its settings with the options you pick here, and starts it with the game.
// Ember doesn't include, copy or change the app itself.
namespace ember::lossless {
// Full path of LosslessScaling.exe from your Steam libraries, or empty when it isn't installed.
QString findExe();
// Lossless Scaling's own settings file, %LOCALAPPDATA%\Lossless Scaling\Settings.xml.
QString settingsFile();
bool isRunning();
// Before a launch: writes the Ember profile (only while Lossless Scaling is closed, because it saves its own copy when it
// closes), starts it, and tells the Ember Client mod through config/ember-lossless.json so it turns its own frame
// generation off for this session.
void prepareLaunch(const QString& gameRoot);
// The "Lossless Scaling..." window in the launcher's menu.
void showSettings(QWidget* parent);
}  // namespace ember::lossless
