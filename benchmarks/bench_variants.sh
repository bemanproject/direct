#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

set -euo pipefail

if [[ $# -lt 1 ]]; then
    echo "usage: $0 PRESET [multirun.py options...]" >&2
    exit 2
fi

preset=$1
shift

script_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
source_dir=$(cd -- "${script_dir}/.." && pwd)
build_root="${source_dir}/build/${preset}-bench"
raw_dir=""
multirun_args=()

while [[ $# -gt 0 ]]; do
    case $1 in
        --raw-dir)
            if [[ $# -lt 2 ]]; then
                echo "bench_variants.sh: --raw-dir requires a directory" >&2
                exit 2
            fi
            raw_dir=$2
            shift 2
            ;;
        --raw-dir=*)
            raw_dir=${1#*=}
            shift
            ;;
        --json | --json=*)
            echo "bench_variants.sh: --json is managed by bench_variants.sh" >&2
            exit 2
            ;;
        *)
            multirun_args+=("$1")
            shift
            ;;
    esac
done

run_variant() {
    local name=$1
    local shared=$2
    local ipo=$3
    local build_dir="${build_root}/${name}"
    shift 3

    cmake -S "${source_dir}" --preset "${preset}" -B "${build_dir}" \
        -DBEMAN_DIRECT_BUILD_BENCHMARKS=ON \
        -DBEMAN_DIRECT_BUILD_TESTS=OFF \
        -DBEMAN_DIRECT_BUILD_EXAMPLES=OFF \
        -DBUILD_SHARED_LIBS="${shared}" \
        -DCMAKE_INTERPROCEDURAL_OPTIMIZATION="${ipo}"
    cmake --build "${build_dir}" --target beman.direct.benchmarks
    local output_args=(--json "${build_dir}/results.json")
    if [[ -n ${raw_dir} ]]; then
        output_args+=(--raw-dir "${raw_dir}/${name}")
    fi
    python3 "${script_dir}/multirun.py" \
        "${build_dir}/benchmarks/beman.direct.benchmarks" \
        "$@" "${output_args[@]}"
}

# Variants are separate configure/builds so CMake remains passive: these are
# conventional user inputs, not target properties hidden inside the project.
# The conditional expansion keeps an empty array valid with `set -u` in the
# Bash 3.2 shipped by macOS.
run_variant static OFF OFF ${multirun_args[@]+"${multirun_args[@]}"}
run_variant static-ipo OFF ON ${multirun_args[@]+"${multirun_args[@]}"}
run_variant shared ON OFF ${multirun_args[@]+"${multirun_args[@]}"}

python3 "${script_dir}/compare_variants.py" \
    "static=${build_root}/static/results.json" \
    "static-ipo=${build_root}/static-ipo/results.json" \
    "shared=${build_root}/shared/results.json"
