#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <type_traits>
#include <vector>

#include "coro/coro.h"

namespace {

struct TaskFlavor {
  template <typename T = void>
  using task_t = coro::task<T>;
};

struct NothrowTaskFlavor {
  template <typename T = void>
  using task_t = coro::nothrow_task<T>;
};

template <typename Flavor>
class WhenAllContractTest : public testing::Test {};

using WhenAllFlavors = testing::Types<TaskFlavor, NothrowTaskFlavor>;
TYPED_TEST_SUITE(WhenAllContractTest, WhenAllFlavors);

TYPED_TEST(WhenAllContractTest, NoArgs) {
  [[maybe_unused]] std::tuple<> result = coro::sync_wait(coro::when_all());
}

TYPED_TEST(WhenAllContractTest, OneArgs) {
  using void_task = TypeParam::template task_t<>;
  using string_task = TypeParam::template task_t<std::string>;

  bool started = false;
  bool finished = false;

  auto f = [&](coro::async_manual_reset_event& event) -> string_task {
    started = true;
    co_await event;
    finished = true;
    co_return "foo";
  };

  coro::async_manual_reset_event event;

  auto when_all_task = coro::when_all(f(event));
  EXPECT_FALSE(started);

  coro::sync_wait(coro::when_all_ready(
      [&]() -> void_task {
        auto [s] = co_await when_all_task;
        EXPECT_EQ(s, "foo");
      }(),
      [&]() -> void_task {
        EXPECT_TRUE(started);
        EXPECT_FALSE(finished);
        event.set();
        EXPECT_TRUE(finished);
        co_return;
      }()));
}

TYPED_TEST(WhenAllContractTest, MultipleArgs) {
  using void_task = TypeParam::template task_t<>;
  using int_task = TypeParam::template task_t<int>;

  auto make_task = [&](bool& started, coro::async_manual_reset_event& event,
                       int value) -> int_task {
    started = true;
    co_await event;
    co_return value;
  };

  coro::async_manual_reset_event event1;
  coro::async_manual_reset_event event2;
  bool started1 = false;
  bool started2 = false;

  auto when_all_task = coro::when_all(make_task(started1, event1, 1),
                                      make_task(started2, event2, 2));
  EXPECT_FALSE(started1);
  EXPECT_FALSE(started2);

  bool finished = false;

  coro::sync_wait(coro::when_all_ready(
      [&]() -> void_task {
        auto [a, b] = co_await when_all_task;
        finished = true;
        EXPECT_EQ(a, 1);
        EXPECT_EQ(b, 2);
      }(),
      [&]() -> void_task {
        EXPECT_TRUE(started1);
        EXPECT_TRUE(started2);

        event2.set();
        EXPECT_FALSE(finished);

        event1.set();
        EXPECT_TRUE(finished);
        co_return;
      }()));
}

TYPED_TEST(WhenAllContractTest, WithVoidTask) {
  using void_task = TypeParam::template task_t<>;
  using int_task = TypeParam::template task_t<int>;

  int void_task_count = 0;
  auto make_void_task = [&]() -> void_task {
    ++void_task_count;
    co_return;
  };

  auto make_int_task = [](int x) -> int_task { co_return x; };

  auto [x] = coro::sync_wait(coro::when_all(make_void_task()));
  (void)x;
  EXPECT_EQ(void_task_count, 1);

  auto [a, b] =
      coro::sync_wait(coro::when_all(make_void_task(), make_void_task()));
  (void)a;
  (void)b;
  EXPECT_EQ(void_task_count, 3);

  auto [v1, i, v2] = coro::sync_wait(
      coro::when_all(make_void_task(), make_int_task(123), make_void_task()));
  (void)v1;
  (void)v2;
  EXPECT_EQ(void_task_count, 5);
  EXPECT_EQ(i, 123);
}

TYPED_TEST(WhenAllContractTest, WhenAllReadyWithVectorOfVoidTasks) {
  using void_task = TypeParam::template task_t<>;

  coro::async_manual_reset_event event;

  std::uint32_t started_count = 0;
  std::uint32_t finished_count = 0;

  auto make_task = [&]() -> void_task {
    ++started_count;
    co_await event;
    ++finished_count;
  };

  std::vector<void_task> tasks;
  for (std::uint32_t i = 0; i < 10; ++i) {
    tasks.emplace_back(make_task());
  }

  auto all_task = coro::when_all_ready(std::move(tasks));
  EXPECT_EQ(started_count, 0u);

  coro::sync_wait(coro::when_all_ready(
      [&]() -> void_task {
        auto result_tasks = co_await std::move(all_task);
        EXPECT_EQ(result_tasks.size(), 10u);

        for (auto& task : result_tasks) {
          EXPECT_NO_THROW(task.result());
        }
      }(),
      [&]() -> void_task {
        EXPECT_EQ(started_count, 10u);
        EXPECT_EQ(finished_count, 0u);

        event.set();

        EXPECT_EQ(finished_count, 10u);
        co_return;
      }()));
}

TYPED_TEST(WhenAllContractTest, WhenAllReadyWithVectorOfValueTasks) {
  using void_task = TypeParam::template task_t<>;
  using int_task = TypeParam::template task_t<int>;

  auto make_task = [](coro::async_manual_reset_event& event,
                      int value) -> int_task {
    co_await event;
    co_return value;
  };

  coro::async_manual_reset_event event1;
  coro::async_manual_reset_event event2;
  bool finished = false;

  coro::sync_wait(coro::when_all_ready(
      [&]() -> void_task {
        std::vector<int_task> tasks;
        tasks.emplace_back(make_task(event1, 1));
        tasks.emplace_back(make_task(event2, 2));

        auto all_task = coro::when_all_ready(std::move(tasks));
        auto result_tasks = co_await std::move(all_task);

        EXPECT_EQ(result_tasks.size(), 2u);
        if (result_tasks.size() != 2u) {
          co_return;
        }
        EXPECT_EQ(result_tasks[0].result(), 1);
        EXPECT_EQ(result_tasks[1].result(), 2);

        finished = true;
      }(),
      [&]() -> void_task {
        EXPECT_FALSE(finished);

        event2.set();
        EXPECT_FALSE(finished);

        event1.set();
        EXPECT_TRUE(finished);
        co_return;
      }()));
}

TYPED_TEST(WhenAllContractTest, WhenAllReadyWithVectorOfReferenceTasks) {
  using void_task = TypeParam::template task_t<>;
  using ref_task = TypeParam::template task_t<int&>;

  auto make_task = [](coro::async_manual_reset_event& event,
                      int& value) -> ref_task {
    co_await event;
    co_return value;
  };

  coro::async_manual_reset_event event1;
  coro::async_manual_reset_event event2;
  int value1 = 1;
  int value2 = 2;
  bool finished = false;

  coro::sync_wait(coro::when_all_ready(
      [&]() -> void_task {
        std::vector<ref_task> tasks;
        tasks.emplace_back(make_task(event1, value1));
        tasks.emplace_back(make_task(event2, value2));

        auto all_task = coro::when_all_ready(std::move(tasks));
        auto result_tasks = co_await std::move(all_task);

        EXPECT_EQ(result_tasks.size(), 2u);
        if (result_tasks.size() != 2u) {
          co_return;
        }

        decltype(auto) result1 = result_tasks[0].result();
        decltype(auto) result2 = result_tasks[1].result();
        static_assert(std::is_same_v<decltype(result1), int&>);
        static_assert(std::is_same_v<decltype(result2), int&>);
        EXPECT_EQ(&result1, &value1);
        EXPECT_EQ(&result2, &value2);

        finished = true;
      }(),
      [&]() -> void_task {
        EXPECT_FALSE(finished);

        event2.set();
        EXPECT_FALSE(finished);

        event1.set();
        EXPECT_TRUE(finished);
        co_return;
      }()));
}

TYPED_TEST(WhenAllContractTest, WhenAllWithVectorOfVoidTasks) {
  using void_task = TypeParam::template task_t<>;

  int started_count = 0;
  auto make_task = [&](coro::async_manual_reset_event& event) -> void_task {
    ++started_count;
    co_await event;
  };

  coro::async_manual_reset_event event1;
  coro::async_manual_reset_event event2;
  bool finished = false;

  auto run = [&]() -> void_task {
    std::vector<void_task> tasks;
    tasks.push_back(make_task(event1));
    tasks.push_back(make_task(event2));
    tasks.push_back(make_task(event1));

    auto all_task = coro::when_all(std::move(tasks));
    EXPECT_EQ(started_count, 0);

    co_await all_task;
    finished = true;
  };

  coro::sync_wait(coro::when_all_ready(run(), [&]() -> void_task {
    EXPECT_EQ(started_count, 3);
    EXPECT_FALSE(finished);

    event1.set();
    EXPECT_FALSE(finished);

    event2.set();
    EXPECT_TRUE(finished);
    co_return;
  }()));
}

TEST(WhenAllTest, IfAnyTaskThrows) {
  struct X {};
  struct Y {};

  int started_count = 0;
  auto make_task = [&](int value) -> coro::task<int> {
    ++started_count;
    if (value == 0) {
      throw X{};
    }
    if (value == 1) {
      throw Y{};
    }
    co_return value;
  };

  coro::sync_wait([&]() -> coro::task<> {
    try {
      (void)co_await coro::when_all(make_task(0), make_task(1), make_task(2));
    } catch (const X&) {
    } catch (const Y&) {
    }
  }());
}

TEST(WhenAllTest, WhenAllReadyDoesNotRethrowExceptions) {
  struct X {};

  auto make_task = [](bool should_throw) -> coro::task<int> {
    if (should_throw) {
      throw X{};
    }

    co_return 123;
  };

  coro::sync_wait([&]() -> coro::task<> {
    try {
      auto [t0, t1] =
          co_await coro::when_all_ready(make_task(true), make_task(false));

      EXPECT_THROW(t0.result(), X);
      EXPECT_EQ(t1.result(), 123);
    } catch (...) {
      ADD_FAILURE() << "when_all_ready should not rethrow task exceptions";
    }
  }());
}

}  // namespace
