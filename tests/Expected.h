#pragma once
#include "PatchSite.h"

// Independent reference values for 1.26.60.5, never compiled into the DLL.
namespace expected {
using namespace magic;
constexpr Entries entries{0x04C49FD0, 0x03857CC0, 0x0CDA6E90, 0x0385C500, 0x0D1ED640, 0x032CE930};
constexpr Rva branches[]{0x4C4A345, 0x3858297, 0xD1EE31A, 0xD1EE373, 0xD1EE3CC, 0xD1EE425};
constexpr Rva exits[]{0x4C4A0E0, 0x38580C0, 0xD1EDF53};
constexpr Rva jump = 0xCDA6EB4, call = 0xCDA6F10, field = 0x385C577;
constexpr Rva heightGate = 0xD1EE286, innerCall = 0xD1EE47F, compareOnly = 0xD1EE3CC;
constexpr Byte outer[]{0x0F, 0x8E, 0xC7, 0xFC, 0xFF, 0xFF};
constexpr Byte inner[]{0xE8, 0xDC, 0xD5, 0x0C, 0xFD};
static_assert(FBAM_END_SET_RVA == entries.endSet && FBAM_FIXUP_RVA == entries.fixup);
} // namespace expected
