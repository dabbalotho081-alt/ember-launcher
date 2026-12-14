// SPDX-License-Identifier: GPL-3.0-only
#pragma once

class QWidget;

// Ember: "Optimize for my PC". Reads the PC's graphics card, processor and memory, sorts the card into one of three
// tiers (built-in graphics, mid-range, fast) and, for the goal you pick (most FPS, balanced or best looks), writes the
// video settings into each chosen profile's options.txt. The settings that live in mods (FSR, frame generation and
// anti-lag) go into config/ember-optimize.json, which the Ember Client mod applies once on the next start.
namespace ember::optimize {
void showDialog(QWidget* parent);
}  // namespace ember::optimize
