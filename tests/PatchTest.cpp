#include "Patches.h"
#include <cstdio>

using namespace magic;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr); return 1; } } while (false)

int wmain(int argc, wchar_t** argv) {
    CHECK(argc == 2);
    HANDLE file = CreateFileW(argv[1], GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(file != INVALID_HANDLE_VALUE);
    HANDLE map = CreateFileMappingW(file, nullptr, PAGE_READONLY | SEC_IMAGE_NO_EXECUTE, 0, 0, nullptr);
    CHECK(map);
    auto* source = static_cast<Byte const*>(MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0));
    CHECK(matchesClient(source));

    // Reserve the RVA range, committing only the header and distinct test pages.
    constexpr size_t page = 4096;
    auto* srcDos = reinterpret_cast<IMAGE_DOS_HEADER const*>(source);
    auto* srcNt = reinterpret_cast<IMAGE_NT_HEADERS64 const*>(source + srcDos->e_lfanew);
    auto* image = static_cast<Byte*>(VirtualAlloc(nullptr, srcNt->OptionalHeader.SizeOfImage, MEM_RESERVE, PAGE_NOACCESS));
    CHECK(image && VirtualAlloc(image, page, MEM_COMMIT, PAGE_READWRITE));
    std::memcpy(image, source, page);
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(image);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(image + dos->e_lfanew);
    // LeviLauncher adds .nimp and .levildr without moving the original code.
    auto& size = nt->OptionalHeader.SizeOfImage;
    auto const actualSize = size;
    for (DWORD candidate : {0x12C01000u, 0x12C0C000u, 0x12C0D000u}) {
        size = candidate;
        CHECK(matchesClient(image));
    }
    size = 0x04AE3000;
    CHECK(!matchesClient(image));
    size = actualSize;
    nt->FileHeader.TimeDateStamp ^= 1;
    CHECK(!matchesClient(image));
    nt->FileHeader.TimeDateStamp ^= 1;
    auto* code = IMAGE_FIRST_SECTION(nt);
    CHECK(std::memcmp(code->Name, ".text", 6) == 0);
    code->VirtualAddress += 0x1000;
    CHECK(!matchesClient(image));
    code->VirtualAddress -= 0x1000;
    CHECK(matchesClient(image));
    DWORD old{};
    auto protect = [&](size_t index, DWORD mode) {
        return VirtualProtect(image + sites[index].rva, sizeof(Block), mode, &old);
    };
    constexpr DWORD pages[] = {0x04AE3000, 0x032CB000, 0x0C567000, 0x032CF000, 0x0C5C6000};
    for (auto offset : pages) {
        CHECK(VirtualAlloc(image + offset, page, MEM_COMMIT, PAGE_READWRITE));
        std::memcpy(image + offset, source + offset, page);
        CHECK(VirtualProtect(image + offset, page, PAGE_EXECUTE_READ, &old));
    }
    static_assert(sites.size() == 8);
    auto verify = [&](bool enabled) {
        constexpr DWORD branches[] = {0x4AE3697, 0x32CBA76, 0xC5C60C0, 0xC5C6118, 0xC5C6170, 0xC5C61C8};
        constexpr Byte nop[] = {0x66,0x0f,0x1f,0x44,0,0};
        for (size_t i = 0; i < std::size(branches); ++i) {
            auto b = branches[i];
            auto destination = i == 0 ? 0x4AE3450u : i == 1 ? 0x32CB870u : 0xC5C5CFBu;
            std::int32_t disp{};
            std::memcpy(&disp, source + b + 2, sizeof(disp));
            if (source[b] != 0x0F || source[b+1] != (i < 2 ? 0x85 : 0x87) || b + 6 + disp != destination) return false;
            if (i >= 2 && (image[b-2] != 0x3C || image[b-1] != 10 || image[b-11] != 0x74
                           || b-9+image[b-10] != b+6)) return false;
        }
        // The outer v66 > 0 gate and the call inside the innermost block must be unchanged.
        constexpr Byte outer[] = {0x0F,0x8E,0xCE,0xFC,0xFF,0xFF};
        constexpr Byte inner[] = {0xE8,0xB9,0xF6,0xCC,0xFB};
        if (std::memcmp(image + 0xC5C6027, outer, sizeof(outer)) ||
            std::memcmp(image + 0xC5C6222, inner, sizeof(inner))) return false;
        constexpr DWORD jump = 0x0C567064, call = 0x0C5670C0, field = 0x032CFE77;
        if (enabled && (image[jump] != 0xEB || jump + 2 + image[jump+1] != 0x0C567088)) return false;
        std::int32_t relative{};
        std::memcpy(&relative, image + call + 1, sizeof(relative));
        if (image[call] != 0xE8 || call + 5 + relative != 0x02D80700) return false;
        constexpr Byte loads[] = {0x8B,0x4F,0x6C,0x44,0x8B,0x47,0x74};
        if (std::memcmp(source + field - 2, loads, sizeof(loads)) != 0) return false;
        if (image[field] != (enabled ? 116 : 108) || image[field + 4] != 116) return false;
        constexpr Byte direct[] = {0xEB,0x22,0x90};
        for (auto offset : pages) {
            MEMORY_BASIC_INFORMATION mbi{};
            if (!VirtualQuery(image + offset, &mbi, sizeof(mbi)) || mbi.Protect != PAGE_EXECUTE_READ) return false;
            for (auto j = offset; j < offset + page; ++j) {
                Byte wanted = source[j];
                if (enabled) {
                    for (auto branch : branches)
                        if (j >= branch && j < branch + sizeof(nop)) wanted = nop[j - branch];
                    if (j >= jump && j < jump + sizeof(direct)) wanted = direct[j - jump];
                    if (j == field) wanted = 116;
                }
                if (image[j] != wanted) return false;
            }
        }
        return true;
    };

    Patches patches;
    image[0] ^= 1;
    CHECK(patches.enable(image) && verify(false));
    image[0] ^= 1;
    for (DWORD pos : {0x04AE3697u, 0x032CBA76u, 0x0C567064u, 0x032CFE77u, 0x0C567080u, 0x0C5670C1u,
                      0x0C5C60C0u, 0x0C5C6118u, 0x0C5C6170u, 0x0C5C61C8u,
                      0x0C5C60BFu, 0x0C5C6117u, 0x0C5C616Fu, 0x0C5C61C7u}) {
        CHECK(VirtualProtect(image + pos, 1, PAGE_READWRITE, &old));
        image[pos] ^= 1;
        CHECK(patches.enable(image));
        CHECK(image[pos] == (source[pos] ^ 1));
        image[pos] ^= 1;
        CHECK(VirtualProtect(image + pos, 1, PAGE_EXECUTE_READ, &old));
        CHECK(verify(false));
    }
    for (int pass = 0; pass < 2; ++pass) {
        CHECK(!patches.enable(image) && verify(true));
        CHECK(!patches.enable(image) && verify(true));
        CHECK(!patches.disable(image) && verify(false));
        CHECK(!patches.disable(image) && verify(false));
    }
    CHECK(!patches.enable(image));
    CHECK(protect(0, PAGE_READWRITE));
    auto* conflict = image + 0x04AE3697;
    *conflict = 0x90;
    CHECK(patches.disable(image) && *conflict == 0x90);
    *conflict = 0x66;
    CHECK(protect(0, PAGE_EXECUTE_READ));
    CHECK(!patches.disable(image) && verify(false));
    VirtualFree(image, 0, MEM_RELEASE);
    UnmapViewOfFile(source);
    CloseHandle(map);
    CloseHandle(file);
    std::puts("PASS: 8 sites on 5 pages, 4 End branches, null/height guards, inner call, previous patches, conflicts and restore.");
    return 0;
}
