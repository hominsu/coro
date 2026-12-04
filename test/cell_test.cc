#include "coro/utils/cell.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <new>
#include <type_traits>
#include <utility>

namespace {

struct aligned_payload {
  alignas(64) int value;
};

union union_with_cell {
  coro::utils::cell<int> value;
};

static_assert(
    std::is_trivially_default_constructible_v<coro::utils::cell<int>>);
static_assert(std::is_trivially_copyable_v<coro::utils::cell<int>>);
static_assert(std::is_trivially_destructible_v<coro::utils::cell<int>>);
static_assert(std::is_trivially_default_constructible_v<union_with_cell>);
static_assert(std::is_default_constructible_v<union_with_cell>);
static_assert(alignof(coro::utils::cell<aligned_payload>) >=
              alignof(aligned_payload));
static_assert(sizeof(coro::utils::cell<aligned_payload>) >=
              sizeof(aligned_payload));

TEST(CellTest, UnionWithCellDefaultConstructs) {
  union_with_cell u{};
  (void)u;
}

TEST(CellTest, RawPtrAndPtrAccessInPlaceObject) {
  coro::utils::cell<int> c{};
  EXPECT_EQ(c.raw_ptr(), c.ptr());

  ::new (static_cast<void*>(c.raw_ptr())) int(42);
  EXPECT_EQ(*c.ptr(), 42);

  const auto& cc = c;
  EXPECT_EQ(cc.raw_ptr(), cc.ptr());
  EXPECT_EQ(*cc.ptr(), 42);
}

TEST(CellTest, CopyAndMoveCellWithTrivialPayloadAreBytewiseSafe) {
  coro::utils::cell<int> src{};
  ::new (static_cast<void*>(src.raw_ptr())) int(7);

  coro::utils::cell<int> copied = src;
  EXPECT_EQ(*copied.ptr(), 7);

  coro::utils::cell<int> moved = std::move(src);
  EXPECT_EQ(*moved.ptr(), 7);
}

}  // namespace
