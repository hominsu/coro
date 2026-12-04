#include "coro/utils/awaitable_holder.h"

#include <gtest/gtest.h>

#include <concepts>
#include <coroutine>
#include <memory>
#include <type_traits>
#include <utility>

#include "coro/coro.h"

namespace {

using coro::utils::awaitable_holder;

struct value_type {};
struct movable_value {
  explicit movable_value(const int value) noexcept : value(value) {}
  movable_value(const movable_value&) = delete;
  movable_value(movable_value&&) noexcept = default;
  movable_value& operator=(const movable_value&) = delete;
  movable_value& operator=(movable_value&&) noexcept = default;
  ~movable_value() = default;

  int value = -1;
};

struct tracked_value {
  inline static int value_construction_count = 0;
  inline static int move_construction_count = 0;
  inline static int destruction_count = 0;

  static void reset_counts() {
    value_construction_count = 0;
    move_construction_count = 0;
    destruction_count = 0;
  }

  static int construction_count() {
    return value_construction_count + move_construction_count;
  }

  static int active_count() { return construction_count() - destruction_count; }

  explicit tracked_value(const int value) noexcept : value(value) {
    ++value_construction_count;
  }
  tracked_value(const tracked_value&) = delete;
  tracked_value(tracked_value&& other) noexcept : value(other.value) {
    ++move_construction_count;
    other.value = -1;
  }
  tracked_value& operator=(const tracked_value&) = delete;
  tracked_value& operator=(tracked_value&&) = delete;
  ~tracked_value() { ++destruction_count; }

  int value = -1;
};

static_assert(std::is_same_v<
              decltype(std::declval<awaitable_holder<value_type>&>().get()),
              value_type&>);
static_assert(std::is_same_v<
              decltype(std::declval<awaitable_holder<value_type>&&>().get()),
              value_type&&>);
static_assert(
    std::is_same_v<
        decltype(std::declval<const awaitable_holder<value_type>&>().get()),
        const value_type&>);
static_assert(
    std::is_same_v<
        decltype(std::declval<const awaitable_holder<value_type>&&>().get()),
        const value_type&&>);
static_assert(std::is_same_v<
              decltype(std::declval<awaitable_holder<int&&>&>().get()), int&&>);
static_assert(
    std::is_same_v<decltype(std::declval<awaitable_holder<int&&>&&>().get()),
                   int&&>);
static_assert(
    std::is_same_v<
        decltype(std::declval<const awaitable_holder<int&&>&>().get()), int&&>);
static_assert(std::is_same_v<
              decltype(std::declval<const awaitable_holder<int&&>&&>().get()),
              int&&>);

struct Weird {
  explicit Weird(int) noexcept {}
  Weird(const Weird&) = delete;
  Weird(Weird&&) = delete;
  Weird& operator=(const Weird&) = delete;
  Weird& operator=(Weird&&) = delete;
  ~Weird() = default;
};

static_assert(std::constructible_from<awaitable_holder<Weird>, int>);
static_assert(!std::is_move_constructible_v<awaitable_holder<Weird>>);
static_assert(!std::is_move_assignable_v<awaitable_holder<Weird>>);
static_assert(!std::is_constructible_v<awaitable_holder<const long&>, int>);
static_assert(!std::is_constructible_v<awaitable_holder<const long&>, int&>);
static_assert(!std::is_constructible_v<awaitable_holder<const long&>, int&&>);
static_assert(std::is_constructible_v<awaitable_holder<const long&>, long&>);
static_assert(
    std::is_constructible_v<awaitable_holder<const long&>, const long&>);
static_assert(std::is_constructible_v<awaitable_holder<int&&>, int>);
static_assert(std::is_move_assignable_v<awaitable_holder<int&>>);
static_assert(std::is_move_assignable_v<awaitable_holder<int&&>>);
static_assert(std::constructible_from<awaitable_holder<movable_value>, int>);
static_assert(std::is_move_constructible_v<awaitable_holder<movable_value>>);
static_assert(std::is_move_assignable_v<awaitable_holder<movable_value>>);

struct nothrow_movable {
  explicit nothrow_movable(int) noexcept {}
  nothrow_movable(const nothrow_movable&) = delete;
  nothrow_movable(nothrow_movable&&) noexcept = default;
  nothrow_movable& operator=(const nothrow_movable&) = delete;
  nothrow_movable& operator=(nothrow_movable&&) noexcept = default;
  ~nothrow_movable() = default;
};

struct throwing_move {
  explicit throwing_move(int) noexcept {}
  throwing_move(const throwing_move&) = delete;
  throwing_move(throwing_move&&) noexcept(false) {}
  throwing_move& operator=(const throwing_move&) = delete;
  throwing_move& operator=(throwing_move&&) noexcept(false) { return *this; }
  ~throwing_move() = default;
};

static_assert(noexcept(awaitable_holder<nothrow_movable>(1)));
static_assert(noexcept(
    awaitable_holder(std::declval<awaitable_holder<nothrow_movable>&&>())));
static_assert(
    noexcept(std::declval<awaitable_holder<nothrow_movable>&>() =
                 std::declval<awaitable_holder<nothrow_movable>&&>()));
static_assert(std::is_move_assignable_v<awaitable_holder<nothrow_movable>>);
static_assert(noexcept(awaitable_holder<throwing_move>(1)));
static_assert(!noexcept(
    awaitable_holder(std::declval<awaitable_holder<throwing_move>&&>())));
static_assert(!std::is_move_assignable_v<awaitable_holder<throwing_move>>);

struct LvalueOnlyAwaitable {
  bool awaited = false;

