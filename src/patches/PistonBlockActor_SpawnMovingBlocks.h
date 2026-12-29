#pragma once

#include "../PatchSite.h"

namespace magic::patches {

// 两个分支必须回到同一循环位置，排除其他方块类型比较。
inline bool spawnMovingBlocks(GameImage const& g, Entries const& e, Plan& plan) {
    return g.find(e.piston, {0x48, 0x3B, 0x78, 0x68, 0x0F, 0x85}, [&](Rva cmp, Range f) {
        if (!f.contains(cmp - 31, 51)) return true;
        auto prev = cmp - (g.data[cmp - 1] == 0x90 && g.bytes(cmp - 7, {0xFF, 0x15}) ? 31 : 30);
        auto skip = g.rel32(cmp + 6);
        if (!g.bytes(prev, {0x0F, 0x84}) || !f.contains(skip) || skip >= prev || g.rel32(prev + 2) != skip ||
            !g.bytes(prev + 6, {0x48, 0x8B, 0x7B, 0x68, 0x48, 0x8B, 0x06, 0x48, 0x8B, 0x40, 0x10}) ||
            !g.bytes(prev + 24, {0xFF, 0x15}) ||
            !g.bytes(cmp + 10, {0x48, 0x8B, 0x06, 0x48, 0x8B, 0x80, 0x58, 1, 0, 0}))
            return true;
        if (plan.found.piston) return false;
        plan.found.piston = f.begin;
        return plan.skipJump(g, "PistonBlockActor::_spawnMovingBlocks", {prev, cmp + 20}, cmp + 4);
    }) && plan.found.piston;
}

} // namespace magic::patches
