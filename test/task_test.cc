#include <gtest/gtest.h>

#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

#include "coro/coro.h"
#include "coro/type_traits.h"
#include "coro/utils/broken_promise.h"

namespace {

struct counted {
  inline static int default_construction_count = 0;
  inline static int copy_construction_count = 0;
  inline static int move_construction_count = 0;
  inline static int destruction_count = 0;

  int id = -1;

  static void reset_counts() {
    default_construction_count = 0;
    copy_construction_count = 0;
    move_construction_count = 0;
    destruction_count = 0;
  }

  static int construction_count() {
    return default_construction_count + copy_construction_count +
           move_construction_count;
  }

  static int active_count() { return construction_count() - destruction_count; }

  counted() : id(default_construction_count++) {}
  counted(const counted& other) : id(other.id) { ++copy_construction_count; }
  counted(counted&& other) noexcept : id(other.id) {
    ++move_construction_count;
    other.id = -1;
  }
  ~counted() { ++destruction_count; }
};

struct TaskFlavor {
  template <typename T = void>
  using task_t = coro::task<T>;

  template <coro::awaitable Awaitable>
    requires std::is_rvalue_reference_v<Awaitable&&>
  static auto make(Awaitable&& awaitable) {
    return coro::make_task(std::forward<Awaitable>(awaitable));
  }
};

struct NothrowTaskFlavor {
  template <typename T = void>
  using task_t = coro::nothrow_task<T>;

