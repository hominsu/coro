cmake_minimum_required(VERSION 3.20)
project(dangling_contract LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(prelude "
#include <coroutine>
#include <functional>
#include <vector>
#include \"${CORO_SOURCE_DIR}/include/coro/coro.h\"
coro::task<int> make_task() { co_return 1; }
coro::shared_task<int> make_shared_task() { co_return 1; }
")
set(lvalue_bridge "
template <typename T>
T& lvalue_bridge(T&& value CORO_LIFETIMEBOUND) {
  return static_cast<T&>(value);
}
")
function(try_case case_name prefix body flags out_compiled out_output)
    set(source "${CMAKE_CURRENT_BINARY_DIR}/${case_name}.cc")
    file(WRITE "${source}" "${prelude}
${prefix}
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
function(check_dangling case_name api prefix body)
    try_case(${case_name}_ok "${prefix}" "${body}" "-Wno-dangling" compiled output)
    if (NOT compiled)
        message(SEND_ERROR "${case_name}: snippet does not compile:\n${output}")
        return()
    endif ()
    try_case(${case_name} "${prefix}" "${body}" "-Werror=dangling" compiled output)
    if (compiled)
        message(SEND_ERROR "${case_name}: ${api} lets its result outlive a "
            "borrowed object without a dangling diagnostic. Mark it "
            "CORO_LIFETIMEBOUND, like the other borrowing operators in include/coro.")
    elseif (NOT output MATCHES "-Wdangling|-Wreturn-stack-address")
        message(SEND_ERROR "${case_name}: rejected without -Wdangling or "
            "-Wreturn-stack-address:\n${output}")
    endif ()
endfunction()
function(expect_dangling case_name api body)
    check_dangling("${case_name}" "${api}" "" "${body}")
endfunction()
function(expect_dangling_return case_name api fn)
    check_dangling("${case_name}" "${api}" "${fn}" "")
endfunction()
function(expect_dangling_bridge case_name api body)
    check_dangling("${case_name}" "${api}" "${lvalue_bridge}" "${body}")
endfunction()
function(expect_live case_name body)
    try_case(${case_name} "" "${body}" "-Werror=dangling" compiled output)
    if (NOT compiled)
        message(SEND_ERROR "${case_name}: lvalue that outlives its awaiter was "
            "rejected:\n${output}")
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
expect_dangling_return(when_all_tuple_lvalue_return
    "when_all_ready_awaitable<tuple>::operator co_await() &"
    "auto bad() {
  auto w = coro::when_all_ready(make_task());
  return w.operator co_await();
}")
expect_dangling_return(when_all_range_lvalue_return
    "when_all_ready_awaitable<Container>::operator co_await() &"
    "auto bad() {
  std::vector<coro::task<int>> tasks;
  tasks.emplace_back(make_task());
  auto w = coro::when_all_ready(std::move(tasks));
  return w.operator co_await();
}")
expect_dangling_return(transform_lvalue_return
    "transform_awaitable::operator co_await() &"
    "auto bad() {
  auto w = coro::transform(std::identity{}, make_task());
  return w.operator co_await();
}")
expect_dangling_bridge(when_all_tuple_lvalue_bridge
    "when_all_ready_awaitable<tuple>::operator co_await() &"
    "auto awaiter = lvalue_bridge(coro::when_all_ready(make_task())).operator co_await();
  (void)awaiter;")
expect_dangling_bridge(when_all_range_lvalue_bridge
    "when_all_ready_awaitable<Container>::operator co_await() &"
    "std::vector<coro::task<int>> tasks;
  tasks.emplace_back(make_task());
  auto awaiter = lvalue_bridge(coro::when_all_ready(std::move(tasks))).operator co_await();
  (void)awaiter;")
expect_dangling_bridge(transform_lvalue_bridge
    "transform_awaitable::operator co_await() &"
    "auto awaiter = lvalue_bridge(coro::transform(std::identity{}, make_task())).operator co_await();
  (void)awaiter;")
expect_live(when_all_tuple_lvalue_live
    "auto w = coro::when_all_ready(make_task());
  auto awaiter = w.operator co_await();
  (void)awaiter;")
expect_live(when_all_range_lvalue_live
    "std::vector<coro::task<int>> tasks;
  tasks.emplace_back(make_task());
  auto w = coro::when_all_ready(std::move(tasks));
  auto awaiter = w.operator co_await();
  (void)awaiter;")
expect_live(transform_lvalue_live
    "auto w = coro::transform(std::identity{}, make_task());
  auto awaiter = w.operator co_await();
  (void)awaiter;")
set(slot_header "
#include \"coro/utils/slot.h\"
")
set(capture_probe_source "${CMAKE_CURRENT_BINARY_DIR}/lifetime_capture_probe.cc")
file(WRITE "${capture_probe_source}" "
#if defined(__has_cpp_attribute) && (__has_cpp_attribute(clang::lifetime_capture_by) || __has_cpp_attribute(clang::lifetime_capture_by_this))
int main() { return 0; }
#else
#error no lifetime capture attribute
#endif
")
try_compile(coro_has_lifetime_capture
    "${CMAKE_CURRENT_BINARY_DIR}/lifetime_capture_probe"
    "${capture_probe_source}"
    CMAKE_FLAGS
        "-DCMAKE_CXX_STANDARD=23"
        "-DCMAKE_CXX_STANDARD_REQUIRED=ON")
if (coro_has_lifetime_capture)
    check_dangling(slot_reference_construct "slot<R>::construct" "${slot_header}"
        "coro::utils::slot<const int&> slot;
  slot.construct(1);")
endif ()
try_case(slot_reference_lvalue_live "${slot_header}"
    "int local = 1;
  coro::utils::slot<const int&> slot;
  auto& bound = slot.construct(local);
  (void)bound;"
    "-Werror=dangling" slot_live_compiled slot_live_output)
if (NOT slot_live_compiled)
    message(SEND_ERROR "slot_reference_lvalue_live: lvalue stored in a slot was "
        "rejected:\n${slot_live_output}")
endif ()
