#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <tuple>
#include <utility>

#include "coro/core/sync_wait.h"
#include "coro/core/task.h"
#include "coro/core/when_all.h"

namespace {

coro::task<int> leaf() { co_return 42; }

coro::task<std::tuple<coro::when_all_task<int&&>>> outer() {
  co_return co_await coro::when_all_ready(leaf());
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

}  // namespace

#endif

TEST(AwaitElision, ReturnedWhenAllReadyTaskOutlivesCaller) {
  const auto result = coro::sync_wait(outer());
  EXPECT_EQ(std::get<0>(result).result(), 42);
}
