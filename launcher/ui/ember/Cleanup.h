// SPDX-License-Identifier: GPL-3.0-only
#pragma once

class QWidget;

namespace ember::cleanup {
// "Free up space": shows how much room old game logs, crash reports and old world backups take,
// and deletes them when you press the button. Worlds, screenshots, mods and settings are never touched.
void showDialog(QWidget* parent);
}  // namespace ember::cleanup
