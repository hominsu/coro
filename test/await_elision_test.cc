#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <new>
#include <tuple>
#include <utility>

#include "coro/core/sync_wait.h"
#include "coro/core/task.h"
#include "coro/coro.h"
#include "coro/core/when_all.h"

namespace {

coro::task<int> leaf() { co_return 42; }

coro::task<std::tuple<coro::when_all_task<int&&>>> outer() {
  co_return co_await coro::when_all_ready(leaf());
}

coro::task<std::tuple<coro::when_all_task<int&&>>> make_task_outer() {
  co_return co_await coro::make_task(coro::when_all_ready(leaf()));
}

struct make_task_failure {};

coro::task<int> throwing_leaf() {
  throw make_task_failure{};
  co_return 0;
}

coro::task<int> throwing_parent() {
  co_return co_await coro::make_task(throwing_leaf());
}

struct cleanup_flag {
  bool& flag;
  ~cleanup_flag() { flag = true; }
};

coro::task<> suspending_leaf(coro::async_manual_reset_event& event,
                             bool& cleaned) {
  auto owned = std::make_unique<int>(1);
  cleanup_flag guard{cleaned};
  co_await event;
  (void)owned;
}

coro::task<> suspending_parent(coro::async_manual_reset_event& event,
                               bool& cleaned) {
  co_await coro::make_task(suspending_leaf(event, cleaned));
}

}  // namespace

#if defined(__clang__) && __clang_major__ >= 20 && defined(__OPTIMIZE__) && \
    !__has_feature(address_sanitizer)

namespace {

std::uint64_t g_allocs = 0;
bool g_count = false;

void note() {
  if (g_count) {
    ++g_allocs;
  }
}

}  // namespace

void* operator new(std::size_t n) {
  note();
  return std::malloc(n);
}

void* operator new(std::size_t n, std::align_val_t al) {
  note();
  auto align = static_cast<std::size_t>(al);
  if (align < sizeof(void*)) {
    align = sizeof(void*);
  }
  auto padded = (n + align - 1) / align * align;
  return std::aligned_alloc(align, padded == 0 ? align : padded);
}

void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete(void* p, std::align_val_t) noexcept { std::free(p); }
void operator delete(void* p, std::size_t, std::align_val_t) noexcept {
  std::free(p);
}

