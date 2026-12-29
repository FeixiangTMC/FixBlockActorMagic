#pragma once
#include "PatchSite.h"

// Independent reference values for 1.26.51.1, never compiled into the DLL.
namespace expected {
using namespace magic;
constexpr Entries entries{0x04AE3330, 0x032CB470, 0x0C567040, 0x032CFE00, 0x0C5C5390, 0x02D80700};
constexpr Rva branches[]{0x4AE3697, 0x32CBA76, 0xC5C60C0, 0xC5C6118, 0xC5C6170, 0xC5C61C8};
constexpr Rva exits[]{0x4AE3450, 0x32CB870, 0xC5C5CFB};
constexpr Rva jump = 0xC567064, call = 0xC5670C0, field = 0x32CFE77;
constexpr Rva heightGate = 0xC5C6027, innerCall = 0xC5C6222, compareOnly = 0;
constexpr Byte outer[]{0x0F, 0x8E, 0xCE, 0xFC, 0xFF, 0xFF};
constexpr Byte inner[]{0xE8, 0xB9, 0xF6, 0xCC, 0xFB};
} // namespace expected
