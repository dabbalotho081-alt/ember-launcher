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
}  // namespace SysInfo
