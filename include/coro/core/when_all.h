#ifndef CORO_CORE_WHEN_ALL_H
#define CORO_CORE_WHEN_ALL_H

#include <coroutine>
#include <functional>
#include <ranges>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "coro/type_traits.h"
#include "coro/utils/coro_holder.h"
#include "coro/utils/coro_result.h"
#include "coro/utils/latch.h"
#include "transform.h"

namespace coro {

namespace _when_all {

template <typename T>
concept awaitable_input =
    awaitable<std::unwrap_reference_t<std::remove_cvref_t<T>>&&>;

template <typename Container>
concept awaitable_range =
    std::ranges::range<Container> &&
    awaitable_input<std::ranges::range_value_t<Container>>;

template <typename T>
struct when_all_ready_awaitable final {
  class [[nodiscard]] type;
};

template <typename T>
struct awaiter_base {
  when_all_ready_awaitable<T>::type& awaitable;

  explicit awaiter_base(when_all_ready_awaitable<T>::type& awaitable) noexcept
      : awaitable(awaitable) {}

  bool await_ready() const noexcept { return awaitable.is_ready(); }

  std::coroutine_handle<> await_suspend(
      const std::coroutine_handle<> h) noexcept {
    return awaitable.try_await(h);
  }
};

template <>
class when_all_ready_awaitable<std::tuple<>>::type {
 public:
  constexpr type() noexcept = default;
  explicit constexpr type(const std::tuple<>&) noexcept {}

  constexpr bool await_ready() const noexcept { return true; }
  constexpr void await_suspend(std::coroutine_handle<>) const noexcept {}
  constexpr std::tuple<> await_resume() const noexcept { return {}; }
};

template <typename... Tasks>
  requires(sizeof...(Tasks) > 0)
struct when_all_ready_awaitable<std::tuple<Tasks...>> final {
  class [[nodiscard]] type {
    using value_type = std::tuple<Tasks...>;
    friend struct awaiter_base<value_type>;

   public:
    explicit type(Tasks&&... tasks) noexcept(
        (std::is_nothrow_move_constructible_v<Tasks> && ...))
        : latch_(sizeof...(Tasks)), tasks_(std::forward<Tasks>(tasks)...) {}

    explicit type(value_type&& tasks) noexcept(
        (std::is_nothrow_move_constructible_v<Tasks> && ...))
        : latch_(sizeof...(Tasks)), tasks_(std::forward<value_type>(tasks)) {}

    type(type&& rhs) noexcept
        : latch_(sizeof...(Tasks)),
          tasks_(std::forward<value_type>(rhs.tasks_)) {}

    auto operator co_await() & noexcept CORO_LIFETIMEBOUND;
    auto operator co_await() && noexcept CORO_LIFETIMEBOUND;

   private:
    bool is_ready() const noexcept { return latch_.is_ready(); }

    std::coroutine_handle<> try_await(
        std::coroutine_handle<> awaiting_coroutine) noexcept;

   private:
    utils::latch latch_;
    value_type tasks_;
  };
};

template <std::ranges::sized_range Container>
struct when_all_ready_awaitable<Container> final {
  class [[nodiscard]] type {
    using value_type = Container;
    friend struct awaiter_base<value_type>;

   public:
    explicit type(value_type&& tasks) noexcept
        : latch_(std::ranges::size(tasks)),
          tasks_(std::forward<value_type>(tasks)) {}

    type(type&& rhs) noexcept(std::is_nothrow_move_constructible_v<value_type>)
        : latch_(std::ranges::size(rhs.tasks_)),
          tasks_(std::move(rhs.tasks_)) {}

    type(const type&) = delete;
    type& operator=(const type&) = delete;

    auto operator co_await() & noexcept CORO_LIFETIMEBOUND;
    auto operator co_await() && noexcept CORO_LIFETIMEBOUND;

   private:
    bool is_ready() const noexcept { return latch_.is_ready(); }

    std::coroutine_handle<> try_await(
        std::coroutine_handle<> awaiting_coroutine) noexcept;

   private:
    utils::latch latch_;
    value_type tasks_;
  };
};

template <typename T, typename Derived>
class promise_base;

template <typename T>
struct final_awaiter {
  constexpr bool await_ready() const noexcept { return false; }
  constexpr void await_resume() const noexcept {}

  template <typename Promise>
    requires std::derived_from<Promise, promise_base<T, Promise>>
  std::coroutine_handle<> await_suspend(
      std::coroutine_handle<Promise> coro) const noexcept;
};

template <typename T, bool nothrow>
struct return_void {
  struct type : utils::result<T, nothrow>::type {
    void return_void() noexcept { CORO_ASSERT(false); }
  };
};

template <bool nothrow>
struct return_void<void, nothrow> {
  struct type : utils::result<void, nothrow>::type {
    void return_void() noexcept { this->set_value(); }
  };
};

template <typename T, typename Derived>
class promise_base {
  friend struct final_awaiter<T>;

