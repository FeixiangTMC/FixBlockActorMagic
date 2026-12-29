#pragma once

#include "../PatchSite.h"

namespace magic::patches {

// 核对类型查询和 tick 两个虚调用，以及跳过 tick 与执行完 tick 的汇合点。
inline bool tickBlockEntities(GameImage const& g, Entries const& e, Plan& plan) {
    return g.find(e.tick, {0x38, 0x45, 0xF0, 0x0F, 0x85}, [&](Rva cmp, Range f) {
        if (!f.contains(cmp - 18, 50)) return true;
        auto tail = cmp + (g.data[cmp + 26] == 0x90 ? 27 : 26);
        auto skip = g.rel32(cmp + 5);
        if (!g.bytes(cmp - 18, {0x48, 0x8B, 0x40, 0x18, 0x48, 0x8B, 0x4D, 0xF8, 0xFF, 0x15}) ||
            !g.bytes(cmp - 4, {0x48, 0x8B, 0x4D, 0xF8}) ||
            !g.bytes(cmp + 9, {0x48, 0x8B, 0x01, 0x48, 0x8B, 0x40, 0x20, 0x48, 0x8B, 0x55, 0xE8, 0xFF, 0x15}) ||
            !f.contains(skip) || skip >= cmp || g.data[tail] != 0xE9 || g.rel32(tail + 1) != skip)
            return true;
        if (plan.found.tick) return false;
        plan.found.tick = f.begin;
        return plan.skipJump(g, "LevelChunk::tickBlockEntities", {cmp - 18, tail + 5}, cmp + 3);
    }) && plan.found.tick;
}

} // namespace magic::patches
