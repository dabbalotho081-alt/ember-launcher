// SPDX-License-Identifier: GPL-3.0-only
#pragma once

class MinecraftInstance;
class QWidget;

// Ember: after the game crashes, reads the game's output, logs/latest.log and the newest crash report, looks for the
// usual causes (a missing or wrong mod, two mods that clash, a mod that failed to patch the game, too little memory,
// the wrong Java, the graphics driver, a shader pack) and offers a one-click fix where there is a safe one.
// Turning a mod off renames its file to .disabled, which the Mods page can turn back on.
namespace ember::crash {
void check(MinecraftInstance* instance, QWidget* parent);
}  // namespace ember::crash
