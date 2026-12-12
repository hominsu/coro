#ifndef CORO_DEFS_H
#define CORO_DEFS_H

#include <cassert>
#include <new>

#define CORO_ASSERT assert

static constexpr std::size_t kCachelineSize =
    std::hardware_destructive_interference_size;

#if defined(__has_cpp_attribute)
#if __has_cpp_attribute(no_unique_address)
#define CORO_NO_UNIQUE_ADDRESS [[no_unique_address]]
#elif __has_cpp_attribute(msvc::no_unique_address)
#define CORO_NO_UNIQUE_ADDRESS [[msvc::no_unique_address]]
#else
#define CORO_NO_UNIQUE_ADDRESS
#endif
#else
#define CORO_NO_UNIQUE_ADDRESS
#endif

#if defined(__clang__) && defined(__GNUC__)
#define CORO_COMPILER_CLANG
#elif defined(__GNUC__) || defined(__MINGW32__)
#define CORO_COMPILER_GCC
#elif defined(_MSC_VER)
#define CORO_COMPILER_MSVC
#else
#error "coro only support clang++, g++ and visual c++"
#endif

// inline/noinline
#if defined(CORO_COMPILER_CLANG)
#define CORO_INLINE __inline__ __attribute__((always_inline))
#define CORO_NOINLINE __attribute__((noinline))
#define CORO_FUNC __inline__ __attribute__((always_inline, nothrow, nodebug))
#elif defined(CORO_COMPILER_GCC)
#define CORO_INLINE __inline__ __attribute__((__always_inline__))
#define CORO_NOINLINE __attribute__((__noinline__))
#define CORO_FUNC \
  __inline__ __attribute__((__always_inline__, __nothrow__, __artificial__))
#elif defined(CORO_COMPILER_MSVC)
#define CORO_INLINE __forceinline
#define CORO_NOINLINE __declspec(noinline)
#define CORO_FUNC __forceinline __declspec(nothrow)
#endif

// attribute
#if defined(CORO_COMPILER_CLANG) || defined(CORO_COMPILER_GCC)
#define CORO_ATTR_VISIBILITY_HIDDEN __attribute__((__visibility__("hidden")))
#else
#define CORO_ATTR_VISIBILITY_HIDDEN
#endif

#define CORO_ERASE CORO_INLINE CORO_ATTR_VISIBILITY_HIDDEN
#define CORO_ERASE_NOINLINE CORO_NOINLINE CORO_ATTR_VISIBILITY_HIDDEN

#if defined(__has_cpp_attribute)
#if __has_cpp_attribute(clang::lifetimebound)
#define CORO_LIFETIMEBOUND [[clang::lifetimebound]]
#else
#define CORO_LIFETIMEBOUND
#endif
#if __has_cpp_attribute(clang::lifetime_capture_by)
#define CORO_LIFETIME_CAPTURE_BY(x) [[clang::lifetime_capture_by(x)]]
#else
#define CORO_LIFETIME_CAPTURE_BY(x)
#endif
#if __has_cpp_attribute(clang::lifetime_capture_by_this)
#define CORO_LIFETIME_CAPTURE_BY_THIS [[clang::lifetime_capture_by_this]]
#elif __has_cpp_attribute(clang::lifetime_capture_by)
#define CORO_LIFETIME_CAPTURE_BY_THIS [[clang::lifetime_capture_by(this)]]
#else
#define CORO_LIFETIME_CAPTURE_BY_THIS
#endif
#if __has_cpp_attribute(clang::coro_await_elidable)
#define CORO_AWAIT_ELIDABLE [[clang::coro_await_elidable]]
#else
#define CORO_AWAIT_ELIDABLE
#endif
#if __has_cpp_attribute(clang::coro_await_elidable_argument)
#define CORO_AWAIT_ELIDABLE_ARG [[clang::coro_await_elidable_argument]]
#else
#define CORO_AWAIT_ELIDABLE_ARG
#endif
#else
#define CORO_LIFETIMEBOUND
#define CORO_LIFETIME_CAPTURE_BY(x)
#define CORO_LIFETIME_CAPTURE_BY_THIS
#define CORO_AWAIT_ELIDABLE
#define CORO_AWAIT_ELIDABLE_ARG
#endif

#if defined(__GXX_RTTI) || defined(__cpp_rtti) || \
    (defined(_MSC_VER) && defined(_CPPRTTI))
#define CORO_HAS_RTTI 1
#else
#define CORO_HAS_RTTI 0
#endif

#endif  // CORO_DEFS_H
