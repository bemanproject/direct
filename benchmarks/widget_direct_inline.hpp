// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef BEMAN_DIRECT_BENCHMARKS_WIDGET_DIRECT_INLINE_HPP
#define BEMAN_DIRECT_BENCHMARKS_WIDGET_DIRECT_INLINE_HPP

#include "payload.hpp"

#include <beman/direct/direct.hpp>

#include <cstdint>
#include <utility>

namespace bench::v_direct_inline {

class widget {
  public:
    widget() noexcept : impl_(std::in_place) {}
    explicit widget(std::uint64_t seed) noexcept : impl_(std::in_place, seed) {}

    int sum() const noexcept { return impl_->sum(); }

    std::uint32_t next_index() const noexcept { return impl_->next; }

  private:
    beman::direct::direct<payload, 56, 8> impl_;
};

} // namespace bench::v_direct_inline

#endif // BEMAN_DIRECT_BENCHMARKS_WIDGET_DIRECT_INLINE_HPP
