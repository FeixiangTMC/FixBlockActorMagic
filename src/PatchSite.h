#pragma once

#include "GameImage.h"

namespace magic {
using Block = std::array<Byte, 16>;

struct Entries {
    Rva piston{}, tick{}, endSet{}, fixup{}, decoration{}, baseSet{};
};

struct Site {
    char const* name{};
    Rva rva{};
    Block original{}, patched{};
    Range context{};
};

struct Plan {
    std::array<Site, 8> sites{};
    Entries found{};
    std::size_t used{};

    bool add(GameImage const& game, char const* name, Range context, Rva edit,
             std::initializer_list<Byte> replacement) {
        auto base = edit & ~Rva{15};
        if (used >= sites.size() || !context.contains(edit, replacement.size()) ||
            !game.text.contains(context.begin, context.end - context.begin) || !game.text.contains(base, 16) ||
            edit - base + replacement.size() > 16)
            return false;
        for (std::size_t i = 0; i < used; ++i)
            if (sites[i].rva == base) return false;
        auto& site = sites[used++];
        site = {name, base, {}, {}, context};
        std::memcpy(site.original.data(), game.data + base, 16);
        site.patched = site.original;
        std::copy(replacement.begin(), replacement.end(), site.patched.begin() + (edit - base));
        return true;
    }
    bool skipJump(GameImage const& game, char const* name, Range context, Rva branch) {
        return add(game, name, context, branch, {0x66, 0x0F, 0x1F, 0x44, 0, 0});
    }
};
} // namespace magic
