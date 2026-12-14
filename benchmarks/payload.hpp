// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef BEMAN_DIRECT_BENCHMARKS_PAYLOAD_HPP
#define BEMAN_DIRECT_BENCHMARKS_PAYLOAD_HPP

#include <array>
#include <cstdint>

namespace bench {

// Use the same allocation-free payload for each holder.
struct payload {
    std::array<char, 32> name;
    int                  a;
    int                  b;
    int                  c;
    std::uint32_t        next;
    double               d;

    payload() noexcept : name{}, a(0), b(0), c(0), next(0), d(0.0) {}

    explicit payload(std::uint64_t seed) noexcept
        : name{},
          a(static_cast<int>(seed & 0xffU)),
          b(static_cast<int>((seed >> 8) & 0xffU)),
          c(static_cast<int>((seed >> 16) & 0xffU)),
          next(static_cast<std::uint32_t>(seed >> 32U)),
          d(static_cast<double>(seed & 0xfffffU)) {
        name[0] = static_cast<char>('a' + (seed % 26U));
    }

    int sum() const noexcept { return a + b + c + static_cast<int>(d) + name[0]; }
};

// The opaque variants hardcode 56 and 8 in their headers -- as a real
// pimpl must, since the header cannot see this definition. These pin the
// numbers those headers are written against.
static_assert(sizeof(payload) == 56, "payload's size is baked into the opaque widget headers");
static_assert(alignof(payload) == 8, "payload's alignment is baked into the opaque widget headers");

} // namespace bench

#endif // BEMAN_DIRECT_BENCHMARKS_PAYLOAD_HPP