  template <coro::awaitable Awaitable>
    requires std::is_rvalue_reference_v<Awaitable&&>
  static auto make(Awaitable&& awaitable) {
    return coro::make_nothrow_task(std::forward<Awaitable>(awaitable));
  }
};

template <typename Flavor>
class TaskContractTest : public testing::Test {};

using TaskFlavors = testing::Types<TaskFlavor, NothrowTaskFlavor>;
TYPED_TEST_SUITE(TaskContractTest, TaskFlavors);

TYPED_TEST(TaskContractTest, DoesNotStartUntilAwaited) {
  using void_task = TypeParam::template task_t<>;

  bool started = false;
  auto func = [&]() -> void_task {
    started = true;
    co_return;
  };

  coro::sync_wait([&]() -> void_task {
    auto t = func();
    EXPECT_FALSE(started);

    co_await t;

    EXPECT_TRUE(started);
  }());
}

TYPED_TEST(TaskContractTest,
           AwaitingDefaultConstructedTaskThrowsBrokenPromise) {
  using void_task = TypeParam::template task_t<>;

  coro::sync_wait([&]() -> void_task {
    void_task t;
    EXPECT_THROW(co_await t, coro::utils::broken_promise);
  }());
}

TYPED_TEST(TaskContractTest, DestroyingUnawaitedTaskDestroysCapturedArguments) {
  using counted_task = TypeParam::template task_t<counted>;

  counted::reset_counts();

  auto f = [](counted c) -> counted_task { co_return c; };

  EXPECT_EQ(counted::active_count(), 0);

  {
    const auto t = f(counted{});
    EXPECT_EQ(counted::active_count(), 1);
    (void)t;
  }

  EXPECT_EQ(counted::active_count(), 0);
}

TYPED_TEST(TaskContractTest, TaskDestructorDestroysResult) {
  using counted_task = TypeParam::template task_t<counted>;

  counted::reset_counts();

  auto f = []() -> counted_task { co_return counted{}; };

  {
    auto t = f();
    EXPECT_EQ(counted::active_count(), 0);

    auto& result = coro::sync_wait(t);
    EXPECT_EQ(counted::active_count(), 1);
    EXPECT_EQ(result.id, 0);
  }

  EXPECT_EQ(counted::active_count(), 0);
}

TYPED_TEST(TaskContractTest,
           TaskOfReferenceTypeAwaitingRvalueReturnsReference) {
  using void_task = TypeParam::template task_t<>;
  using ref_task = TypeParam::template task_t<int&>;

  int value = 3;
  auto f = [&]() -> ref_task { co_return value; };

  coro::sync_wait([&]() -> void_task {
    decltype(auto) result = co_await f();
    static_assert(std::is_same_v<decltype(result), int&>,
                  "co_await r-value task<int&> should yield int&");
    EXPECT_EQ(&result, &value);
  }());
}

TYPED_TEST(TaskContractTest,
           TaskOfReferenceTypeAwaitingLvalueReturnsReference) {
  using void_task = TypeParam::template task_t<>;
  using ref_task = TypeParam::template task_t<int&>;

  int value = 3;
  auto f = [&]() -> ref_task { co_return value; };

  coro::sync_wait([&]() -> void_task {
    auto t = f();
    decltype(auto) result = co_await t;
    static_assert(std::is_same_v<decltype(result), int&>,
                  "co_await l-value task<int&> should yield int&");
    EXPECT_EQ(&result, &value);
  }());
}

TYPED_TEST(TaskContractTest, PassingParameterByValueCopiesIntoCoroutineFrame) {
  using void_task = TypeParam::template task_t<>;

  counted::reset_counts();

  auto f = [](counted arg) -> void_task {
    (void)arg;
    co_return;
  };

  counted c;

  EXPECT_EQ(counted::active_count(), 1);
  EXPECT_EQ(counted::default_construction_count, 1);
  EXPECT_EQ(counted::copy_construction_count, 0);
  EXPECT_EQ(counted::move_construction_count, 0);
  EXPECT_EQ(counted::destruction_count, 0);

  {
    auto t = f(c);
    EXPECT_EQ(counted::copy_construction_count, 1);
    EXPECT_EQ(counted::active_count(), 2);
    (void)t;
  }

  EXPECT_EQ(counted::active_count(), 1);
}

TYPED_TEST(TaskContractTest, TaskOfIntSupportsTransformPipeOperator) {
  using namespace std::string_literals;
  using int_task = TypeParam::template task_t<int>;
  using string_task = TypeParam::template task_t<std::string>;

  auto one = []() -> int_task { co_return 1; };

  // r-value transform / r-value lambda
  {
    auto t = one() | coro::transform([delta = 1](auto i) { return i + delta; });
    EXPECT_EQ(coro::sync_wait(t), 2);
  }

  // r-value transform / l-value lambda
  {
    auto t = [&] {
      auto f = [prefix = "pfx"s](const int x) {
        return prefix + std::to_string(x);
      };

      // Resulting awaitable should keep its own callable copy.
      return one() | coro::transform(f);
    }();

    EXPECT_EQ(coro::sync_wait(t), "pfx1");
  }

  const auto long_prefix =
      "a really really long prefix that prevents small string optimisation"s;

  // l-value transform / r-value lambda
  {
    auto t = [&] {
      auto add_prefix = coro::transform([prefix = long_prefix](const int x) {
        return prefix + std::to_string(x);
      });

      // Resulting awaitable should keep its own callable copy.
      return one() | add_prefix;
    }();

    EXPECT_EQ(coro::sync_wait(t), long_prefix + "1");
  }

  // l-value transform / l-value lambda
  {
    string_task t;

    {
      auto lambda = [prefix = long_prefix](const int x) {
        return prefix + std::to_string(x);
      };
      auto add_prefix = coro::transform(lambda);
      t = TypeParam::make(one() | add_prefix);
    }

    EXPECT_EQ(coro::sync_wait(t), long_prefix + "1");
  }
}

int add_one(int value) { return value + 1; }

TYPED_TEST(TaskContractTest, DirectTransformAcceptsNamedFunction) {
  using int_task = TypeParam::template task_t<int>;
  auto one = []() -> int_task { co_return 1; };

  EXPECT_EQ(coro::sync_wait(coro::transform(add_one, one())), 2);
}

TYPED_TEST(TaskContractTest, TransformAdaptorCopiesLvalueCallable) {
  using int_task = TypeParam::template task_t<int>;
  auto one = []() -> int_task { co_return 1; };

  struct Add {
    int delta;
    int operator()(int value) const { return value + delta; }
  };

  Add add{2};
  const auto owned = coro::transform(add);
  const auto borrowed = coro::transform(std::ref(add));
  add.delta = 8;

  EXPECT_EQ(coro::sync_wait(one() | owned), 3);
  EXPECT_EQ(coro::sync_wait(one() | borrowed), 9);
}

TYPED_TEST(TaskContractTest, TransformAdaptorMovesRvalueCallable) {
  using int_task = TypeParam::template task_t<int>;
  auto one = []() -> int_task { co_return 1; };

  auto adaptor = coro::transform(
      [delta = std::make_unique<int>(2)](int value) { return value + *delta; });

  EXPECT_EQ(coro::sync_wait(one() | std::move(adaptor)), 3);
}

TYPED_TEST(TaskContractTest, ChainedTransformPipeOperations) {
  using string_task = TypeParam::template task_t<std::string>;
  using namespace std::string_literals;

  auto prepend = [](std::string s) {
    return coro::transform(
        [s = std::move(s)](const std::string& value) { return s + value; });
  };

  auto append = [](std::string s) {
    return coro::transform(
        [s = std::move(s)](const std::string& value) { return value + s; });
  };

  auto async_string = [](std::string s) -> string_task {
    co_return std::move(s);
  };

  auto t = async_string("base"s) | prepend("pre_"s) | append("_post"s);

  EXPECT_EQ(coro::sync_wait(t), "pre_base_post");
}

TYPED_TEST(TaskContractTest, ManySynchronousCompletionsDoNotOverflowStack) {
  using void_task = TypeParam::template task_t<>;
  using int_task = TypeParam::template task_t<int>;

  auto completes_synchronously = []() -> int_task { co_return 1; };

  auto run = [&]() -> void_task {
    int sum = 0;
    for (int i = 0; i < 1'000'000; ++i) {
      sum += co_await completes_synchronously();
    }

    EXPECT_EQ(sum, 1'000'000);
  };

  coro::sync_wait(run());
}

TYPED_TEST(TaskContractTest, MoveTransfersFrameAndAssignmentDestroysOldFrame) {
  using task = TypeParam::template task_t<int>;
  auto make = [](std::shared_ptr<int> lifetime) -> task {
    co_return *lifetime;
  };
  auto first = std::make_shared<int>(42);
  auto second = std::make_shared<int>(7);
  std::weak_ptr<int> first_lifetime = first, second_lifetime = second;
  {
    auto source = make(std::move(first));
    auto handle = source.get_handle();
    auto target = make(std::move(second));
    task moved(std::move(source));
    EXPECT_FALSE(source.get_handle());
    EXPECT_EQ(moved.get_handle(), handle);
    EXPECT_FALSE(first_lifetime.expired());
    target = std::move(moved);
    EXPECT_FALSE(moved.get_handle());
    EXPECT_EQ(target.get_handle(), handle);
    EXPECT_TRUE(second_lifetime.expired());
    EXPECT_EQ(coro::sync_wait(target), 42);
    // Exercise self-assignment without a compiler self-move warning.
    auto& alias = target;
    target = std::move(alias);
    EXPECT_EQ(target.get_handle(), handle);
    EXPECT_EQ(coro::sync_wait(target), 42);
    task empty;
    target = std::move(empty);
    EXPECT_FALSE(target.get_handle());
    EXPECT_TRUE(first_lifetime.expired());
  }
}

TYPED_TEST(TaskContractTest, RvalueAwaitMovesMoveOnlyResult) {
  using task = TypeParam::template task_t<std::unique_ptr<int>>;
  static_assert(
      std::is_same_v<coro::awaiter_result_t<task&>, std::unique_ptr<int>&>);
  static_assert(
      std::is_same_v<coro::awaiter_result_t<task&&>, std::unique_ptr<int>&&>);
  auto make = []() -> task { co_return std::make_unique<int>(42); };
  auto t = make();
  auto& stored = coro::sync_wait(t);
  auto* address = stored.get();
  auto value = coro::sync_wait(std::move(t));
  EXPECT_EQ(value.get(), address);
  EXPECT_EQ(*value, 42);
  EXPECT_FALSE(stored);
}

#ifndef NDEBUG
coro::task<> AwaitSameTaskTwice() {
  coro::async_manual_reset_event event;
  auto make = [](coro::async_manual_reset_event& gate) -> coro::task<> {
    co_await gate;
  };
  auto t = make(event);
  co_await coro::when_all_ready(std::ref(t), std::ref(t));
}

TEST(TaskDeathTest, AwaitingTheSameTaskTwiceConcurrentlyAborts) {
  EXPECT_DEATH(coro::sync_wait(AwaitSameTaskTwice()), "!continuation_");
}
#endif

}  // namespace
