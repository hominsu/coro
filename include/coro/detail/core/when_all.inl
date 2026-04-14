#ifndef CORO_CORE_WHEN_ALL_INL
#define CORO_CORE_WHEN_ALL_INL

#include <coroutine>
#include <tuple>
#include <type_traits>
#include <utility>

#include "coro/defs.h"
#include "coro/utils/latch.h"
#include "coro/utils/void_value.h"

namespace coro::_when_all {

template <typename... Tasks>
  requires(sizeof...(Tasks) > 0)
CORO_FUNC auto when_all_ready_awaitable<
    std::tuple<Tasks...>>::type::operator co_await() & noexcept {
  struct awaiter : awaiter_base<value_type> {
    using awaiter_base<value_type>::awaiter_base;

    value_type& await_resume() noexcept { return this->awaitable.tasks_; }
  };

  return awaiter{*this};
}

template <typename... Tasks>
  requires(sizeof...(Tasks) > 0)
CORO_FUNC auto when_all_ready_awaitable<
    std::tuple<Tasks...>>::type::operator co_await() && noexcept {
  struct awaiter : awaiter_base<value_type> {
    using awaiter_base<value_type>::awaiter_base;

    value_type&& await_resume() noexcept {
      return std::move(this->awaitable.tasks_);
    }
  };

  return awaiter{*this};
}

template <typename... Tasks>
  requires(sizeof...(Tasks) > 0)
CORO_FUNC bool when_all_ready_awaitable<std::tuple<Tasks...>>::type::try_await(
    const std::coroutine_handle<> awaiting_coroutine) noexcept {
  start_all_tasks(std::index_sequence_for<Tasks...>{});
  return latch_.try_await(awaiting_coroutine);
}

template <typename... Tasks>
  requires(sizeof...(Tasks) > 0)
template <std::size_t... Indexes>
CORO_FUNC void
when_all_ready_awaitable<std::tuple<Tasks...>>::type::start_all_tasks(
    std::index_sequence<Indexes...>) noexcept {
  (void(std::get<Indexes>(tasks_).start(latch_)), ...);
}

template <typename Container>
  requires std::ranges::sized_range<Container>
CORO_FUNC auto
    when_all_ready_awaitable<Container>::type::operator co_await() & noexcept {
  struct awaiter : awaiter_base<value_type> {
    using awaiter_base<value_type>::awaiter_base;

    value_type& await_resume() noexcept { return this->awaitable.tasks_; }
  };

  return awaiter{*this};
}

template <typename Container>
  requires std::ranges::sized_range<Container>
CORO_FUNC auto
    when_all_ready_awaitable<Container>::type::operator co_await() && noexcept {
  struct awaiter : awaiter_base<value_type> {
    using awaiter_base<value_type>::awaiter_base;

    value_type&& await_resume() noexcept {
      return std::move(this->awaitable.tasks_);
    }
  };

  return awaiter{*this};
}

template <typename Container>
  requires std::ranges::sized_range<Container>
CORO_FUNC bool when_all_ready_awaitable<Container>::type::try_await(
    const std::coroutine_handle<> awaiting_coroutine) noexcept {
  for (auto&& task : tasks_) {
    task.start(latch_);
  }

  return latch_.try_await(awaiting_coroutine);
}

template <typename T>
template <typename Promise>
  requires std::derived_from<Promise, promise_base<T, Promise>>
CORO_FUNC void final_awaiter<T>::await_suspend(
    std::coroutine_handle<Promise> coro) const noexcept {
  coro.promise().latch_->count_down();
}

template <typename T, typename Derived>
CORO_INLINE void promise_base<T, Derived>::start(utils::latch& latch) {
  latch_ = &latch;
  std::coroutine_handle<Derived>::from_promise(static_cast<Derived&>(*this))
      .resume();
}

template <typename T, typename Derived>
CORO_FUNC std::coroutine_handle<Derived>
promise_base<T, Derived>::get_return_object() noexcept {
  return std::coroutine_handle<Derived>::from_promise(
      static_cast<Derived&>(*this));
}

template <typename T, bool nothrow>
template <typename Value>
  requires std::convertible_to<Value, T> && std::constructible_from<T, Value>
CORO_FUNC final_awaiter<T> promise<T, nothrow>::yield_value(
    Value&& value) noexcept(nothrow ||
                            std::is_nothrow_constructible_v<T, Value>) {
  this->set_value(std::forward<Value>(value));
  return this->final_suspend();
}

template <typename T, bool nothrow>
CORO_INLINE decltype(auto) when_all_task<T, nothrow>::type::result() const& {
  return this->coro.promise().result();
}

template <typename T, bool nothrow>
CORO_INLINE decltype(auto) when_all_task<T, nothrow>::type::result() const&& {
  return std::move(this->coro.promise()).result();
}

template <typename T, bool nothrow>
CORO_INLINE decltype(auto) when_all_task<T, nothrow>::type::non_void_result()
    const& {
  if constexpr (std::is_same_v<void, T>) {
    this->result();
    return utils::void_value{};
  } else {
    return this->result();
  }
}

template <typename T, bool nothrow>
CORO_INLINE decltype(auto) when_all_task<T, nothrow>::type::non_void_result()
    const&& {
  if constexpr (std::is_same_v<void, T>) {
    std::move(*this).result();
    return utils::void_value{};
  } else {
    return std::move(*this).result();
  }
}

template <typename T, bool nothrow>
CORO_FUNC void when_all_task<T, nothrow>::type::start(
    utils::latch& latch) noexcept {
  this->coro.promise().start(latch);
}

}  // namespace coro::_when_all

#endif  // CORO_CORE_WHEN_ALL_INL
