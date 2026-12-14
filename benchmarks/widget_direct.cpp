// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "widget_direct.hpp"

#include "payload.hpp"

namespace bench::v_direct {

// Each opaque variant gets its own impl type rather than sharing
// bench::payload directly. If they shared it, including any transparent
// variant's header would make it complete everywhere and silently destroy
// the opacity assertions in bench_main.cpp. Deriving keeps the measured
// payload identical.
struct impl : payload {
    using payload::payload;
};

static_assert(sizeof(impl) == sizeof(payload), "impl must not grow beyond the payload it wraps");
static_assert(sizeof(impl) == 56, "widget_direct.hpp reserves 56 bytes");
static_assert(alignof(impl) == 8, "widget_direct.hpp reserves alignment 8");

widget::widget() : impl_(std::in_place) {}
widget::widget(std::uint64_t seed) : impl_(std::in_place, seed) {}
widget::widget(const widget&)                = default;
widget::widget(widget&&) noexcept            = default;
widget& widget::operator=(const widget&)     = default;
widget& widget::operator=(widget&&) noexcept = default;
widget::~widget()                            = default;

int widget::sum() const noexcept { return impl_->sum(); }

std::uint32_t widget::next_index() const noexcept { return impl_->next; }

} // namespace bench::v_direct
