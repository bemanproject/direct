// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "widget_direct.hpp"
#include "widget_direct_inline.hpp"
#include "widget_indirect.hpp"
#include "widget_inline.hpp"
#include "widget_unique_ptr.hpp"

#include <nanobench.h>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <numeric>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

#include <beman/direct/detail/config.hpp> // for BEMAN_DIRECT_IS_COMPLETE

// Keep opaque implementations incomplete in the measurement translation unit.
static_assert(!BEMAN_DIRECT_IS_COMPLETE(bench::v_direct::impl),
              "benchmark loop must not see v_direct::impl's definition");
static_assert(!BEMAN_DIRECT_IS_COMPLETE(bench::v_unique_ptr::impl),
              "benchmark loop must not see v_unique_ptr::impl's definition");
static_assert(!BEMAN_DIRECT_IS_COMPLETE(bench::v_indirect::impl),
              "benchmark loop must not see v_indirect::impl's definition");

namespace {

template <class W>
void bench_access(ankerl::nanobench::Bench& b, const char* name, std::uint64_t seed) {
    W w(seed);
    b.run(name, [&] {
        // Expose the address before reading so an inline sum stays in the loop.
        auto* address = &w;
        ankerl::nanobench::doNotOptimizeAway(address);
        ankerl::nanobench::doNotOptimizeAway(std::as_const(*address).sum());
    });
}

template <class W>
void bench_construct(ankerl::nanobench::Bench& b, const char* name, std::uint64_t seed) {
    b.run(name, [&] {
        ankerl::nanobench::doNotOptimizeAway(seed);
        W w(seed);
        ankerl::nanobench::doNotOptimizeAway(&w);
    });
}

template <class W>
void bench_copy(ankerl::nanobench::Bench& b, const char* name, std::uint64_t seed) {
    const W src(seed);
    b.run(name, [&] {
        W copy(src);
        ankerl::nanobench::doNotOptimizeAway(&copy);
    });
}

// Move back to restore the source for the next iteration.
template <class W>
void bench_move(ankerl::nanobench::Bench& b, const char* name, std::uint64_t seed) {
    W src(seed);
    b.run(name, [&] {
        W moved(std::move(src));
        ankerl::nanobench::doNotOptimizeAway(&moved);
        src = std::move(moved);
    });
}

template <class W>
std::vector<W> make_widgets(std::uint64_t seed, std::size_t n) {
    std::vector<W> v;
    v.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        v.emplace_back(seed + i);
    }
    return v;
}

std::vector<std::uint32_t> shuffled_indices(std::size_t n, std::uint64_t seed) {
    ankerl::nanobench::Rng     rng(seed);
    std::vector<std::uint32_t> order(n);
    std::iota(order.begin(), order.end(), 0U);
    rng.shuffle(order);
    return order;
}

// Sattolo's algorithm produces one cycle through all n indices.
std::vector<std::uint32_t> single_cycle(std::size_t n, std::uint64_t seed) {
    ankerl::nanobench::Rng     rng(seed);
    std::vector<std::uint32_t> next(n);
    std::iota(next.begin(), next.end(), 0U);
    for (std::size_t i = n - 1; i > 0; --i) {
        std::swap(next[i], next[rng.bounded(static_cast<std::uint32_t>(i))]);
    }
    return next;
}

template <class W>
void bench_vector_fill(ankerl::nanobench::Bench& b, const char* name, std::uint64_t seed, std::size_t n) {
    b.batch(n).unit("elem").run(name, [&] {
        auto v = make_widgets<W>(seed, n);
        ankerl::nanobench::doNotOptimizeAway(v.data());
    });
}

template <class W>
void bench_traverse_seq(ankerl::nanobench::Bench& b, const char* name, std::uint64_t seed, std::size_t n) {
    const auto v = make_widgets<W>(seed, n);
    b.batch(n).unit("elem").run(name, [&] {
        std::uint64_t acc = 0;
        ankerl::nanobench::doNotOptimizeAway(v.data());
        for (const auto& w : v) {
            acc += static_cast<std::uint64_t>(w.sum());
        }
        ankerl::nanobench::doNotOptimizeAway(acc);
    });
}

