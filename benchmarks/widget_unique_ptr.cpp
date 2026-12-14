// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "widget_unique_ptr.hpp"

#include "payload.hpp"

#include <utility>

namespace bench::v_unique_ptr {

struct impl : payload {
    using payload::payload;
};

widget::widget() : impl_(std::make_unique<impl>()) {}
widget::widget(std::uint64_t seed) : impl_(std::make_unique<impl>(seed)) {}

// unique_ptr is not copyable, so the deep copy is hand-written. This is
// precisely the boilerplate direct and indirect exist to remove.
widget::widget(const widget& other) : impl_(std::make_unique<impl>(*other.impl_)) {}

widget::widget(widget&&) noexcept = default;

// Assigns through the existing allocation rather than reallocating, which
// is what direct's copy-assign does (`*ptr() = *other.ptr()`). Allocating
// here instead would make the comparison measure a choice, not the holder.
widget& widget::operator=(const widget& other) {
    if (this != &other) {
        *impl_ = *other.impl_;
    }
    return *this;
}

widget& widget::operator=(widget&&) noexcept = default;
widget::~widget()                            = default;

int widget::sum() const noexcept { return impl_->sum(); }

std::uint32_t widget::next_index() const noexcept { return impl_->next; }

} // namespace bench::v_unique_ptr
