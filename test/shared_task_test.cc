#include <gtest/gtest.h>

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

struct SharedTaskFlavor {
  template <typename T = void>
  using task_t = coro::task<T>;

  template <typename T = void>
  using shared_task_t = coro::shared_task<T>;

  template <coro::awaitable Awaitable>
    requires std::is_rvalue_reference_v<Awaitable&&>
  static auto make(Awaitable&& awaitable) {
    return coro::make_shared_task(std::forward<Awaitable>(awaitable));
  }
};

struct NothrowSharedTaskFlavor {
  template <typename T = void>
  using task_t = coro::nothrow_task<T>;

  template <typename T = void>
  using shared_task_t = coro::nothrow_shared_task<T>;

  template <coro::awaitable Awaitable>
    requires std::is_rvalue_reference_v<Awaitable&&>
  static auto make(Awaitable&& awaitable) {
    return coro::make_nothrow_shared_task(std::forward<Awaitable>(awaitable));
  }
};

template <typename Flavor>
class SharedTaskContractTest : public testing::Test {};

using SharedTaskFlavors =
    testing::Types<SharedTaskFlavor, NothrowSharedTaskFlavor>;
TYPED_TEST_SUITE(SharedTaskContractTest, SharedTaskFlavors);

TYPED_TEST(SharedTaskContractTest,
           AwaitingDefaultConstructedSharedTaskThrowsBrokenPromise) {
  using void_task = TypeParam::template task_t<>;
  using shared_void_task = TypeParam::template shared_task_t<>;

  coro::sync_wait([]() -> void_task {
    shared_void_task task;
    EXPECT_THROW(co_await task, coro::utils::broken_promise);
  }());
}

TYPED_TEST(SharedTaskContractTest, DoesNotStartUntilAwaited) {
  using void_task = TypeParam::template task_t<>;
  using shared_void_task = TypeParam::template shared_task_t<>;

  bool started = false;
  auto make_task = [&]() -> shared_void_task {
    started = true;
    co_return;
  };

  auto task = make_task();

  EXPECT_FALSE(task.is_ready());
  EXPECT_FALSE(started);

  coro::sync_wait([](shared_void_task t) -> void_task { co_await t; }(task));

  EXPECT_TRUE(task.is_ready());
  EXPECT_TRUE(started);
}

TYPED_TEST(SharedTaskContractTest,
           ResultIsDestroyedWhenLastSharedTaskReferenceIsDestroyed) {
  using counted_shared_task = TypeParam::template shared_task_t<counted>;

  counted::reset_counts();

  counted_shared_task copy;

  {
    auto task = []() -> counted_shared_task { co_return counted{}; }();
    EXPECT_EQ(counted::active_count(), 0);

    copy = task;
    coro::sync_wait(task);
    EXPECT_EQ(counted::active_count(), 1);
  }

  EXPECT_EQ(counted::active_count(), 1);

  copy = counted_shared_task{};
  EXPECT_EQ(counted::active_count(), 0);
}

TYPED_TEST(SharedTaskContractTest, MultipleAwaiters) {
  using void_task = TypeParam::template task_t<>;
  using int_shared_task = TypeParam::template shared_task_t<int>;

  coro::async_manual_reset_event event;
  bool started = false;

  auto produce = [&]() -> int_shared_task {
    started = true;
    co_await event;
    co_return 1;
  };

  auto consume = [](int_shared_task task) -> void_task {
    auto result = co_await task;
    EXPECT_EQ(result, 1);
  };

  auto shared_task = produce();
  EXPECT_FALSE(shared_task.is_ready());
  EXPECT_FALSE(started);

  coro::sync_wait(
      coro::when_all_ready(consume(shared_task), consume(shared_task),
                           consume(shared_task), [&]() -> void_task {
                             EXPECT_TRUE(started);
                             EXPECT_FALSE(shared_task.is_ready());

                             event.set();

                             EXPECT_TRUE(shared_task.is_ready());
                             co_return;
                           }()));

  EXPECT_TRUE(shared_task.is_ready());
}

TYPED_TEST(SharedTaskContractTest,
           ManySynchronousCompletionsDoNotOverflowStack) {
  using void_task = TypeParam::template task_t<>;
  using int_shared_task = TypeParam::template shared_task_t<int>;

  auto completes_synchronously = []() -> int_shared_task { co_return 1; };

  coro::sync_wait([&]() -> void_task {
    int sum = 0;
    for (int i = 0; i < 1'000'000; ++i) {
      sum += co_await completes_synchronously();
    }

    EXPECT_EQ(sum, 1'000'000);
  }());
}

TYPED_TEST(SharedTaskContractTest, MakeSharedTaskOfValueIsLazyAndReusable) {
  using void_task = TypeParam::template task_t<>;
  using string_task = TypeParam::template task_t<std::string>;
  using string_shared_task = TypeParam::template shared_task_t<std::string>;

  bool started = false;
  auto make_string = [&]() -> string_task {
    started = true;
    co_return "test";
  };

  string_shared_task shared_task = TypeParam::make(make_string());

  EXPECT_FALSE(shared_task.is_ready());
  EXPECT_FALSE(started);

  auto consume = [](string_shared_task task) -> void_task {
    auto value = co_await task;
    EXPECT_EQ(value, "test");
  };

  coro::sync_wait(
      coro::when_all_ready(consume(shared_task), consume(shared_task)));

  EXPECT_TRUE(shared_task.is_ready());
  EXPECT_TRUE(started);
}