// Limit each operation while continuing through the full access order.
constexpr std::size_t kWindow = 65'536;

// Calls f(i) for the next min(n, kWindow) indices of order, wrapping.
template <class F>
void for_window(const std::vector<std::uint32_t>& order, std::size_t& pos, F&& f) {
    const std::size_t count = std::min(order.size(), kWindow);
    for (std::size_t k = 0; k < count; ++k) {
        f(order[pos]);
        pos = pos + 1 == order.size() ? 0 : pos + 1;
    }
}

template <class W>
void bench_traverse_shuffled(ankerl::nanobench::Bench&         b,
                             const char*                       name,
                             std::uint64_t                     seed,
                             const std::vector<std::uint32_t>& order) {
    const auto  v   = make_widgets<W>(seed, order.size());
    std::size_t pos = 0;
    b.batch(std::min(order.size(), kWindow)).unit("elem").run(name, [&] {
        std::uint64_t acc = 0;
        for_window(order, pos, [&](std::uint32_t i) { acc += static_cast<std::uint64_t>(v[i].sum()); });
        ankerl::nanobench::doNotOptimizeAway(acc);
    });
}

template <class W>
void bench_chase(ankerl::nanobench::Bench&         b,
                 const char*                       name,
                 std::uint64_t                     seed,
                 const std::vector<std::uint32_t>& next) {
    std::vector<W> v;
    v.reserve(next.size());
    for (std::size_t i = 0; i < next.size(); ++i) {
        // The payload stores the high 32 bits as its next index.
        v.emplace_back((std::uint64_t{next[i]} << 32U) | static_cast<std::uint32_t>(seed + i));
    }

    constexpr std::size_t hops  = 1024;
    std::uint32_t         start = 0;
    b.batch(hops).unit("hop").run(name, [&] {
        std::uint32_t index = start;
        for (std::size_t i = 0; i < hops; ++i) {
            index = v[index].next_index();
        }
        start = index;
    });
    ankerl::nanobench::doNotOptimizeAway(start);
}

template <class W>
void bench_vector_grow(ankerl::nanobench::Bench& b, const char* name, std::uint64_t seed, std::size_t n) {
    b.batch(n).unit("elem").run(name, [&] {
        std::vector<W> v;
        for (std::size_t i = 0; i < n; ++i) {
            v.emplace_back(seed + i);
        }
        ankerl::nanobench::doNotOptimizeAway(v.data());
    });
}

// A cheap, well-mixed hash (the murmur3 finalizer).
std::uint32_t mix(std::uint32_t x) {
    x ^= x >> 16U;
    x *= 0x85ebca6bU;
    x ^= x >> 13U;
    x *= 0xc2b2ae35U;
    x ^= x >> 16U;
    return x;
}

// Change the key order each operation so the sort exercises moves and comparisons.
template <class W>
void bench_sort(ankerl::nanobench::Bench& b, const char* name, std::uint64_t seed, std::size_t n) {
    auto          v    = make_widgets<W>(seed, n);
    std::uint32_t salt = 0;
    b.batch(n).unit("elem").run(name, [&] {
        ++salt;
        std::sort(v.begin(), v.end(), [salt](const W& x, const W& y) {
            return mix(static_cast<std::uint32_t>(x.sum()) ^ salt) < mix(static_cast<std::uint32_t>(y.sum()) ^ salt);
        });
        ankerl::nanobench::doNotOptimizeAway(v.data());
    });
}

// Frozen map: look up keys in random order and read the value.
// The map's own node is already one indirection; the pointer variants add
// a second. Per lookup.
template <class W>
void bench_map_lookup(ankerl::nanobench::Bench&         b,
                      const char*                       name,
                      std::uint64_t                     seed,
                      const std::vector<std::uint32_t>& order) {
    std::unordered_map<std::uint32_t, W> m;
    m.reserve(order.size());
    for (std::uint32_t k = 0; k < order.size(); ++k) {
        m.try_emplace(k, seed + k);
    }
    std::size_t pos = 0;
    b.batch(std::min(order.size(), kWindow)).unit("lookup").run(name, [&] {
        std::uint64_t acc = 0;
        for_window(order, pos, [&](std::uint32_t k) { acc += static_cast<std::uint64_t>(m.find(k)->second.sum()); });
        ankerl::nanobench::doNotOptimizeAway(acc);
    });
}

