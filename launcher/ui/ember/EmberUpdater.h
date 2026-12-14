// SPDX-License-Identifier: GPL-3.0-only
#pragma once

class QWidget;

// Ember updates: checks Ember's own GitHub release for a newer build and, when you say yes, downloads it,
// closes Ember, installs it over this copy and opens Ember again. Your accounts, profiles, worlds and
// settings are kept, because neither the installer nor the portable zip contains them.
namespace ember::updater {
// Build number this copy was made from (0 for a copy built by hand, which never updates itself).
int currentBuild();
// manual: from "Check for updates" in the menu, so it also says when Ember is up to date.
void check(QWidget* parent, bool manual);
}  // namespace ember::updater
