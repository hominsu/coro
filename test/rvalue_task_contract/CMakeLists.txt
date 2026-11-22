cmake_minimum_required(VERSION 3.20)
project(rvalue_reference_task_contract LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include("${CORO_SOURCE_DIR}/cmake/stdlib_flags.cmake")
coro_apply_stdlib_try_compile_flags()

set(headers "${CORO_STDLIB_PRELUDE}
#include \"${CORO_SOURCE_DIR}/include/coro/core/task.h\"
#include \"${CORO_SOURCE_DIR}/include/coro/core/shared_task.h\"
")

function(check_named_type case_name source_body expect_ok diagnostic)
    set(source "${CMAKE_CURRENT_BINARY_DIR}/${case_name}.cc")
    file(WRITE "${source}" "${headers}
int main() {
${source_body}
}
")
    try_compile(compiled "${CMAKE_CURRENT_BINARY_DIR}/${case_name}"
        "${source}"
        CMAKE_FLAGS
            "-DCMAKE_CXX_STANDARD=23"
            "-DCMAKE_CXX_STANDARD_REQUIRED=ON"
            "-DINCLUDE_DIRECTORIES=${CORO_SOURCE_DIR}/include"
        OUTPUT_VARIABLE output)
    if (expect_ok)
        if (NOT compiled)
            message(FATAL_ERROR "${case_name}: supported type rejected:\n${output}")
        endif ()
    elseif (compiled)
        message(FATAL_ERROR "${case_name}: rvalue-reference task unexpectedly accepted")
    elseif (NOT output MATCHES "${diagnostic}")
        message(FATAL_ERROR "${case_name}: rejected without '${diagnostic}':\n${output}")
    endif ()
endfunction()

check_named_type(supported_reference_results "
    using by_value = coro::task<long>;
    using lvalue = coro::task<long&>;
    using const_lvalue = coro::task<const long&>;
    using nothrow_by_value = coro::nothrow_task<long>;
    using nothrow_lvalue = coro::nothrow_task<long&>;
    using shared_by_value = coro::shared_task<long>;
    using shared_const_lvalue = coro::shared_task<const long&>;
    using nothrow_shared_lvalue = coro::nothrow_shared_task<long&>;
    return static_cast<int>(sizeof(by_value) + sizeof(lvalue) +
                            sizeof(const_lvalue) + sizeof(nothrow_by_value) +
                            sizeof(nothrow_lvalue) + sizeof(shared_by_value) +
                            sizeof(shared_const_lvalue) +
                            sizeof(nothrow_shared_lvalue));
" ON "")

check_named_type(task_long_rvalue_reference
    "using result = coro::task<long&&>;"
    OFF "task<T&&> is not supported")
check_named_type(nothrow_task_long_rvalue_reference
    "using result = coro::nothrow_task<long&&>;"
    OFF "task<T&&> is not supported")
check_named_type(shared_task_long_rvalue_reference
    "using result = coro::shared_task<long&&>;"
    OFF "shared_task<T&&> is not supported")
check_named_type(nothrow_shared_task_long_rvalue_reference
    "using result = coro::nothrow_shared_task<long&&>;"
    OFF "shared_task<T&&> is not supported")
