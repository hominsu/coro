#include <concepts>
#include <coroutine>
#include <type_traits>
#include <utility>

#include <gtest/gtest.h>

#include "coro/type_traits.h"
#include "coro/utils/get_awaiter.h"

namespace test_types {

// Shared awaiter surface used by all awaiter test doubles.
struct awaiter_base {
  bool await_ready() const noexcept { return true; }
  void await_suspend(std::coroutine_handle<>) const noexcept {}
};

struct member_awaiter : awaiter_base {
  int await_resume() const noexcept { return 1; }
};

struct free_awaiter : awaiter_base {
  long await_resume() const noexcept { return 2L; }
};

struct direct_awaiter : awaiter_base {
  short await_resume() const noexcept { return 3; }
};

struct ref_awaiter : awaiter_base {
  int await_resume() const noexcept { return 7; }
};

struct member_awaitable {
  member_awaiter operator co_await() const noexcept { return {}; }
};

struct free_awaitable {};
free_awaiter operator co_await(free_awaitable) noexcept { return {}; }

struct dual_awaitable {
  member_awaiter operator co_await() const noexcept { return {}; }
};
free_awaiter operator co_await(dual_awaitable) noexcept { return {}; }

struct member_cvref_awaitable {
  member_awaiter operator co_await() & noexcept { return {}; }
  member_awaiter operator co_await() const & noexcept { return {}; }
  member_awaiter operator co_await() && noexcept { return {}; }
  member_awaiter operator co_await() const && noexcept { return {}; }
};

struct member_mut_only_awaitable {
  member_awaiter operator co_await() & noexcept { return {}; }
};

struct free_cvref_awaitable {};
free_awaiter operator co_await(free_cvref_awaitable &) noexcept { return {}; }
free_awaiter operator co_await(const free_cvref_awaitable &) noexcept {
  return {};
}
free_awaiter operator co_await(free_cvref_awaitable &&) noexcept { return {}; }
free_awaiter operator co_await(const free_cvref_awaitable &&) noexcept {
  return {};
}

struct free_mut_only_awaitable {};
free_awaiter operator co_await(free_mut_only_awaitable &) noexcept {
  return {};
}

struct member_ref_awaitable {
  ref_awaiter awaiter{};
  ref_awaiter &operator co_await() & noexcept { return awaiter; }
  ref_awaiter &&operator co_await() && noexcept { return std::move(awaiter); }
};

struct free_ref_awaitable {
  ref_awaiter awaiter{};
};
ref_awaiter &operator co_await(free_ref_awaitable &value) noexcept {
  return value.awaiter;
}
ref_awaiter &&operator co_await(free_ref_awaitable &&value) noexcept {
  return std::move(value.awaiter);
}

inline int global_result = 11;

struct ref_result_awaiter : awaiter_base {
  int &await_resume() const noexcept { return global_result; }
};

struct member_ref_result_awaitable {
  ref_result_awaiter operator co_await() const noexcept { return {}; }
};

struct free_ref_result_awaitable {};
ref_result_awaiter operator co_await(free_ref_result_awaitable) noexcept {
  return {};
}

struct member_throwing_awaitable {
  member_awaiter operator co_await() const { return {}; }
};

struct free_throwing_awaitable {};
free_awaiter operator co_await(free_throwing_awaitable) { return {}; }

struct non_awaitable {};

struct missing_await_ready {
  void await_suspend(std::coroutine_handle<>) const noexcept {}
  int await_resume() const noexcept { return 0; }
};

struct missing_await_suspend {
  bool await_ready() const noexcept { return true; }
  int await_resume() const noexcept { return 0; }
};

struct missing_await_resume {
  bool await_ready() const noexcept { return true; }
  void await_suspend(std::coroutine_handle<>) const noexcept {}
};

struct bad_ready_return {
  struct token {};

  token await_ready() const noexcept { return {}; }
  void await_suspend(std::coroutine_handle<>) const noexcept {}
  int await_resume() const noexcept { return 0; }
};

}  // namespace test_types

