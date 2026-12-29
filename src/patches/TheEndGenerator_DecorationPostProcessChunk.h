#pragma once

#include "../PatchSite.h"

namespace magic::patches {

// 四个判断必须在同一函数内，并跳到同一处。保留区块查询和外层高度检查。
inline bool decorationPostProcessChunk(GameImage const& g, Entries const& e, Plan& plan) {
    constexpr char const* names[] = {"TheEndGenerator (-X,-Z)", "TheEndGenerator (+X,-Z)",
                                     "TheEndGenerator (-X,+Z)", "TheEndGenerator (+X,+Z)"};
    unsigned count = 0;
    Rva exit = 0;
    return g.find(e.decoration,
                  {0x48, 0x85, 0xC0, 0x74, 0x0F, 0x0F, 0xB6, 0x80, 0xF0, 0, 0, 0, 0x3C, 0x0A, 0x0F, 0x87},
                  [&](Rva test, Range f) {
                      if (!f.contains(test, 20)) return false;
                      auto target = g.rel32(test + 16);
                      if (count >= 4 || !f.contains(target) || target >= test ||
                          (count && (plan.found.decoration != f.begin || exit != target)))
                          return false;
                      exit = target;
                      plan.found.decoration = f.begin;
                      auto branch = test + 14;
                      auto name = names[count++];
                      // A six-byte JA may straddle the aligned 16-byte write window.
                      // CMP AL,AL sets ZF=1 and CF=0, so JA falls through for every byte.
                      if ((branch & 15u) + 6 > 16)
                          return plan.add(g, name, {test, test + 20}, branch - 2, {0x38, 0xC0});
                      return plan.skipJump(g, name, {test, test + 20}, branch);
                  }) &&
           count == 4;
}

} // namespace magic::patches
