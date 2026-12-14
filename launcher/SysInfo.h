#pragma once

#include <cstdint>

#include <QString>

namespace SysInfo {
QString currentSystem();
QString useQTForArch();
QString getSupportedJavaArchitecture();
int defaultMaxJvmMem();
// Ember: memory picked from this PC's RAM for a smooth game. Returns 0 when RAM can't be read.
int emberAutoMaxMemMiB();
int emberAutoMinMemMiB();
// Ember: true on CPUs with 4 or fewer threads (for example a Core i3-6100, Core i5-6500 or Ryzen 3 1200).
bool emberFewCpuThreads();
}  // namespace SysInfo
