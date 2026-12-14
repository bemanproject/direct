<!--
SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
-->

# Pimpl benchmarks

The suite compares five widget implementations with the same value operations
and a 56-byte payload that owns no dynamic memory. Holder allocations are
separate from allocations made by the containers. Widget sizes in the table
are typical on 64-bit targets. The executable prints the actual sizes.

| Row | Holder | Implementation visible to benchmark | Holder allocation on construction | Widget size |
| --- | --- | --- | ---: | ---: |
| `inline_impl` | Plain member | Yes | 0 | 56 B |
| `direct_inline` | `direct<payload, 56, 8>` | Yes | 0 | 56 B |
| `direct` | `direct<impl, 56, 8>` | No | 0 | 56 B |
| `unique_ptr` | `std::unique_ptr<impl>` with deep copy | No | 1 | 8 B |
| `indirect` | `beman::indirect<impl>` | No | 1 | 8 B |

Compare `inline_impl` with `direct_inline` to estimate wrapper overhead when
the compiler sees the payload. Compare `direct_inline` with `direct` to see
the combined effect of an opaque widget and its out-of-line operations.
Compare the three opaque rows to assess the choice of holder.

## Workloads

| Group | Timed work | Unit |
| --- | --- | --- |
| `access_const` | Read a scalar sum from one live widget | op |
| `construct + destroy` | Construct and destroy one widget | op |
| `copy` | Copy-construct from a live widget and destroy the copy | op |
| `move round trip` | Move-construct, move-assign back, and destroy the temporary | op |
| `vector_fill` | Reserve, fill, and destroy a 1,000-widget vector | element |
| `traverse seq` | Sum a prebuilt vector in memory order | element |
| `traverse shuffled` | Sum elements in a fixed shuffled order | element |
| `chase` | Read the next index from each widget in a single random cycle | hop |
| `map lookup (frozen)` | Look up a key in a prebuilt `unordered_map` and read its value | lookup |
| `vector grow (mutating)` | Fill a vector without reserving, then destroy it | element |
| `sort (mutating)` | Sort a prebuilt vector using a hash of the payload sum with a new salt each operation | element |

Traversal and chase run at 1K, 100K, 1M and 10M widgets. The map, grow and
sort groups stop at 1M. The shuffled traversal and map lookup process up to
65,536 indices per operation and resume from there on the next operation.
Each chase hop depends on a load from the previous widget. The same group
and size use the same input whether run alone or as part of the suite.

## Run the suite

On Unix, use a release preset to build and compare three regimes.

```bash
benchmarks/bench_variants.sh appleclang-release
```

| Regime | `BUILD_SHARED_LIBS` | `CMAKE_INTERPROCEDURAL_OPTIMIZATION` |
| --- | --- | --- |
| `static` | `OFF` | `OFF` |
| `static-ipo` | `OFF` | `ON` |
| `shared` | `ON` | `OFF` |

The script keeps each build and its `results.json` under
`build/<preset>-bench/<regime>/`. IPO requires toolchain support. The
shared regime uses Unix symbol visibility.

These commands build and measure one configuration.

```bash
cmake --preset appleclang-release -B build/bench \
  -DBEMAN_DIRECT_BUILD_BENCHMARKS=ON \
  -DBUILD_SHARED_LIBS=OFF \
  -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF
cmake --build build/bench --target beman.direct.benchmarks
benchmarks/multirun.py build/bench/benchmarks/beman.direct.benchmarks
```

Use `--filter TEXT` to select group titles (for example, `--filter 'chase n=100K'`).
Most groups default to 21 epochs per process. Sequential traversal, vector
growth and sort at 1M elements or more default to five epochs. Override
these defaults with `--epochs N`. Use `--runs N` to change the number of
processes and `--raw-dir DIR` to keep their JSON. The variant script gives
each regime a subdirectory under the raw directory.

For a quick execution check, use
`benchmarks/bench_variants.sh appleclang-release --smoke --runs 2` or run
`ctest --test-dir build/bench -L benchmark --output-on-failure` after
building one configuration. Smoke uses 16-element containers and one timed
iteration per row. The 10M-element workloads can exceed 1 GiB of memory.

## Interpret the results

`multirun.py` starts 11 fresh processes by default and reports the minimum,
median and maximum of their per-row medians. The minimum shows the fastest
observed run. Use the median and range to see how representative it is.
Keep the same run count when comparing minima. Code placement, allocator
state and machine load can affect an entire process, even when nanobench
reports low variation within that process.

Within a regime, `inline_impl` is the 100% throughput reference. Across
regimes, the comparison table divides the static time by the other
regime's time for the same row. A value above 1× means higher throughput.

The benchmark translation unit asserts that the three opaque implementation
types are incomplete there. When evaluating IPO, verify the compiler and
linker flags and inspect whether the static build calls the out-of-line
accessor. Timing differences can also come from code layout and allocator
state.

The allocating holders use the default allocator. Sequential setup can
favor locality for their pointees. Inline storage also makes the outer
widget larger, which changes memory traffic and how much data moves during
vector growth or sorting. These workloads use one exact-fit reservation
and one allocation-free payload. Results apply to that setup. Map churn
is deferred because its timing depended on which holder ran first.
