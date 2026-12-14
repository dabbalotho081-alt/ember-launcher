// SPDX-License-Identifier: GPL-3.0-only
#pragma once

class QWidget;

// Ember: shaders made easy. The 26.2 Max profile includes Iris with shaders off. This window lists a few well-known
// shader packs, from very light to heavy, marks the ones that suit this PC's graphics, and when you pick one it
// downloads it from Modrinth (checked against Modrinth's SHA-512) into the profile's shaderpacks folder and turns it on
// in config/iris.properties. Packs aren't included in the installer; each comes from its author's Modrinth page.
namespace ember::shaders {
void showDialog(QWidget* parent);
}  // namespace ember::shaders
