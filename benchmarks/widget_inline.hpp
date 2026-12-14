// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef BEMAN_DIRECT_BENCHMARKS_WIDGET_INLINE_HPP
#define BEMAN_DIRECT_BENCHMARKS_WIDGET_INLINE_HPP

#include "payload.hpp"

#include <cstdint>

namespace bench::v_inline {

class widget {
  public:
    widget() noexcept = default;
    explicit widget(std::uint64_t seed) noexcept : p_(seed) {}

    int sum() const noexcept { return p_.sum(); }

    std::uint32_t next_index() const noexcept { return p_.next; }

  private:
    payload p_;
};

} // namespace bench::v_inline

#endif // BEMAN_DIRECT_BENCHMARKS_WIDGET_INLINE_HPP