 public:
  promise_base() noexcept {
    static_assert(std::derived_from<Derived, promise_base>,
                  "Derived must inherit from promise_base.");
  }

  constexpr std::suspend_always initial_suspend() const noexcept { return {}; }
  constexpr final_awaiter<T> final_suspend() const noexcept { return {}; }

  std::coroutine_handle<Derived> prepare(utils::latch& latch) noexcept;

  void start(utils::latch& latch) noexcept;

  std::coroutine_handle<Derived> get_return_object() noexcept;

 private:
  utils::latch* latch_{nullptr};
};

template <typename T, bool nothrow>
class promise final : public promise_base<T, promise<T, nothrow>>,
                      public return_void<T, nothrow>::type {
 public:
  template <typename Value = T>
    requires std::convertible_to<Value, T> && std::constructible_from<T, Value>
  final_awaiter<T> yield_value(Value&& value) noexcept(
      nothrow || std::is_nothrow_constructible_v<T, Value>);
};

template <bool nothrow>
class promise<void, nothrow> final
    : public promise_base<void, promise<void, nothrow>>,
      public return_void<void, nothrow>::type {};

template <typename T, bool nothrow>
struct when_all_task final {
  class [[nodiscard]] type;
};

template <typename T, bool nothrow>
class when_all_task<T, nothrow>::type final
    : public utils::coro_holder<promise<T, nothrow>> {
  template <typename>
  friend struct when_all_ready_awaitable;

 public:
  using value_type = T;
  using promise_type = promise<value_type, nothrow>;

  type() noexcept = default;
  type(std::coroutine_handle<promise_type> h) noexcept
      : utils::coro_holder<promise_type>(h) {}

  decltype(auto) result() const&;
  decltype(auto) result() const&&;

  decltype(auto) non_void_result() const&;
  decltype(auto) non_void_result() const&&;

 private:
  void start(utils::latch& latch) noexcept;

  std::coroutine_handle<> prepare(utils::latch& latch) noexcept;
};

}  // namespace _when_all

template <typename T = void>
using when_all_task = _when_all::when_all_task<T, false>::type;

template <typename T = void>
using nothrow_when_all_task = _when_all::when_all_task<T, true>::type;

template <typename T>
using when_all_ready_awaitable = _when_all::when_all_ready_awaitable<T>::type;

template <awaitable Awaitable, typename T = awaiter_result_t<Awaitable&&>>
when_all_task<T> make_when_all_task(Awaitable awaitable) {
  if constexpr (std::is_same_v<void, T>) {
    co_await std::move(awaitable);
  } else {
    co_yield co_await std::move(awaitable);
  }
}

template <typename Awaitable, typename T = awaiter_result_t<Awaitable&>>
  requires awaitable<Awaitable&>
when_all_task<T> make_when_all_task(
    std::reference_wrapper<Awaitable> awaitable) {
  if constexpr (std::is_same_v<void, T>) {
    co_await awaitable.get();
  } else {
    co_yield co_await awaitable.get();
  }
}

namespace _when_all {

template <typename T>
using task_for_t = decltype(make_when_all_task(std::declval<T>()));

}  // namespace _when_all

template <_when_all::awaitable_input... Awaitables>
auto when_all_ready(Awaitables&&... awaitables) {
  auto tasks = std::make_tuple(
      make_when_all_task(std::forward<Awaitables>(awaitables))...);

  return when_all_ready_awaitable<decltype(tasks)>(std::move(tasks));
}

template <_when_all::awaitable_range Container>
auto when_all_ready(Container awaitables) {
  using input_type = std::ranges::range_value_t<Container>;

  std::vector<_when_all::task_for_t<input_type>> tasks;
  if constexpr (std::ranges::sized_range<Container>) {
    tasks.reserve(std::ranges::size(awaitables));
  }

  for (auto&& awaitable : awaitables) {
    tasks.emplace_back(make_when_all_task(std::move(awaitable)));
  }

  return when_all_ready_awaitable<decltype(tasks)>(std::move(tasks));
}

template <_when_all::awaitable_input... Awaitables>
auto when_all(Awaitables&&... awaitables CORO_AWAIT_ELIDABLE_ARG) {
  return transform(
      []<typename Tuple>(Tuple&& task_tuple) {
        return std::apply(
            []<typename... Tasks>(Tasks&&... tasks) {
              return std::make_tuple(
                  std::forward<Tasks>(tasks).non_void_result()...);
            },
            std::forward<Tuple>(task_tuple));
      },
      when_all_ready(std::forward<Awaitables>(awaitables)...));
}

template <_when_all::awaitable_range Container>
auto when_all(Container awaitables) {
  return transform(
      [](auto&& tasks) {
        for (auto& task : tasks) {
          task.result();
        }
      },
      when_all_ready(std::move(awaitables)));
}

}  // namespace coro

#include "coro/detail/core/when_all.inl"

#endif  // CORO_CORE_WHEN_ALL_H
