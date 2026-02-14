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

#endif  // CORO_DEFS_H
