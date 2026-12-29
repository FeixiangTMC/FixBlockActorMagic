#pragma once

#include <array>
#include <cstdint>

namespace magic::client {
// These are function entries, never write addresses. Omit an import only when
// the client SDK marks it MCNAPI. The same instruction checks still apply.
inline constexpr std::array<unsigned, 4> version{1, 26, 60, 5};
#define FBAM_END_SET_RVA 0x0CDA6E90u
#define FBAM_FIXUP_RVA   0x0385C500u
} // namespace magic::client
