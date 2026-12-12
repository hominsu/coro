#ifndef CORO_CORE_WHEN_ALL_INL
#define CORO_CORE_WHEN_ALL_INL

#include <coroutine>
#include <cstddef>
#include <ranges>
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
    std::tuple<Tasks...>>::type::operator co_await() & noexcept
    CORO_LIFETIMEBOUND {
  struct awaiter : awaiter_base<value_type> {
    using awaiter_base<value_type>::awaiter_base;

    value_type& await_resume() noexcept { return this->awaitable.tasks_; }
  };

  return awaiter{*this};
}

template <typename... Tasks>
  requires(sizeof...(Tasks) > 0)
CORO_FUNC auto when_all_ready_awaitable<
    std::tuple<Tasks...>>::type::operator co_await() && noexcept
    CORO_LIFETIMEBOUND {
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
CORO_FUNC std::coroutine_handle<>
when_all_ready_awaitable<std::tuple<Tasks...>>::type::try_await(
    const std::coroutine_handle<> awaiting_coroutine) noexcept {
  latch_.set_awaiting_coroutine(awaiting_coroutine);

  [this]<std::size_t... Indices>(std::index_sequence<Indices...>) noexcept {
    (std::get<Indices>(tasks_).start(latch_), ...);
  }(std::make_index_sequence<sizeof...(Tasks) - 1>{});

  return std::get<sizeof...(Tasks) - 1>(tasks_).prepare(latch_);
}

template <std::ranges::sized_range Container>
CORO_FUNC auto
when_all_ready_awaitable<Container>::type::operator co_await() & noexcept
    CORO_LIFETIMEBOUND {
  struct awaiter : awaiter_base<value_type> {
    using awaiter_base<value_type>::awaiter_base;

    value_type& await_resume() noexcept { return this->awaitable.tasks_; }
  };

  return awaiter{*this};
}

template <std::ranges::sized_range Container>
CORO_FUNC auto
when_all_ready_awaitable<Container>::type::operator co_await() && noexcept
    CORO_LIFETIMEBOUND {
  struct awaiter : awaiter_base<value_type> {
    using awaiter_base<value_type>::awaiter_base;

    value_type&& await_resume() noexcept {
      return std::move(this->awaitable.tasks_);
    }
  };

  return awaiter{*this};
}

template <std::ranges::sized_range Container>
CORO_FUNC std::coroutine_handle<>
when_all_ready_awaitable<Container>::type::try_await(
    const std::coroutine_handle<> awaiting_coroutine) noexcept {
  const auto count = std::ranges::size(tasks_);
  if (count == 0) {
    return awaiting_coroutine;
  }

  latch_.set_awaiting_coroutine(awaiting_coroutine);

  auto remaining = count;
  for (auto&& task : tasks_) {
    if (--remaining == 0) {
      return task.prepare(latch_);
    }
    task.start(latch_);
  }

  CORO_ASSERT(false);
  std::unreachable();
}

template <typename T>
template <typename Promise>
  requires std::derived_from<Promise, promise_base<T, Promise>>
CORO_FUNC std::coroutine_handle<> final_awaiter<T>::await_suspend(
    std::coroutine_handle<Promise> coro) const noexcept {
  return coro.promise().latch_->count_down();
}

template <typename T, typename Derived>
CORO_INLINE std::coroutine_handle<Derived> promise_base<T, Derived>::prepare(
    utils::latch& latch) noexcept {
  latch_ = &latch;
  return get_return_object();
}

template <typename T, typename Derived>
CORO_INLINE void promise_base<T, Derived>::start(utils::latch& latch) noexcept {
  prepare(latch).resume();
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
CORO_INLINE final_awaiter<T> promise<T, nothrow>::yield_value(
    Value&& value) noexcept(nothrow ||
                            std::is_nothrow_constructible_v<T, Value>) {
  this->set_value(std::forward<Value>(value));
  return this->final_suspend();
}

template <typename T, bool nothrow>
CORO_INLINE decltype(auto) when_all_task<T, nothrow>::type::result() const& {
  return this->coro_.promise().result();
}

template <typename T, bool nothrow>
CORO_INLINE decltype(auto) when_all_task<T, nothrow>::type::result() const&& {
  return std::move(this->coro_.promise()).result();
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
  this->coro_.promise().start(latch);
}

template <typename T, bool nothrow>
CORO_FUNC std::coroutine_handle<> when_all_task<T, nothrow>::type::prepare(
    utils::latch& latch) noexcept {
  return this->coro_.promise().prepare(latch);
}

}  // namespace coro::_when_all

#endif  // CORO_CORE_WHEN_ALL_INL
