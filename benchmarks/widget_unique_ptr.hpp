// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#ifndef BEMAN_DIRECT_BENCHMARKS_WIDGET_UNIQUE_PTR_HPP
#define BEMAN_DIRECT_BENCHMARKS_WIDGET_UNIQUE_PTR_HPP

#include <cstdint>
#include <memory>

namespace bench::v_unique_ptr {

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
    std::unique_ptr<impl> impl_;
};

} // namespace bench::v_unique_ptr

#endif // BEMAN_DIRECT_BENCHMARKS_WIDGET_UNIQUE_PTR_HPP
