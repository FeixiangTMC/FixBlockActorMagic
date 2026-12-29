#pragma once

#include "../PatchSite.h"

namespace magic::patches {

// 仅将 v9 的读取偏移从 108 改为 116，保留相邻的 v10 读取。
inline constexpr std::array fixupCorruptedBlockActors{
    makeSite<7>(
        "LevelChunk::_fixupCorruptedBlockActors", 0x032CFE70,
        {0x45, 0x30, 0x89, 0x55, 0x34, 0x8B, 0x4F, 0x6C, 0x44, 0x8B, 0x47, 0x74, 0x83, 0xC0, 0x10, 0x89},
        std::array<Byte, 1>{0x74})
};

} // namespace magic::patches