namespace compile_time_checks {

using namespace test_types;

template <typename T>
concept can_get_awaiter = requires {
  coro::utils::get_awaiter(std::declval<T>());
};

template <typename T>
concept noexcept_get_awaiter =
    can_get_awaiter<T> &&
    requires {
      { coro::utils::get_awaiter(std::declval<T>()) } noexcept;
    };

// Dispatch and awaitable constraints.
static_assert(std::same_as<coro::awaiter_t<dual_awaitable>, member_awaiter>);
static_assert(coro::is_awaitable<member_awaitable>);
static_assert(coro::is_awaitable<free_awaitable>);
static_assert(coro::is_awaitable<direct_awaiter &>);
static_assert(!coro::is_awaitable<non_awaitable>);

// cv/ref matrix for member, free and direct awaiters.
static_assert(coro::is_awaitable<member_cvref_awaitable>);
static_assert(coro::is_awaitable<member_cvref_awaitable &>);
static_assert(coro::is_awaitable<const member_cvref_awaitable &>);
static_assert(coro::is_awaitable<member_cvref_awaitable &&>);

static_assert(coro::is_awaitable<free_cvref_awaitable>);
static_assert(coro::is_awaitable<free_cvref_awaitable &>);
static_assert(coro::is_awaitable<const free_cvref_awaitable &>);
static_assert(coro::is_awaitable<free_cvref_awaitable &&>);

static_assert(coro::is_awaitable<direct_awaiter>);
static_assert(coro::is_awaitable<direct_awaiter &>);
static_assert(coro::is_awaitable<const direct_awaiter &>);
static_assert(coro::is_awaitable<direct_awaiter &&>);

static_assert(coro::is_awaitable<member_mut_only_awaitable &>);
static_assert(!coro::is_awaitable<const member_mut_only_awaitable &>);
static_assert(!coro::is_awaitable<member_mut_only_awaitable &&>);

static_assert(coro::is_awaitable<free_mut_only_awaitable &>);
static_assert(!coro::is_awaitable<const free_mut_only_awaitable &>);
static_assert(!coro::is_awaitable<free_mut_only_awaitable &&>);

// awaiter_t preserves value category and references.
static_assert(std::same_as<coro::awaiter_t<member_awaitable>, member_awaiter>);
static_assert(std::same_as<coro::awaiter_t<free_awaitable>, free_awaiter>);
static_assert(
    std::same_as<coro::awaiter_t<direct_awaiter &>, direct_awaiter &>);
static_assert(
    std::same_as<coro::awaiter_t<direct_awaiter &&>, direct_awaiter &&>);
static_assert(std::same_as<coro::awaiter_t<const direct_awaiter &>,
                           const direct_awaiter &>);
static_assert(
    std::same_as<coro::awaiter_t<member_ref_awaitable &>, ref_awaiter &>);
static_assert(
    std::same_as<coro::awaiter_t<member_ref_awaitable &&>, ref_awaiter &&>);
static_assert(std::same_as<coro::awaiter_t<free_ref_awaitable &>, ref_awaiter &>);
static_assert(
    std::same_as<coro::awaiter_t<free_ref_awaitable &&>, ref_awaiter &&>);

// awaiter_result_t tracks resume-result types.
static_assert(std::same_as<coro::awaiter_result_t<member_awaitable>, int>);
static_assert(std::same_as<coro::awaiter_result_t<free_awaitable>, long>);
static_assert(std::same_as<coro::awaiter_result_t<direct_awaiter &>, short>);
static_assert(
    std::same_as<coro::awaiter_result_t<member_ref_result_awaitable>, int &>);
static_assert(
    std::same_as<coro::awaiter_result_t<free_ref_result_awaitable>, int &>);

// get_awaiter callability and noexcept propagation.
static_assert(can_get_awaiter<member_awaitable>);
static_assert(can_get_awaiter<free_awaitable>);
static_assert(can_get_awaiter<direct_awaiter &>);
static_assert(can_get_awaiter<member_ref_awaitable &>);
static_assert(can_get_awaiter<member_ref_awaitable &&>);
static_assert(can_get_awaiter<free_ref_awaitable &>);
static_assert(can_get_awaiter<free_ref_awaitable &&>);
static_assert(!can_get_awaiter<non_awaitable &>);

static_assert(noexcept_get_awaiter<member_awaitable>);
static_assert(noexcept_get_awaiter<free_awaitable>);
static_assert(noexcept_get_awaiter<direct_awaiter &>);
static_assert(!noexcept_get_awaiter<member_throwing_awaitable>);
static_assert(!noexcept_get_awaiter<free_throwing_awaitable>);

// Invalid awaiter shapes are rejected.
static_assert(!can_get_awaiter<missing_await_ready &>);
static_assert(!can_get_awaiter<missing_await_suspend &>);
static_assert(!can_get_awaiter<missing_await_resume &>);
static_assert(!can_get_awaiter<bad_ready_return &>);
static_assert(!coro::is_awaitable<missing_await_ready &>);
static_assert(!coro::is_awaitable<missing_await_suspend &>);
static_assert(!coro::is_awaitable<missing_await_resume &>);
static_assert(!coro::is_awaitable<bad_ready_return &>);

}  // namespace compile_time_checks

