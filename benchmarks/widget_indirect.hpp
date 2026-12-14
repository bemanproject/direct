// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef BEMAN_DIRECT_BENCHMARKS_WIDGET_INDIRECT_HPP
#define BEMAN_DIRECT_BENCHMARKS_WIDGET_INDIRECT_HPP

#include <beman/indirect/indirect.hpp>

#include <cstdint>

namespace bench::v_indirect {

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
    beman::indirect::indirect<impl> impl_;
};

} // namespace bench::v_indirect

#endif // BEMAN_DIRECT_BENCHMARKS_WIDGET_INDIRECT_HPP
