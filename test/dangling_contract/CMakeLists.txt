cmake_minimum_required(VERSION 3.20)
project(dangling_contract LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(prelude "
#include <coroutine>
#include <functional>
#include \"${CORO_SOURCE_DIR}/include/coro/coro.h\"
coro::task<int> make_task() { co_return 1; }
coro::shared_task<int> make_shared_task() { co_return 1; }
")
function(try_case case_name body flags out_compiled out_output)
    set(source "${CMAKE_CURRENT_BINARY_DIR}/${case_name}.cc")
    file(WRITE "${source}" "${prelude}
int main() {
${body}
  return 0;
}
")
    try_compile(compiled "${CMAKE_CURRENT_BINARY_DIR}/${case_name}${flags}"
        "${source}"
        CMAKE_FLAGS
            "-DCMAKE_CXX_STANDARD=23"
            "-DCMAKE_CXX_STANDARD_REQUIRED=ON"
            "-DINCLUDE_DIRECTORIES=${CORO_SOURCE_DIR}/include"
        COMPILE_DEFINITIONS ${flags}
        OUTPUT_VARIABLE output)
    set(${out_compiled} ${compiled} PARENT_SCOPE)
    set(${out_output} "${output}" PARENT_SCOPE)
endfunction()
function(expect_dangling case_name api body)
    try_case(${case_name}_ok "${body}" "-Wno-dangling" compiled output)
    if (NOT compiled)
        message(SEND_ERROR "${case_name}: snippet does not compile:\n${output}")
        return()
    endif ()
    try_case(${case_name} "${body}" "-Werror=dangling" compiled output)
    if (compiled)
        message(SEND_ERROR "${case_name}: ${api} lets its result outlive a temporary "
            "without a -Wdangling error. Mark it CORO_LIFETIMEBOUND, like the other "
            "borrowing operators in include/coro.")
    elseif (NOT output MATCHES "-Wdangling")
        message(SEND_ERROR "${case_name}: rejected without -Wdangling:\n${output}")
    endif ()
endfunction()
expect_dangling(task_co_await "task::operator co_await"
    "auto awaiter = make_task().operator co_await(); (void)awaiter;")
expect_dangling(task_get_handle "task::get_handle"
    "auto handle = make_task().get_handle(); (void)handle;")
expect_dangling(shared_task_co_await "shared_task::operator co_await"
    "auto awaiter = make_shared_task().operator co_await(); (void)awaiter;")
expect_dangling(shared_task_when_ready "shared_task::when_ready"
    "auto awaitable = make_shared_task().when_ready(); (void)awaitable;")
expect_dangling(async_event_co_await "async_manual_reset_event::operator co_await"
    "auto awaiter = coro::async_manual_reset_event{}.operator co_await(); (void)awaiter;")
expect_dangling(mutex_lock "mutex::lock"
    "auto awaiter = coro::mutex{}.lock(); (void)awaiter;")
expect_dangling(mutex_scoped_lock "mutex::scoped_lock"
    "auto awaiter = coro::mutex{}.scoped_lock(); (void)awaiter;")
expect_dangling(transform_co_await "transform_awaitable::operator co_await() &&"
    "auto awaiter = coro::transform(std::identity{}, make_task()).operator co_await(); (void)awaiter;")
expect_dangling(when_all_ready_co_await "when_all_ready_awaitable::operator co_await() &&"
    "auto awaiter = coro::when_all_ready(make_task()).operator co_await(); (void)awaiter;")
expect_dangling(get_awaiter_direct "utils::get_awaiter(awaiter)"
    "auto&& awaiter = coro::utils::get_awaiter(std::suspend_always{}); (void)awaiter;")
