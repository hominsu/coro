#include <gtest/gtest.h>

#include <barrier>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <thread>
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
  auto awaiter = when_all_task.operator co_await();
  EXPECT_FALSE(awaiter.await_ready());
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
        EXPECT_FALSE(awaiter.await_ready());

        event2.set();
        EXPECT_FALSE(awaiter.await_ready());
        EXPECT_FALSE(finished);

        event1.set();
        EXPECT_TRUE(awaiter.await_ready());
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

coro::task<std::size_t> when_all_chain(
    std::span<coro::async_manual_reset_event> gates) {
  co_await gates.front();
  if (gates.size() == 1) {
    co_return 1;
  }

  auto [depth] = co_await coro::when_all(when_all_chain(gates.subspan(1)));
  co_return depth + 1;
}

TEST(WhenAllTest, DeepCompletionChainsDoNotOverflowStack) {
  std::vector<coro::async_manual_reset_event> gates(100'000);
  auto chain = when_all_chain(gates);
  chain.get_handle().resume();

  for (std::size_t i = 0; i + 1 < gates.size(); ++i) {
    gates[i].set();
  }
  EXPECT_FALSE(chain.is_ready());

  gates.back().set();
  ASSERT_TRUE(chain.is_ready());
  EXPECT_EQ(coro::sync_wait(chain), gates.size());
}

coro::task<std::size_t> synchronous_when_all_chain(const std::size_t depth) {
  if (depth == 0) {
    co_return 0;
  }

  auto [inner] = co_await coro::when_all(synchronous_when_all_chain(depth - 1));
  co_return inner + 1;
}

TEST(WhenAllTest, DeepStartupAndCompletionChainsDoNotOverflowStack) {
  constexpr std::size_t depth = 100'000;
  EXPECT_EQ(coro::sync_wait(synchronous_when_all_chain(depth)), depth);
}

TEST(WhenAllTest, EmptyContainerAwaitReadyIsTrue) {
  auto ready = coro::when_all_ready(std::vector<coro::task<int>>{});
  EXPECT_TRUE(ready.operator co_await().await_ready());

  auto result =
      coro::sync_wait(coro::when_all_ready(std::vector<coro::task<>>{}));
  EXPECT_TRUE(result.empty());
}

TEST(WhenAllTest, ConcurrentCountDownCompletionsDoNotRace) {
  constexpr int child_count = 4;
  constexpr int rounds = 25;

  for (int round = 0; round < rounds; ++round) {
    std::vector<coro::async_manual_reset_event> gates(child_count);
    auto wait_for = [&gates](int i) -> coro::task<int> {
      co_await gates[i];
      co_return i;
    };

    std::vector<coro::task<int>> tasks;
    tasks.reserve(static_cast<std::size_t>(child_count));
    for (int i = 0; i < child_count; ++i) {
      tasks.push_back(wait_for(i));
    }

    int sum = 0;
    bool done = false;
    auto all = coro::when_all_ready(std::move(tasks));
    auto collect = [&]() -> coro::task<> {
      auto results = co_await std::move(all);
      for (auto& task : results) {
        sum += task.result();
      }
      done = true;
    };
    auto runner = collect();
    runner.get_handle().resume();

    std::barrier start(child_count);
    std::vector<std::thread> workers;
    workers.reserve(static_cast<std::size_t>(child_count));
    for (int i = 0; i < child_count; ++i) {
      workers.emplace_back([&gates, &start, i] {
        start.arrive_and_wait();
        gates[i].set();
      });
    }
    for (auto& worker : workers) {
      worker.join();
    }

    ASSERT_TRUE(done);
    EXPECT_EQ(sum, child_count * (child_count - 1) / 2);
  }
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

// cppcoro contract: values are owned, reference_wrapper explicitly borrows.
TYPED_TEST(WhenAllContractTest, RefBorrowsValueAndVoidTasks) {
  using int_task = TypeParam::template task_t<int>;
  using void_task = TypeParam::template task_t<>;
  int runs = 0;
  auto value = [&]() -> int_task {
    ++runs;
    co_return 42;
  };
  auto action = [&]() -> void_task {
    ++runs;
    co_return;
  };
  auto t = value();
  auto v = action();
  auto handle = t.get_handle();
  {
    auto all = coro::when_all_ready(std::ref(t), std::ref(v));
    EXPECT_EQ(runs, 0);
    auto& tasks = coro::sync_wait(all);
    static_assert(std::is_same_v<decltype(std::get<0>(tasks).result()), int&>);
    EXPECT_EQ(&std::get<0>(tasks).result(), &coro::sync_wait(t));
    EXPECT_EQ(std::get<0>(tasks).result(), 42);
    std::get<1>(tasks).result();
  }
  EXPECT_EQ(t.get_handle(), handle);
  auto [result, ignored] =
      coro::sync_wait(coro::when_all(std::ref(t), std::ref(v)));
  EXPECT_EQ(result, 42);
  EXPECT_EQ(runs, 2);
}

TYPED_TEST(WhenAllContractTest, RefVectorsPreserveOriginalTasks) {
  using int_task = TypeParam::template task_t<int>;
  using void_task = TypeParam::template task_t<>;
  auto make = []() -> int_task { co_return 42; };
  auto t = make();
  std::vector refs{std::ref(t)};
  auto all = coro::when_all_ready(refs);
  auto& results = coro::sync_wait(all);
  EXPECT_EQ(&results[0].result(), &coro::sync_wait(t));
  coro::sync_wait(coro::when_all(refs));
  int runs = 0;
  auto action = [&]() -> void_task {
    ++runs;
    co_return;
  };
  auto v = action();
  std::vector void_refs{std::ref(v)};
  coro::sync_wait(coro::when_all(void_refs));
  auto ready = coro::when_all_ready(void_refs);
  coro::sync_wait(ready)[0].result();
  EXPECT_EQ(runs, 1);
}

TYPED_TEST(WhenAllContractTest, OwnsMovedTasksAndMoveOnlyResults) {
  using task = TypeParam::template task_t<std::unique_ptr<int>>;
  auto make = []() -> task { co_return std::make_unique<int>(42); };
  auto t = make();
  auto all = coro::when_all(std::move(t));
  EXPECT_FALSE(t.get_handle());
  auto moved = std::move(all);
  auto [value] = coro::sync_wait(std::move(moved));
  ASSERT_TRUE(value);
  EXPECT_EQ(*value, 42);
}

TYPED_TEST(WhenAllContractTest,
           DestroyingUnstartedCombinationOwnsOrBorrowsFrame) {
  using task = TypeParam::template task_t<>;
  auto make = [](std::shared_ptr<int> token) -> task { co_return; };
  auto token = std::make_shared<int>(0);
  std::weak_ptr<int> lifetime = token;
  auto t = make(std::move(token));
  { auto borrowed = coro::when_all_ready(std::ref(t)); }
  EXPECT_FALSE(lifetime.expired());
  {
    auto owned = coro::when_all_ready(std::move(t));
    EXPECT_FALSE(t.get_handle());
    auto moved = std::move(owned);
    EXPECT_FALSE(lifetime.expired());
  }
  EXPECT_TRUE(lifetime.expired());
}

struct CategoryAwaitable {
  int value = 42;
  int* copies;
  int* moves;
  CategoryAwaitable(int& c, int& m) : copies(&c), moves(&m) {}
  CategoryAwaitable(const CategoryAwaitable& rhs)
      : value(rhs.value), copies(rhs.copies), moves(rhs.moves) {
    ++*copies;
  }
  CategoryAwaitable(CategoryAwaitable&& rhs) noexcept
      : value(rhs.value), copies(rhs.copies), moves(rhs.moves) {
    ++*moves;
  }
  template <typename T>
  struct Awaiter {
    T value;
    bool await_ready() const noexcept { return true; }
    void await_suspend(std::coroutine_handle<>) const noexcept {}
    T await_resume() const noexcept { return value; }
  };
  Awaiter<int&> operator co_await() & { return {value}; }
  Awaiter<long> operator co_await() && { return {value + 1L}; }
};

TEST(WhenAllTest, CopiesOrdinaryLvaluesButBorrowsExplicitReferences) {
  int copies = 0, moves = 0;
  CategoryAwaitable input(copies, moves);
  auto owned = coro::when_all_ready(input);
  EXPECT_EQ(copies, 1);
  auto& owned_tasks = coro::sync_wait(owned);
  static_assert(
      std::is_same_v<decltype(std::get<0>(owned_tasks).result()), long&>);
  EXPECT_EQ(std::get<0>(owned_tasks).result(), 43);
  copies = moves = 0;
  auto borrowed = coro::when_all_ready(std::ref(input));
  auto& borrowed_tasks = coro::sync_wait(borrowed);
  static_assert(
      std::is_same_v<decltype(std::get<0>(borrowed_tasks).result()), int&>);
  EXPECT_EQ(&std::get<0>(borrowed_tasks).result(), &input.value);
  auto [value] = coro::sync_wait(coro::when_all(std::ref(input)));
  EXPECT_EQ(value, 42);
  EXPECT_EQ(copies, 0);
  EXPECT_EQ(moves, 0);
}

TEST(WhenAllTest, RefCanBorrowImmovableAwaitable) {
  coro::async_manual_reset_event event;
  auto signal = [&]() -> coro::task<> {
    event.set();
    co_return;
  };
  auto all = coro::when_all_ready(std::ref(event), signal());
  auto& tasks = coro::sync_wait(all);
  std::get<0>(tasks).result();
  std::get<1>(tasks).result();
}

TEST(WhenAllTest, ConstRefPreservesConstAndResultIdentity) {
  auto make = []() -> coro::task<int> { co_return 42; };
  const auto t = make();
  auto all = coro::when_all_ready(std::cref(t));
  auto& tasks = coro::sync_wait(all);
  EXPECT_EQ(&std::get<0>(tasks).result(), &coro::sync_wait(t));
}

TYPED_TEST(WhenAllContractTest, ConstWrappersPreserveBorrowingAndConst) {
  using task = TypeParam::template task_t<int>;
  auto make = []() -> task { co_return 42; };
  auto t = make();
  const auto ct = make();
  const auto ref = std::ref(t);
  const auto cref = std::cref(ct);
  static_assert(
      std::is_same_v<decltype(coro::make_when_all_task(ref)),
                     coro::when_all_task<coro::awaiter_result_t<task&>>>);
  static_assert(
      std::is_same_v<decltype(coro::make_when_all_task(cref)),
                     coro::when_all_task<coro::awaiter_result_t<const task&>>>);

  auto handle = t.get_handle();
  auto all = coro::when_all_ready(ref, cref);
  auto& tasks = coro::sync_wait(all);
  EXPECT_EQ(&std::get<0>(tasks).result(), &coro::sync_wait(t));
  EXPECT_EQ(&std::get<1>(tasks).result(), &coro::sync_wait(ct));

  auto [value, const_value] = coro::sync_wait(coro::when_all(ref, cref));
  EXPECT_EQ(value, 42);
  EXPECT_EQ(const_value, 42);
  EXPECT_EQ(t.get_handle(), handle);
}

TYPED_TEST(WhenAllContractTest, BorrowedTaskCanSuspendAndResume) {
  using task = TypeParam::template task_t<int>;
  coro::async_manual_reset_event event;
  bool started = false, finished = false;
  auto make = [&]() -> task {
    started = true;
    co_await event;
    finished = true;
    co_return 42;
  };
  auto t = make();
  auto signal = [&]() -> coro::task<> {
    EXPECT_TRUE(started);
    EXPECT_FALSE(finished);
    event.set();
    co_return;
  };
  auto all = coro::when_all_ready(std::ref(t), signal());
  EXPECT_FALSE(started);
  auto& tasks = coro::sync_wait(all);
  EXPECT_TRUE(finished);
  EXPECT_EQ(std::get<0>(tasks).result(), 42);
  EXPECT_EQ(&std::get<0>(tasks).result(), &coro::sync_wait(t));
}

TEST(WhenAllTest,
     BorrowedExceptionsRemainInReadyResultAndPropagateFromWhenAll) {
  struct Failure {};
  auto make = []() -> coro::task<int> {
    throw Failure{};
    co_return 0;
  };
  auto t = make();
  auto all = coro::when_all_ready(std::ref(t));
  EXPECT_NO_THROW((void)coro::sync_wait(all));
  auto& tasks = coro::sync_wait(all);
  EXPECT_THROW(std::get<0>(tasks).result(), Failure);
  EXPECT_THROW((void)coro::sync_wait(coro::when_all(std::ref(t))), Failure);
}

}  // namespace
