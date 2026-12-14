// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "widget_indirect.hpp"

#include "payload.hpp"

#include <utility>

namespace bench::v_indirect {

struct impl : payload {
    using payload::payload;
};

widget::widget() : impl_(std::in_place) {}
widget::widget(std::uint64_t seed) : impl_(std::in_place, seed) {}
widget::widget(const widget&)                = default;
widget::widget(widget&&) noexcept            = default;
widget& widget::operator=(const widget&)     = default;
widget& widget::operator=(widget&&) noexcept = default;
widget::~widget()                            = default;

int widget::sum() const noexcept { return impl_->sum(); }

std::uint32_t widget::next_index() const noexcept { return impl_->next; }

} // namespace bench::v_indirect