  struct awaiter {
    LvalueOnlyAwaitable* owner;

    bool await_ready() noexcept { return true; }
    void await_suspend(std::coroutine_handle<>) noexcept {}
    int await_resume() noexcept {
      owner->awaited = true;
      return 7;
    }
  };

  awaiter operator co_await() & noexcept { return {this}; }
  awaiter operator co_await() && = delete;
};

TEST(AwaitableHolderTest, PrivatelyDerivedAwaiterCanReadValue) {
  struct Awaiter : private awaitable_holder<int> {
    using awaitable_holder<int>::awaitable_holder;
    int await_resume() { return get(); }
  };

  EXPECT_EQ(Awaiter(7).await_resume(), 7);
}

TEST(AwaitableHolderTest, LvalueGetPreservesAwaitability) {
  awaitable_holder<LvalueOnlyAwaitable> holder(LvalueOnlyAwaitable{});

  auto run = [&]() -> coro::task<int> { co_return co_await holder.get(); };

  EXPECT_EQ(coro::sync_wait(run()), 7);
  EXPECT_TRUE(holder.get().awaited);
}

TEST(AwaitableHolderTest, MoveConstructTransfersValue) {
  tracked_value::reset_counts();

  {
    awaitable_holder<tracked_value> source(1);
    EXPECT_EQ(tracked_value::value_construction_count, 1);
    EXPECT_EQ(tracked_value::move_construction_count, 0);
    EXPECT_EQ(tracked_value::destruction_count, 0);
    EXPECT_EQ(tracked_value::active_count(), 1);

    awaitable_holder target(std::move(source));

    EXPECT_EQ(target.get().value, 1);
    EXPECT_EQ(tracked_value::value_construction_count, 1);
    EXPECT_EQ(tracked_value::move_construction_count, 1);
    EXPECT_EQ(tracked_value::destruction_count, 1);
    EXPECT_EQ(tracked_value::active_count(), 1);
  }

  EXPECT_EQ(tracked_value::destruction_count, 2);
  EXPECT_EQ(tracked_value::active_count(), 0);
}

TEST(AwaitableHolderTest, MoveAssignIntoEmptyTarget) {
  tracked_value::reset_counts();

  {
    awaitable_holder<tracked_value> source(1);
    awaitable_holder<tracked_value> target(2);
    awaitable_holder sink(std::move(target));

    EXPECT_EQ(tracked_value::active_count(), 2);

    target = std::move(source);

    EXPECT_EQ(target.get().value, 1);
    EXPECT_EQ(sink.get().value, 2);
    EXPECT_EQ(tracked_value::value_construction_count, 2);
    EXPECT_EQ(tracked_value::move_construction_count, 3);
    EXPECT_EQ(tracked_value::destruction_count, 3);
    EXPECT_EQ(tracked_value::active_count(), 2);
  }

  EXPECT_EQ(tracked_value::destruction_count, 5);
  EXPECT_EQ(tracked_value::active_count(), 0);
}

TEST(AwaitableHolderTest, MoveAssignReplacesExistingValue) {
  tracked_value::reset_counts();

  {
    awaitable_holder<tracked_value> source(1);
    awaitable_holder<tracked_value> target(2);

    target = std::move(source);

    EXPECT_EQ(target.get().value, 1);
    EXPECT_EQ(tracked_value::value_construction_count, 2);
    EXPECT_EQ(tracked_value::move_construction_count, 2);
    EXPECT_EQ(tracked_value::destruction_count, 3);
    EXPECT_EQ(tracked_value::active_count(), 1);
  }

  EXPECT_EQ(tracked_value::destruction_count, 4);
  EXPECT_EQ(tracked_value::active_count(), 0);
}

TEST(AwaitableHolderTest, MoveAssignFromEmptySourceResetsTarget) {
  tracked_value::reset_counts();

  {
    awaitable_holder<tracked_value> source(1);
    awaitable_holder sink(std::move(source));
    awaitable_holder<tracked_value> target(2);

    target = std::move(source);

    EXPECT_EQ(sink.get().value, 1);
    EXPECT_EQ(tracked_value::value_construction_count, 2);
    EXPECT_EQ(tracked_value::move_construction_count, 1);
    EXPECT_EQ(tracked_value::destruction_count, 2);
    EXPECT_EQ(tracked_value::active_count(), 1);
  }

  EXPECT_EQ(tracked_value::destruction_count, 3);
  EXPECT_EQ(tracked_value::active_count(), 0);
}

TEST(AwaitableHolderTest, SelfMoveAssignmentIsNoOp) {
  tracked_value::reset_counts();

  {
    awaitable_holder<tracked_value> holder(1);

    holder = std::move(holder);

    EXPECT_EQ(holder.get().value, 1);
    EXPECT_EQ(tracked_value::value_construction_count, 1);
    EXPECT_EQ(tracked_value::move_construction_count, 0);
    EXPECT_EQ(tracked_value::destruction_count, 0);
    EXPECT_EQ(tracked_value::active_count(), 1);
  }

  EXPECT_EQ(tracked_value::destruction_count, 1);
  EXPECT_EQ(tracked_value::active_count(), 0);
}

TEST(AwaitableHolderTest, MoveAssignFromHolderOwnedByTarget) {
  struct node {
    int value = 0;
    std::unique_ptr<awaitable_holder<node>> next;
  };

  awaitable_holder<node> root(node{1, nullptr});
  root.get().next =
      std::make_unique<awaitable_holder<node>>(node{2, nullptr});

  root = std::move(*root.get().next);

  EXPECT_EQ(root.get().value, 2);
  EXPECT_EQ(root.get().next, nullptr);
}

TEST(AwaitableHolderTest, ReferencePayloadAliasesOriginalObject) {
  int first = 1;
  int second = 2;

  awaitable_holder<int&> source(first);
  awaitable_holder<int&> target(second);

  EXPECT_EQ(&source.get(), &first);
  EXPECT_EQ(&target.get(), &second);

  target = std::move(source);
  EXPECT_EQ(&target.get(), &first);

  awaitable_holder moved(std::move(target));
  EXPECT_EQ(&moved.get(), &first);
}

TEST(AwaitableHolderTest, RvalueReferencePayloadAliasesOriginalObject) {
  int value = 3;

  awaitable_holder<int&&> source(std::move(value));
  int&& source_ref = source.get();
  EXPECT_EQ(&source_ref, &value);

  awaitable_holder target(std::move(source));
  int&& target_ref = target.get();
  EXPECT_EQ(&target_ref, &value);
}

}  // namespace