namespace {

coro::task<int> counted_leaf(int x) { co_return x; }

coro::nothrow_task<int> counted_nothrow_leaf(int x) { co_return x; }

coro::task<int> direct_awaits() {
  int sum = 0;
  for (int i = 0; i < 8; ++i) {
    sum += co_await counted_leaf(1);
  }
  co_return sum;
}

coro::task<int> stored_awaits() {
  int sum = 0;
  for (int i = 0; i < 8; ++i) {
    auto task = counted_leaf(1);
    sum += co_await std::move(task);
  }
  co_return sum;
}

constexpr auto identity = [](int x) { return x; };

coro::task<int> transform_awaits() {
  int sum = 0;
  for (int i = 0; i < 8; ++i) {
    sum += co_await coro::transform(identity, counted_leaf(1));
  }
  co_return sum;
}

coro::task<int> when_all_direct_awaits() {
  int sum = 0;
  for (int i = 0; i < 8; ++i) {
    sum += std::get<0>(co_await coro::when_all(counted_leaf(1)));
  }
  co_return sum;
}

coro::task<int> when_all_stored_awaits() {
  int sum = 0;
  for (int i = 0; i < 8; ++i) {
    auto task = counted_leaf(1);
    sum += std::get<0>(co_await coro::when_all(std::move(task)));
  }
  co_return sum;
}

coro::task<int> make_task_direct_awaits() {
  int sum = 0;
  for (int i = 0; i < 8; ++i) {
    sum += co_await coro::make_task(counted_leaf(1));
  }
  co_return sum;
}

coro::task<int> make_task_stored_awaits() {
  int sum = 0;
  for (int i = 0; i < 8; ++i) {
    auto task = counted_leaf(1);
    sum += co_await coro::make_task(std::move(task));
  }
  co_return sum;
}

coro::nothrow_task<int> direct_nothrow_awaits() {
  int sum = 0;
  for (int i = 0; i < 8; ++i) {
    sum += co_await counted_nothrow_leaf(1);
  }
  co_return sum;
}

coro::nothrow_task<int> make_nothrow_direct_awaits() {
  int sum = 0;
  for (int i = 0; i < 8; ++i) {
    sum += co_await coro::make_nothrow_task(counted_nothrow_leaf(1));
  }
  co_return sum;
}

coro::nothrow_task<int> make_nothrow_stored_awaits() {
  int sum = 0;
  for (int i = 0; i < 8; ++i) {
    auto task = counted_nothrow_leaf(1);
    sum += co_await coro::make_nothrow_task(std::move(task));
  }
  co_return sum;
}

// Clang before 23 does not look through the parentheses that
// co_await (task | adaptor) needs, so pipes elide only from Clang 23.
#if __clang_major__ >= 23
#define CORO_TEST_PIPE_ELISION 1

coro::task<int> pipe_rvalue_adaptor_awaits() {
  int sum = 0;
  for (int i = 0; i < 8; ++i) {
    sum += co_await (counted_leaf(1) | coro::transform(identity));
  }
  co_return sum;
}

coro::task<int> pipe_lvalue_adaptor_awaits() {
  auto adaptor = coro::transform(identity);
  int sum = 0;
  for (int i = 0; i < 8; ++i) {
    sum += co_await (counted_leaf(1) | adaptor);
  }
  co_return sum;
}

coro::task<int> pipe_const_adaptor_awaits() {
  const auto adaptor = coro::transform(identity);
  int sum = 0;
  for (int i = 0; i < 8; ++i) {
    sum += co_await (counted_leaf(1) | adaptor);
  }
  co_return sum;
}
#endif

template <typename F>
std::uint64_t allocations_of(F&& make) {
  g_allocs = 0;
  g_count = true;
  const auto value = coro::sync_wait(make());
  g_count = false;
  EXPECT_EQ(value, 8);
  return g_allocs;
}

TEST(AwaitElision, DirectCoAwaitAllocatesFewerFramesThanStoredTask) {
  const auto direct = allocations_of(direct_awaits);
  const auto stored = allocations_of(stored_awaits);
  EXPECT_LT(direct, stored);
}

TEST(AwaitElision, TransformAllocatesLikeDirectCoAwait) {
  EXPECT_EQ(allocations_of(transform_awaits), allocations_of(direct_awaits));
}

TEST(AwaitElision, DirectWhenAllAllocatesFewerFramesThanStoredTask) {
  EXPECT_LT(allocations_of(when_all_direct_awaits),
            allocations_of(when_all_stored_awaits));
}

TEST(AwaitElision, MakeTaskAllocatesLikeDirectCoAwait) {
  const auto direct = allocations_of(direct_awaits);
  const auto wrapped = allocations_of(make_task_direct_awaits);
  const auto stored = allocations_of(make_task_stored_awaits);
  EXPECT_EQ(wrapped, direct);
  EXPECT_LT(wrapped, stored);
}

TEST(AwaitElision, MakeNothrowTaskElidesChildFrame) {
  const auto direct = allocations_of(direct_nothrow_awaits);
  const auto wrapped = allocations_of(make_nothrow_direct_awaits);
  const auto stored = allocations_of(make_nothrow_stored_awaits);
  EXPECT_EQ(wrapped, direct);
  EXPECT_LT(wrapped, stored);
}

#ifdef CORO_TEST_PIPE_ELISION
TEST(AwaitElision, PipeAllocatesLikeDirectCoAwait) {
  const auto direct = allocations_of(direct_awaits);
  EXPECT_EQ(allocations_of(pipe_rvalue_adaptor_awaits), direct)
      << "task | transform(f)";
  EXPECT_EQ(allocations_of(pipe_lvalue_adaptor_awaits), direct)
      << "task | adaptor";
  EXPECT_EQ(allocations_of(pipe_const_adaptor_awaits), direct)
      << "task | const adaptor";
}
#endif

}  // namespace

#endif

TEST(AwaitElision, ReturnedWhenAllReadyTaskOutlivesCaller) {
  const auto result = coro::sync_wait(outer());
  EXPECT_EQ(std::get<0>(result).result(), 42);
}

TEST(AwaitElision, MakeTaskReturnedWhenAllReadyTaskOutlivesCaller) {
  const auto result = coro::sync_wait(make_task_outer());
  EXPECT_EQ(std::get<0>(result).result(), 42);
}

TEST(AwaitElision, MakeTaskPropagatesException) {
  EXPECT_THROW(coro::sync_wait(throwing_parent()), make_task_failure);
}

TEST(AwaitElision, EarlyDestroyOfSuspendedMakeTaskCleansUp) {
  bool cleaned = false;
  coro::async_manual_reset_event event;
  {
    auto task = suspending_parent(event, cleaned);
    task.get_handle().resume();
    EXPECT_FALSE(task.is_ready());
    EXPECT_FALSE(cleaned);
  }
  EXPECT_TRUE(cleaned);
}