TYPED_TEST(SharedTaskContractTest, MakeSharedTaskOfVoidIsLazyAndReusable) {
  using void_task = TypeParam::template task_t<>;
  using shared_void_task = TypeParam::template shared_task_t<>;

  bool started = false;
  auto make_void = [&]() -> void_task {
    started = true;
    co_return;
  };

  shared_void_task shared_task = TypeParam::make(make_void());

  EXPECT_FALSE(shared_task.is_ready());
  EXPECT_FALSE(started);

  auto consume = [](shared_void_task task) -> void_task { co_await task; };

  auto first = consume(shared_task);
  coro::sync_wait(first);
  EXPECT_TRUE(started);

  auto second = consume(shared_task);
  coro::sync_wait(second);

  EXPECT_TRUE(first.is_ready());
  EXPECT_TRUE(second.is_ready());
  EXPECT_TRUE(shared_task.is_ready());
}

TYPED_TEST(SharedTaskContractTest,
           SharedTaskOfVoidSupportsTransformPipeOperator) {
  using void_task = TypeParam::template task_t<>;
  using shared_void_task = TypeParam::template shared_task_t<>;

  coro::async_manual_reset_event event;
  int value = 0;

  auto set_number = [&]() -> shared_void_task {
    co_await event;
    value = 123;
  };

  coro::sync_wait(coro::when_all_ready(
      [&]() -> void_task {
        auto numeric_string_task = set_number() | coro::transform([&]() {
                                     return std::to_string(value);
                                   });

        EXPECT_EQ(co_await numeric_string_task, "123");
      }(),
      [&]() -> void_task {
        EXPECT_EQ(value, 0);

        event.set();

        EXPECT_EQ(value, 123);
        co_return;
      }()));
}

TYPED_TEST(SharedTaskContractTest,
           SharedTaskOfValueSupportsTransformPipeOperator) {
  using void_task = TypeParam::template task_t<>;
  using int_shared_task = TypeParam::template shared_task_t<int>;

  coro::async_manual_reset_event event;

  auto get_number = [&]() -> int_shared_task {
    co_await event;
    co_return 123;
  };

  coro::sync_wait(coro::when_all_ready(
      [&]() -> void_task {
        auto numeric_string_task =
            get_number() |
            coro::transform([](const int x) { return std::to_string(x); });

        EXPECT_EQ(co_await numeric_string_task, "123");
      }(),
      [&]() -> void_task {
        event.set();
        co_return;
      }()));
}

TYPED_TEST(SharedTaskContractTest,
           MoveAssignFromFrameOwnedByLhsYieldsInnerValue) {
  using int_shared_task = TypeParam::template shared_task_t<int>;

  int_shared_task* slot = nullptr;
  auto inner = []() -> int_shared_task { co_return 42; };
  auto outer = [&](int_shared_task p) -> int_shared_task {
    slot = &p;
    co_return co_await p;
  };

  int_shared_task t = outer(inner());
  EXPECT_EQ(coro::sync_wait(t), 42);
  t = std::move(*slot);
  EXPECT_EQ(coro::sync_wait(t), 42);
}

TYPED_TEST(SharedTaskContractTest,
           CopyAssignFromFrameOwnedByLhsYieldsInnerValue) {
  using int_shared_task = TypeParam::template shared_task_t<int>;

  int_shared_task* slot = nullptr;
  auto inner = []() -> int_shared_task { co_return 42; };
  auto outer = [&](int_shared_task p) -> int_shared_task {
    slot = &p;
    co_return co_await p;
  };

  int_shared_task t = outer(inner());
  EXPECT_EQ(coro::sync_wait(t), 42);
  t = *slot;
  EXPECT_EQ(coro::sync_wait(t), 42);
}

TYPED_TEST(SharedTaskContractTest, SelfMoveAssignThenAwaitYieldsValue) {
  using int_shared_task = TypeParam::template shared_task_t<int>;

  auto lifetime = std::make_shared<int>(42);
  std::weak_ptr<int> weak = lifetime;
  auto make_value = [](std::shared_ptr<int> value) -> int_shared_task {
    co_return *value;
  };

  int_shared_task t = make_value(std::move(lifetime));
  int_shared_task& ref = t;
  t = std::move(ref);

  EXPECT_FALSE(weak.expired());
  EXPECT_EQ(coro::sync_wait(t), 42);

  t = int_shared_task{};
  EXPECT_TRUE(weak.expired());
}

TYPED_TEST(SharedTaskContractTest, SelfCopyAssignThenAwaitYieldsValue) {
  using int_shared_task = TypeParam::template shared_task_t<int>;

  auto lifetime = std::make_shared<int>(42);
  std::weak_ptr<int> weak = lifetime;
  auto make_value = [](std::shared_ptr<int> value) -> int_shared_task {
    co_return *value;
  };

  int_shared_task t = make_value(std::move(lifetime));
  const int_shared_task& ref = t;
  t = ref;

  EXPECT_FALSE(weak.expired());
  EXPECT_EQ(coro::sync_wait(t), 42);

  t = int_shared_task{};
  EXPECT_TRUE(weak.expired());
}

}  // namespace
