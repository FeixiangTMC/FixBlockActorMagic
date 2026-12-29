#pragma once

#include "../PatchSite.h"

namespace magic::patches {

// 验证空指针和 <= 10 的路径、参数转发与 setBlock 的直接调用。
inline bool endSetBlock(GameImage const& g, Entries const& e, Plan& plan) {
    return g.find(e.endSet, {0x0F, 0xB6, 0x80, 0xF0, 0, 0, 0, 0x3C, 0x0A, 0x76, 4, 0x31, 0xC0, 0xEB, 0x3D},
                  [&](Rva load, Range f) {
                      auto start = load - 21, forward = load + 15, call = forward + 56;
                      if (!f.contains(start, call + 5 - start) ||
                          !g.bytes(start, {0x48, 0x8B, 1, 0x48, 0x8B, 0x80, 0x40, 1, 0, 0, 0xFF, 0x15}) ||
                          !g.bytes(load - 5, {0x48, 0x85, 0xC0, 0x74, 0x0F}) ||
                          !g.bytes(forward, {0x48, 0x8B, 0x84, 0x24, 0xA8, 0, 0, 0, 0x48, 0x8B, 0x8C, 0x24, 0xA0,
                                             0, 0, 0, 0x0F, 0x57, 0xC0}) ||
                          !g.bytes(call - 12,
                                   {0x4C, 0x89, 0xF1, 0x48, 0x89, 0xDA, 0x49, 0x89, 0xF8, 0x41, 0x89, 0xF1, 0xE8}))
                          return true;
                      auto target = g.rel32(call + 1);
                      if (!target || g.function(target).begin != target || f.contains(target) ||
                          (e.baseSet && target != e.baseSet))
                          return true;
                      if (plan.found.endSet) return false;
                      plan.found.endSet = f.begin;
                      plan.found.baseSet = target;
                      return plan.add(g, "EndDecorationBlockSource::setBlock", {start, call + 5}, start,
                                      {0xEB, static_cast<Byte>(forward - start - 2), 0x90});
                  }) &&
           plan.found.endSet;
}

} // namespace magic::patches
