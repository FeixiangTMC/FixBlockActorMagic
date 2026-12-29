#pragma once

#include "../PatchSite.h"

namespace magic::patches {

// 即使方块实体类型不同，也继续调用 tick。
inline constexpr std::array tickBlockEntities{
    makeSite<6>(
        "LevelChunk::tickBlockEntities", 0x032CBA70,
        {0x8B, 0x4D, 0xF8, 0x38, 0x45, 0xF0, 0x0F, 0x85, 0xF4, 0xFD, 0xFF, 0xFF, 0x48, 0x8B, 0x01, 0x48},
        nop6)
};

} // namespace magic::patches
