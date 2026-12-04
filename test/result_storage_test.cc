#include <gtest/gtest.h>

#include <exception>
#include <utility>

#include "coro/utils/expected.h"
#include "coro/utils/payload.h"
#include "coro/utils/return_value_or_void.h"

namespace {

using coro::utils::expected;
using coro::utils::payload;

template <typename T, typename Value>
concept can_return =
    requires(coro::utils::return_value_or_void<T, false> p, Value&& value) {
      p.return_value(std::forward<Value>(value));
    };

template <typename T>
concept can_return_braced = requires(
    coro::utils::return_value_or_void<T, false> p) { p.return_value({42}); };

static_assert(!can_return<const long&, int>);
static_assert(!can_return<const long&, long>);
static_assert(!can_return<const long&, int&>);
static_assert(can_return<const long&, long&>);
static_assert(can_return<const long&, const long&>);
static_assert(!can_return_braced<const long&>);
static_assert(can_return<long, int>);
static_assert(can_return_braced<long>);

template <typename Storage, typename... Args>
concept can_emplace = requires(Storage& storage, Args&&... args) {
  storage.emplace(std::forward<Args>(args)...);
};

static_assert(!can_emplace<payload<const long&>, int&>);
static_assert(!can_emplace<payload<const long&, true>, int&>);
static_assert(!can_emplace<expected<const long&>, int&>);
static_assert(!can_emplace<expected<const long&, true>, int&>);
static_assert(!can_emplace<payload<const long&>, int>);
static_assert(!can_emplace<expected<const long&>, int>);
static_assert(can_emplace<payload<const long&>, long&>);
static_assert(can_emplace<payload<const long&, true>, const long&>);
static_assert(can_emplace<expected<const long&>, long&>);
static_assert(can_emplace<expected<const long&, true>, const long&>);

struct construction_failure {};

struct tracked_value {
  explicit tracked_value(int& destroyed, bool fail) : destroyed(destroyed) {
    if (fail) {
      throw construction_failure{};
    }
  }

  ~tracked_value() { ++destroyed; }

  int& destroyed;
};

template <typename Storage>
class ResultStorageTest : public testing::Test {};

using Storages =
    testing::Types<payload<tracked_value>, payload<tracked_value, true>,
                   expected<tracked_value>, expected<tracked_value, true>>;
TYPED_TEST_SUITE(ResultStorageTest, Storages);

TYPED_TEST(ResultStorageTest, FailedReplacementLeavesStorageReusable) {
  int destroyed = 0;
  {
    TypeParam storage;
    storage.emplace(destroyed, false);
    EXPECT_THROW(storage.emplace(destroyed, true), construction_failure);
    EXPECT_FALSE(storage.has_value());
    storage.reset();
    EXPECT_EQ(destroyed, 1);
    storage.emplace(destroyed, false);
    EXPECT_TRUE(storage.has_value());
  }
  EXPECT_EQ(destroyed, 2);
}

TEST(ResultStorageTest, PromiseReadsBaseStorageWhenDerivedMemberHidesIt) {
  struct Promise : coro::utils::return_value_or_void<int, false> {
    int res = 0;
  };

  Promise promise;
  promise.return_value(3);
  EXPECT_EQ(promise.result(), 3);
  EXPECT_EQ(std::move(promise).result(), 3);
  EXPECT_EQ(promise.res, 0);
}

TEST(ResultStorageTest, ExceptionCanReplaceValueAndBeReplaced) {
  int destroyed = 0;
  expected<tracked_value> storage;
  storage.emplace(destroyed, false);
  storage.emplace_exception(std::make_exception_ptr(construction_failure{}));
  EXPECT_EQ(destroyed, 1);
  EXPECT_FALSE(storage.has_value());
  EXPECT_THROW(storage.get(), construction_failure);
  storage.emplace(destroyed, false);
  EXPECT_TRUE(storage.has_value());
  EXPECT_EQ(&storage.get().destroyed, &destroyed);
}

}  // namespace
