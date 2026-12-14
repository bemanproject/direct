# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

find_package(nanobench REQUIRED)
find_package(beman.indirect REQUIRED)

foreach(variant direct unique_ptr indirect)
    set(target "beman.direct.benchmarks.${variant}")
    add_library("${target}" "widget_${variant}.cpp")
    list(APPEND impl_targets "${target}")
endforeach()
target_link_libraries(beman.direct.benchmarks.direct PUBLIC beman::direct)
target_link_libraries(beman.direct.benchmarks.indirect PUBLIC beman::indirect)

add_executable(beman.direct.benchmarks bench_main.cpp)
target_link_libraries(
    beman.direct.benchmarks
    PRIVATE ${impl_targets} nanobench::nanobench
)

add_test(
    NAME beman.direct.benchmarks.smoke
    COMMAND beman.direct.benchmarks --smoke
)
set_tests_properties(
    beman.direct.benchmarks.smoke
    PROPERTIES LABELS "benchmark"
)

# Keep the Python tools and the binary's --json output in step.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(
        NAME beman.direct.benchmarks.multirun.smoke
        COMMAND
            Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/multirun.py"
            $<TARGET_FILE:beman.direct.benchmarks> --smoke --runs 2
    )
    add_test(
        NAME beman.direct.benchmarks.compare-variants
        COMMAND
            Python3::Interpreter
            "${CMAKE_CURRENT_SOURCE_DIR}/test_compare_variants.py"
    )
    set_tests_properties(
        beman.direct.benchmarks.multirun.smoke
        beman.direct.benchmarks.compare-variants
        PROPERTIES LABELS "benchmark"
    )
    if(UNIX)
        add_test(
            NAME beman.direct.benchmarks.variant-runner
            COMMAND
                Python3::Interpreter
                "${CMAKE_CURRENT_SOURCE_DIR}/test_bench_variants.py"
        )
        set_tests_properties(
            beman.direct.benchmarks.variant-runner
            PROPERTIES LABELS "benchmark"
        )
    endif()
endif()
