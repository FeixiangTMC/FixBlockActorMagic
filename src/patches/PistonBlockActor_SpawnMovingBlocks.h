#pragma once

#include "../PatchSite.h"

namespace magic::patches {

// 保留比较和外层检查，方块类型不同时也继续处理。
inline constexpr std::array spawnMovingBlocks{
    makeSite<7>(
        "PistonBlockActor::_spawnMovingBlocks", 0x04AE3690,
        {0x84, 0x61, 0x0A, 0x48, 0x3B, 0x78, 0x68, 0x0F, 0x85, 0xB3, 0xFD, 0xFF, 0xFF, 0x48, 0x8B, 0x06},
        nop6)
};

} // namespace magic::patches