// Calls f.template operator()<W>(name) once per variant, in table order.
// inline_impl comes first because it is every table's 100% reference.
template <class F>
void for_each_variant(F&& f) {
    f.template operator()<bench::v_inline::widget>("inline_impl");
    f.template operator()<bench::v_direct_inline::widget>("direct_inline");
    f.template operator()<bench::v_direct::widget>("direct");
    f.template operator()<bench::v_unique_ptr::widget>("unique_ptr");
    f.template operator()<bench::v_indirect::widget>("indirect");
}

std::string size_label(std::size_t n) {
    if (n >= 1'000'000 && n % 1'000'000 == 0) {
        return std::to_string(n / 1'000'000) + "M";
    }
    if (n >= 1'000 && n % 1'000 == 0) {
        return std::to_string(n / 1'000) + "K";
    }
    return std::to_string(n);
}

struct options {
    bool        smoke  = false;
    std::size_t epochs = 0; // 0: kDefaultEpochs
    const char* json   = nullptr;
    const char* filter = nullptr; // run only groups whose title contains this
};

constexpr std::size_t kDefaultEpochs = 21;
constexpr std::size_t kLongOpEpochs  = 5;

ankerl::nanobench::Bench
make_bench(const std::string& title, const options& opts, std::size_t default_epochs = kDefaultEpochs) {
    ankerl::nanobench::Bench b;
    b.title(title).relative(true);
    if (opts.smoke) {
        b.epochs(1).epochIterations(1);
    } else if (opts.epochs != 0) {
        b.epochs(opts.epochs);
    } else {
        b.epochs(default_epochs);
    }
    return b;
}

// Nanobench renders elapsed seconds per operation before batch normalization.
constexpr const char* kJsonTemplate = R"({"results": [
{{#result}}  {"title": "{{title}}", "name": "{{name}}", "unit": "{{unit}}", "batch": {{batch}}, "epochs": {{epochs}}, "median_s": {{median(elapsed)}}, "err": {{medianAbsolutePercentError(elapsed)}}}{{^-last}},{{/-last}}
{{/result}}]}
)";

int usage(const char* argv0) {
    std::fprintf(stderr, "usage: %s [--smoke] [--epochs N] [--json FILE] [--filter TEXT]\n", argv0);
    return 2;
}

constexpr std::size_t kVectorElements = 1000;

constexpr std::size_t kScaleSizes[]     = {1'000, 100'000, 1'000'000, 10'000'000};
constexpr std::size_t kContainerSizes[] = {1'000, 100'000, 1'000'000};

} // namespace

