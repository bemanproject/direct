// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef BEMAN_DIRECT_BENCHMARKS_WIDGET_DIRECT_HPP
#define BEMAN_DIRECT_BENCHMARKS_WIDGET_DIRECT_HPP

#include <beman/direct/direct.hpp>

#include <cstdint>

namespace bench::v_direct {

// Define the special members where impl is complete.
struct impl;

class widget {
  public:
    widget();
    explicit widget(std::uint64_t seed);
    widget(const widget&);
    widget(widget&&) noexcept;
    widget& operator=(const widget&);
    widget& operator=(widget&&) noexcept;
    ~widget();

    int           sum() const noexcept;
    std::uint32_t next_index() const noexcept;

  private:
    // 56 and 8 are sizeof/alignof the payload. A pimpl header cannot ask
    // the compiler for them -- that is the whole problem direct's Size and
    // Align parameters exist to solve -- so they are written out here and
    // checked against the real type in widget_direct.cpp.
    beman::direct::direct<impl, 56, 8> impl_;
};

} // namespace bench::v_direct

#endif // BEMAN_DIRECT_BENCHMARKS_WIDGET_DIRECT_HPP
