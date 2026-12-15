// SPDX-License-Identifier: GPL-3.0-only
#pragma once

class QWidget;
class MinecraftInstance;

namespace ember::backups {
// The "World backups" window: back up a profile's worlds now, restore a backup as a copy, open the folder.
void showDialog(QWidget* parent);
// Called when a game closes: backs up the worlds that changed, if automatic backups are on.
void afterGame(MinecraftInstance* inst);
}  // namespace ember::backups
