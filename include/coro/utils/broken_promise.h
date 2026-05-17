#ifndef CORO_UTILS_BROKEN_PROMISE_H
#define CORO_UTILS_BROKEN_PROMISE_H

#include <stdexcept>

namespace coro::utils {

class broken_promise final : public std::logic_error {
 public:
  broken_promise() : std::logic_error("broken promise") {}
};

}  // namespace coro::utils

#endif  // CORO_UTILS_BROKEN_PROMISE_H
