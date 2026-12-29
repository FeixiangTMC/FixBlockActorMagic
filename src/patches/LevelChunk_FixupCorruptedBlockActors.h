#pragma once

#include "../PatchSite.h"

namespace magic::patches {

// 确认子区块坐标读取及连续的边界加载。v9 使用与 v10 相同的位移。
inline bool fixupCorruptedBlockActors(GameImage const& g, Entries const& e, Plan& plan) {
    return g.find(e.fixup, {0x8B, 0x4F, 0x6C, 0x44, 0x8B, 0x47, 0x74, 0x83, 0xC0, 0x10}, [&](Rva loads, Range f) {
        if (!f.contains(loads - 24, 55) ||
            !g.bytes(loads - 24,
                     {0x41, 0x0F, 0xBE, 0x44, 0x24, 0x61, 0x8B, 0x4F, 0x60, 0x8B, 0x57, 0x68, 0xC1, 0xE0, 4}) ||
            !g.bytes(loads + 21, {0x89, 0x4D, 0x0C, 0x89, 0x45, 0x10, 0x44, 0x89, 0x45, 0x14}))
            return true;
        if (plan.found.fixup) return false;
        plan.found.fixup = f.begin;
        return plan.add(g, "LevelChunk::_fixupCorruptedBlockActors", {loads - 24, loads + 31}, loads + 2,
                        {g.data[loads + 6]});
    }) && plan.found.fixup;
}

} // namespace magic::patches