int main(int argc, char** argv) {
    options opts;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--smoke") == 0) {
            opts.smoke = true;
        } else if (std::strcmp(argv[i], "--epochs") == 0 && i + 1 < argc) {
            const std::string_view value(argv[++i]);
            const auto             end    = value.data() + value.size();
            const auto             parsed = std::from_chars(value.data(), end, opts.epochs);
            if (parsed.ec != std::errc{} || parsed.ptr != end || opts.epochs == 0) {
                return usage(argv[0]);
            }
        } else if (std::strcmp(argv[i], "--json") == 0 && i + 1 < argc) {
            opts.json = argv[++i];
        } else if (std::strcmp(argv[i], "--filter") == 0 && i + 1 < argc) {
            opts.filter = argv[++i];
        } else {
            return usage(argv[0]);
        }
    }

    std::vector<ankerl::nanobench::Result> results;
    const auto                             keep = [&](const ankerl::nanobench::Bench& b) {
        results.insert(results.end(), b.results().begin(), b.results().end());
    };

    constexpr std::uint64_t seed = 0x1234567890abcdefULL;

    std::printf("sizeof(widget): inline_impl=%zu direct_inline=%zu direct=%zu unique_ptr=%zu indirect=%zu\n",
                sizeof(bench::v_inline::widget),
                sizeof(bench::v_direct_inline::widget),
                sizeof(bench::v_direct::widget),
                sizeof(bench::v_unique_ptr::widget),
                sizeof(bench::v_indirect::widget));

    // One table per title. body(b) adds the rows; --filter skips whole
    // groups, including their setup.
    const auto group = [&](const std::string& title, auto&& body, std::size_t default_epochs = kDefaultEpochs) {
        if (opts.filter != nullptr && title.find(opts.filter) == std::string::npos) {
            return;
        }
        auto b = make_bench(title, opts, default_epochs);
        body(b);
        keep(b);
    };

    group("access_const",
          [&](auto& b) { for_each_variant([&]<class W>(const char* name) { bench_access<W>(b, name, seed); }); });

    const std::size_t n = opts.smoke ? 16 : kVectorElements;

    group("construct + destroy",
          [&](auto& b) { for_each_variant([&]<class W>(const char* name) { bench_construct<W>(b, name, seed); }); });
    group("copy",
          [&](auto& b) { for_each_variant([&]<class W>(const char* name) { bench_copy<W>(b, name, seed); }); });
    group("move round trip",
          [&](auto& b) { for_each_variant([&]<class W>(const char* name) { bench_move<W>(b, name, seed); }); });
    group("vector_fill", [&](auto& b) {
        for_each_variant([&]<class W>(const char* name) { bench_vector_fill<W>(b, name, seed, n); });
    });

    // Smoke runs every group once at a size that exercises the code, not the
    // cache hierarchy.
    const std::vector<std::size_t> scale_sizes =
        opts.smoke ? std::vector<std::size_t>{16}
                   : std::vector<std::size_t>(std::begin(kScaleSizes), std::end(kScaleSizes));
    const std::vector<std::size_t> container_sizes =
        opts.smoke ? std::vector<std::size_t>{16}
                   : std::vector<std::size_t>(std::begin(kContainerSizes), std::end(kContainerSizes));

    for (const std::size_t size : scale_sizes) {
        const std::string sz      = " n=" + size_label(size);
        const std::size_t long_op = size >= 1'000'000 ? kLongOpEpochs : kDefaultEpochs;
        group(
            "traverse seq" + sz,
            [&](auto& b) {
                for_each_variant([&]<class W>(const char* name) { bench_traverse_seq<W>(b, name, seed, size); });
            },
            long_op);
        group("traverse shuffled" + sz, [&](auto& b) {
            const auto order = shuffled_indices(size, seed);
            for_each_variant([&]<class W>(const char* name) { bench_traverse_shuffled<W>(b, name, seed, order); });
        });
        group("chase" + sz, [&](auto& b) {
            const auto next = single_cycle(size, seed);
            for_each_variant([&]<class W>(const char* name) { bench_chase<W>(b, name, seed, next); });
        });
    }

    for (const std::size_t size : container_sizes) {
        const std::string sz      = " n=" + size_label(size);
        const std::size_t long_op = size >= 1'000'000 ? kLongOpEpochs : kDefaultEpochs;
        group("map lookup (frozen)" + sz, [&](auto& b) {
            const auto order = shuffled_indices(size, seed);
            for_each_variant([&]<class W>(const char* name) { bench_map_lookup<W>(b, name, seed, order); });
        });
        group(
            "vector grow (mutating)" + sz,
            [&](auto& b) {
                for_each_variant([&]<class W>(const char* name) { bench_vector_grow<W>(b, name, seed, size); });
            },
            long_op);
        group(
            "sort (mutating)" + sz,
            [&](auto& b) { for_each_variant([&]<class W>(const char* name) { bench_sort<W>(b, name, seed, size); }); },
            long_op);
    }

    if (results.empty()) {
        std::fprintf(stderr, "no benchmark groups match --filter '%s'\n", opts.filter ? opts.filter : "");
        return 2;
    }

    if (opts.json != nullptr) {
        std::ofstream out(opts.json);
        ankerl::nanobench::render(kJsonTemplate, results, out);
        if (!out) {
            std::fprintf(stderr, "failed to write %s\n", opts.json);
            return 1;
        }
    }
}
