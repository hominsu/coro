#ifndef CORO_DETAIL_CORE_SHARED_TASK_INL
#define CORO_DETAIL_CORE_SHARED_TASK_INL

#include <atomic>
#include <concepts>
#include <coroutine>

#include "coro/defs.h"
#include "coro/utils/broken_promise.h"

namespace coro::_shared_task {

struct waiter_node {
  std::coroutine_handle<> continuation{nullptr};
  waiter_node* next{nullptr};
};

template <typename T>
template <typename Promise>
  requires std::derived_from<Promise, promise_base<T>>
CORO_FUNC void final_awaiter<T>::await_suspend(
    std::coroutine_handle<Promise> coro) noexcept {
  promise_base<T>& promise = coro.promise();
  void* const value_ready = &promise;  // indicates value is ready

  void* waiters =
      promise.waiters_.exchange(value_ready, std::memory_order_acq_rel);
  if (waiters != nullptr) {
    auto const* w = static_cast<waiter_node*>(waiters);
    do {
      waiter_node const* next = w->next;
      w->continuation.resume();
      w = next;
    } while (w != nullptr);
  }
}

template <typename T>
CORO_FUNC bool promise_base<T>::is_ready() const noexcept {
  return waiters_.load(std::memory_order_acquire) ==
         static_cast<void const*>(this);
}

template <typename T>
CORO_FUNC void promise_base<T>::add_ref() noexcept {
  ref_cnt_.fetch_add(1, std::memory_order_relaxed);
}

template <typename T>
CORO_FUNC bool promise_base<T>::try_detach() noexcept {
  return ref_cnt_.fetch_sub(1, std::memory_order_acq_rel) != 1;
}

template <typename T>
CORO_INLINE bool promise_base<T>::try_await(waiter_node* waiter,
                                            std::coroutine_handle<> h) {
  void const* const value_ready = this;
  void const* const not_started = &waiters_;

  void* old_waiters = waiters_.load(std::memory_order_acquire);
  if (constexpr void* const started_no_waiters = nullptr;
      old_waiters == not_started &&
      waiters_.compare_exchange_strong(old_waiters, started_no_waiters,
                                       std::memory_order_relaxed)) {
    h.resume();
    old_waiters = waiters_.load(std::memory_order_acquire);
  }

  do {
    if (old_waiters == value_ready) {
      return false;
    }

    waiter->next = static_cast<waiter_node*>(old_waiters);
  } while (!waiters_.compare_exchange_weak(old_waiters, waiter,
                                           std::memory_order_release,
                                           std::memory_order_acquire));

  return true;
}

template <typename T, bool nothrow>
CORO_FUNC shared_task<T, nothrow>::type
promise<T, nothrow>::get_return_object() noexcept {
  return shared_task{std::coroutine_handle<promise>::from_promise(*this)};
}

template <typename T, bool nothrow>
struct shared_task<T, nothrow>::type::awaiter_base {
  std::coroutine_handle<promise_type> coro;
  waiter_node waiter;

  explicit awaiter_base(std::coroutine_handle<promise_type> h) noexcept
      : coro(h) {}

  [[nodiscard]] bool await_ready() const noexcept {
    return !coro || coro.promise().is_ready();
  }

  bool await_suspend(const std::coroutine_handle<> h) noexcept {
    waiter.continuation = h;
    return coro.promise().try_await(&waiter, coro);
  }
};

template <typename T, bool nothrow>
CORO_FUNC shared_task<T, nothrow>::type::type(type&& rhs) noexcept
    : coro_(std::exchange(rhs.coro_, nullptr)) {}

template <typename T, bool nothrow>
CORO_FUNC shared_task<T, nothrow>::type::type(const type& lhs) noexcept
    : coro_(lhs.coro_) {
  if (coro_) {
    coro_.promise().add_ref();
  }
}

template <typename T, bool nothrow>
CORO_FUNC shared_task<T, nothrow>::type&
shared_task<T, nothrow>::type::operator=(type&& rhs) noexcept {
  if (this != std::addressof(rhs)) {
    if (coro_) {
      destroy();
    }
    coro_ = std::exchange(rhs.coro_, nullptr);
  }

  return *this;
}

template <typename T, bool nothrow>
CORO_FUNC shared_task<T, nothrow>::type&
shared_task<T, nothrow>::type::operator=(const type& lhs) noexcept {
  if (this != std::addressof(lhs)) {
    if (coro_ != lhs.coro_) {
      if (coro_) {
        destroy();
      }
      coro_ = lhs.coro_;
      if (coro_) {
        lhs.coro_.promise().add_ref();
      }
    }
  }

  return *this;
}

template <typename T, bool nothrow>
CORO_FUNC void shared_task<T, nothrow>::type::swap(type& lhs) noexcept {
  std::swap(coro_, lhs.coro_);
}

template <typename T, bool nothrow>
CORO_FUNC bool shared_task<T, nothrow>::type::is_ready() const noexcept {
  return !coro_ || coro_.promise().is_ready();
}

template <typename T, bool nothrow>
CORO_FUNC auto shared_task<T, nothrow>::type::when_ready() const noexcept {
  struct awaiter : awaiter_base {
    using awaiter_base::awaiter_base;

    constexpr void await_resume() const noexcept {}
  };

  return awaiter{coro_};
}

template <typename T, bool nothrow>
CORO_INLINE auto shared_task<T, nothrow>::type::operator co_await() const {
  struct awaiter : awaiter_base {
    using awaiter_base::awaiter_base;

    decltype(auto) await_resume() {
      if (!this->coro) {
        throw utils::broken_promise{};
      }
      return this->coro.promise().result();
    }
  };

  return awaiter{coro_};
}

template <typename T, bool nothrow>
CORO_FUNC void shared_task<T, nothrow>::type::destroy() noexcept {
  if (coro_) {
    if (!coro_.promise().try_detach()) {
      coro_.destroy();
    }
  }
}

}  // namespace coro::_shared_task

#endif  // CORO_DETAIL_CORE_SHARED_TASK_INL
