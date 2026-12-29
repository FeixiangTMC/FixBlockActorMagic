#include "Patches.h"
#include "Expected.h"
#include <cstdio>

using namespace magic;
using namespace expected;
#define CHECK(expr)                                                                                               \
    do {                                                                                                          \
        if (!(expr)) {                                                                                            \
            std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr);                                          \
            return 1;                                                                                             \
        }                                                                                                         \
    } while (false)

int wmain(int argc, wchar_t** argv) {
    CHECK(argc == 2);
    if (!supportedClient(argv[1])) {
        std::fprintf(stderr, "Unsupported client file version.\n");
        return 2;
    }
    GameImage game(argv[1]);
    CHECK(game.text);
    auto source = game.data;
    Plan scoped{}, scan{};
    if (auto error = discover(game, entries, scoped)) {
        std::fprintf(stderr, "FAIL scoped: %s\n", error);
        return 1;
    }
    if (auto error = discover(game, {}, scan)) {
        std::fprintf(stderr, "FAIL independent search: %s\n", error);
        return 1;
    }
    CHECK(scan.used == 8 && scoped.used == 8);
    CHECK(scan.found.piston == entries.piston && scan.found.tick == entries.tick &&
          scan.found.endSet == entries.endSet && scan.found.fixup == entries.fixup &&
          scan.found.decoration == entries.decoration && scan.found.baseSet == entries.baseSet);
    auto const& sites = scoped.sites;
    for (size_t i = 0; i < scan.used; ++i) {
        CHECK(sites[i].rva == scan.sites[i].rva && sites[i].original == scan.sites[i].original &&
              sites[i].patched == scan.sites[i].patched);
    }
    auto invalid = entries;
    invalid.piston = entries.tick;
    Plan refused{};
    CHECK(discover(game, invalid, refused) && !refused.used);
    invalid = entries;
    invalid.endSet = entries.fixup;
    CHECK(discover(game, invalid, refused) && !refused.used);
    invalid = entries;
    invalid.fixup = entries.endSet;
    CHECK(discover(game, invalid, refused) && !refused.used);
    invalid = entries;
    invalid.baseSet = entries.endSet;
    CHECK(discover(game, invalid, refused) && !refused.used);
    constexpr size_t page = 4096;
    auto* image = static_cast<Byte*>(VirtualAlloc(nullptr, game.text.end, MEM_RESERVE, PAGE_NOACCESS));
    CHECK(image && VirtualAlloc(image, page, MEM_COMMIT, PAGE_READWRITE));
    std::memcpy(image, source, page);
    CHECK(game.matchesLoadedImage(image));
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(image);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(image + dos->e_lfanew);
    auto size = nt->OptionalHeader.SizeOfImage;
    nt->OptionalHeader.SizeOfImage = game.text.end - 1;
    CHECK(!game.matchesLoadedImage(image));
    nt->OptionalHeader.SizeOfImage = size + 0x1000;
    CHECK(game.matchesLoadedImage(image));
    nt->OptionalHeader.SizeOfImage = size;
    DWORD old{};
    auto protect = [&](size_t index, DWORD mode) {
        return VirtualProtect(image + sites[index].rva, sizeof(Block), mode, &old);
    };
    constexpr Rva mask = 0xFFFFF000u;
    constexpr Rva pages[]{branches[0] & mask, branches[1] & mask, jump & mask, field & mask, branches[2] & mask};
    for (auto offset : pages) {
        CHECK(VirtualAlloc(image + offset, page, MEM_COMMIT, PAGE_READWRITE));
        std::memcpy(image + offset, source + offset, page);
        CHECK(VirtualProtect(image + offset, page, PAGE_EXECUTE_READ, &old));
    }
    auto verify = [&](bool enabled) {
        constexpr Byte nop[] = {0x66, 0x0f, 0x1f, 0x44, 0, 0};
        for (size_t i = 0; i < std::size(branches); ++i) {
            auto b = branches[i];
            auto destination = exits[i < 2 ? i : 2];
            std::int32_t disp{};
            std::memcpy(&disp, source + b + 2, sizeof(disp));
            if (source[b] != 0x0F || source[b + 1] != (i < 2 ? 0x85 : 0x87) || b + 6 + disp != destination)
                return false;
            if (i >= 2 && (source[b - 2] != 0x3C || source[b - 1] != 10 || image[b - 11] != 0x74 ||
                           b - 9 + image[b - 10] != b + 6))
                return false;
        }
        if (std::memcmp(image + heightGate, outer, sizeof(outer)) ||
            std::memcmp(image + innerCall, inner, sizeof(inner)))
            return false;
        if (enabled && (image[jump] != 0xEB || jump + 2 + image[jump + 1] != call - 56)) return false;
        std::int32_t relative{};
        std::memcpy(&relative, image + call + 1, sizeof(relative));
        if (image[call] != 0xE8 || call + 5 + relative != entries.baseSet) return false;
        constexpr Byte loads[] = {0x8B, 0x4F, 0x6C, 0x44, 0x8B, 0x47, 0x74};
        if (std::memcmp(source + field - 2, loads, sizeof(loads)) != 0) return false;
        if (image[field] != (enabled ? 116 : 108) || image[field + 4] != 116) return false;
        constexpr Byte direct[] = {0xEB, 0x22, 0x90};
        for (auto offset : pages) {
            MEMORY_BASIC_INFORMATION mbi{};
            if (!VirtualQuery(image + offset, &mbi, sizeof(mbi)) || mbi.Protect != PAGE_EXECUTE_READ) return false;
            for (auto j = offset; j < offset + page; ++j) {
                Byte wanted = source[j];
                if (enabled) {
                    for (auto branch : branches)
                        if (branch != compareOnly && j >= branch && j < branch + sizeof(nop)) wanted = nop[j - branch];
                    if (compareOnly && j + 2 == compareOnly) wanted = 0x38;
                    if (compareOnly && j + 1 == compareOnly) wanted = 0xC0;
                    if (j >= jump && j < jump + sizeof(direct)) wanted = direct[j - jump];
                    if (j == field) wanted = 116;
                }
                if (image[j] != wanted) return false;
            }
        }
        return true;
    };

    Patches patches;
    CHECK(patches.enable(image, game, invalid) && verify(false));
    for (Rva pos : {branches[0], branches[1], jump, field, jump + 28, call + 1, branches[2], branches[3],
                    branches[4], branches[5], branches[2]-1, branches[3]-1, branches[4]-1, branches[5]-1}) {
        CHECK(VirtualProtect(image + pos, 1, PAGE_READWRITE, &old));
        image[pos] ^= 1;
        CHECK(patches.enable(image, game, entries));
        CHECK(image[pos] == (source[pos] ^ 1));
        image[pos] ^= 1;
        CHECK(VirtualProtect(image + pos, 1, PAGE_EXECUTE_READ, &old));
        CHECK(verify(false));
    }
    for (int pass = 0; pass < 2; ++pass) {
        CHECK(!patches.enable(image, game, entries) && verify(true));
        CHECK(!patches.enable(image, game, entries) && verify(true));
        CHECK(!patches.disable(image) && verify(false));
        CHECK(!patches.disable(image) && verify(false));
    }
    CHECK(!patches.enable(image, game, entries));
    CHECK(protect(0, PAGE_READWRITE));
    auto* conflict = image + branches[0];
    *conflict = 0x90;
    CHECK(patches.disable(image) && *conflict == 0x90);
    *conflict = 0x66;
    CHECK(protect(0, PAGE_EXECUTE_READ));
    CHECK(!patches.disable(image) && verify(false));
    VirtualFree(image, 0, MEM_RELEASE);
    std::puts("PASS: 8 sites on 5 pages, 4 End branches, null/height guards, inner call, previous patches, "
              "conflicts and restore.");
    return 0;
}
