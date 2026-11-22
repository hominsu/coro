cmake_minimum_required(VERSION 3.10)
project(when_all_input_contract LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include("${CORO_SOURCE_DIR}/cmake/stdlib_flags.cmake")
coro_apply_stdlib_try_compile_flags()

# Compile real calls: a requires-expression may not instantiate the failing body.
# Positive controls ensure missing headers/compiler failures cannot produce a
# false pass for a rejected non-copyable lvalue.
foreach (task_type task nothrow_task)
    foreach (operation when_all_ready when_all)
        foreach (argument "std::move(t)" "std::ref(t)" "ref" "cref" "t")
            string(MAKE_C_IDENTIFIER "${task_type}_${operation}_${argument}" case_name)
            set(source "${CMAKE_CURRENT_BINARY_DIR}/${case_name}.cc")
            file(WRITE "${source}" "${CORO_STDLIB_PRELUDE}
#include \"${CORO_SOURCE_DIR}/include/coro/core/when_all.h\"
#include \"${CORO_SOURCE_DIR}/include/coro/core/task.h\"
#include <functional>
coro::${task_type}<int> make_task() { co_return 42; }
int main() {
    auto t = make_task();
    const auto ref = std::ref(t);
    const auto cref = std::cref(t);
    auto all = coro::${operation}(${argument});
    (void)all;
}
")
            try_compile(compiled "${CMAKE_CURRENT_BINARY_DIR}/${case_name}"
                "${source}"
                CMAKE_FLAGS
                    "-DCMAKE_CXX_STANDARD=23"
                    "-DCMAKE_CXX_STANDARD_REQUIRED=ON"
                    "-DINCLUDE_DIRECTORIES=${CORO_SOURCE_DIR}/include"
                OUTPUT_VARIABLE diagnostics)
            if (argument STREQUAL "t")
                if (compiled)
                    message(FATAL_ERROR "${case_name}: non-copyable lvalue unexpectedly accepted")
                endif ()
            elseif (NOT compiled)
                message(FATAL_ERROR "${case_name}: supported input rejected:\n${diagnostics}")
            endif ()
        endforeach ()
    endforeach ()
endforeach ()