namespace runtime_checks {

using namespace test_types;

TEST(GetAwaiterDispatchTest, ResolvesMemberOperatorCoAwait) {
  const member_awaitable awaitable{};
  auto awaiter = coro::utils::get_awaiter(awaitable);

  EXPECT_EQ(awaiter.await_resume(), 1);
}

TEST(GetAwaiterDispatchTest, ResolvesFreeOperatorCoAwait) {
  free_awaitable awaitable{};
  auto awaiter = coro::utils::get_awaiter(awaitable);

  EXPECT_EQ(awaiter.await_resume(), 2L);
}

TEST(GetAwaiterDispatchTest, PrefersMemberOverFreeOperatorCoAwait) {
  dual_awaitable awaitable{};
  auto awaiter = coro::utils::get_awaiter(awaitable);

  EXPECT_TRUE((std::is_same_v<decltype(awaiter), member_awaiter>));
  EXPECT_EQ(awaiter.await_resume(), 1);
}

TEST(GetAwaiterReferenceTest, ReturnsDirectAwaiterByLvalueReference) {
  direct_awaiter awaiter{};
  auto &&resolved = coro::utils::get_awaiter(awaiter);

  EXPECT_EQ(&resolved, &awaiter);
  EXPECT_EQ(resolved.await_resume(), 3);
}

TEST(GetAwaiterReferenceTest, ReturnsDirectAwaiterByRvalueReference) {
  auto &&resolved = coro::utils::get_awaiter(direct_awaiter{});

  EXPECT_TRUE((std::is_rvalue_reference_v<decltype(resolved)>));
  EXPECT_EQ(resolved.await_resume(), 3);
}

TEST(GetAwaiterReferenceTest, PreservesMemberReturnedLvalueReference) {
  member_ref_awaitable awaitable{};
  auto &&resolved = coro::utils::get_awaiter(awaitable);

  EXPECT_EQ(&resolved, &awaitable.awaiter);
  EXPECT_EQ(resolved.await_resume(), 7);
}

TEST(GetAwaiterReferenceTest, PreservesMemberReturnedRvalueReference) {
  member_ref_awaitable awaitable{};
  auto &&resolved = coro::utils::get_awaiter(std::move(awaitable));

  EXPECT_TRUE((std::is_rvalue_reference_v<decltype(resolved)>));
  EXPECT_EQ(&resolved, &awaitable.awaiter);
  EXPECT_EQ(resolved.await_resume(), 7);
}

TEST(GetAwaiterReferenceTest, PreservesFreeReturnedLvalueReference) {
  free_ref_awaitable awaitable{};
  auto &&resolved = coro::utils::get_awaiter(awaitable);

  EXPECT_EQ(&resolved, &awaitable.awaiter);
  EXPECT_EQ(resolved.await_resume(), 7);
}

TEST(GetAwaiterReferenceTest, PreservesFreeReturnedRvalueReference) {
  free_ref_awaitable awaitable{};
  auto &&resolved = coro::utils::get_awaiter(std::move(awaitable));

  EXPECT_TRUE((std::is_rvalue_reference_v<decltype(resolved)>));
  EXPECT_EQ(&resolved, &awaitable.awaiter);
  EXPECT_EQ(resolved.await_resume(), 7);
}

TEST(GetAwaiterNoexceptTest, SupportsThrowingMemberPathAtRuntime) {
  member_throwing_awaitable awaitable{};
  auto awaiter = coro::utils::get_awaiter(awaitable);

  EXPECT_EQ(awaiter.await_resume(), 1);
}

TEST(GetAwaiterNoexceptTest, SupportsThrowingFreePathAtRuntime) {
  free_throwing_awaitable awaitable{};
  auto awaiter = coro::utils::get_awaiter(awaitable);

  EXPECT_EQ(awaiter.await_resume(), 2L);
}

TEST(GetAwaiterResultTypeTest, MemberReferenceResumeResultIsStable) {
  member_ref_result_awaitable awaitable{};
  auto awaiter = coro::utils::get_awaiter(awaitable);
  int &result = awaiter.await_resume();

  EXPECT_EQ(&result, &global_result);
  EXPECT_EQ(result, global_result);
}

TEST(GetAwaiterResultTypeTest, FreeReferenceResumeResultIsStable) {
  free_ref_result_awaitable awaitable{};
  auto awaiter = coro::utils::get_awaiter(awaitable);
  int &result = awaiter.await_resume();

  EXPECT_EQ(&result, &global_result);
  EXPECT_EQ(result, global_result);
}

}  // namespace runtime_checks
