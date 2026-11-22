# Clang 19 treats libstdc++ 14's std::forward_like as a builtin and then
# rejects that deduced return type. The same Clang implements
# __reference_converts_from_temporary, but __has_builtin is false, so
# libstdc++ hides std::reference_converts_from_temporary_v until the
# feature-test macro is defined. GCC 14 needs neither adjustment.
include(CheckCXXSourceCompiles)

set(_coro_saved_cxx_flags "${CMAKE_CXX_FLAGS}")
set(_coro_saved_exe_linker_flags "${CMAKE_EXE_LINKER_FLAGS}")
set(CMAKE_CXX_FLAGS "")
set(CMAKE_EXE_LINKER_FLAGS "")

set(CORO_STDLIB_CXX_FLAGS "")
set(CORO_STDLIB_DEFINITIONS "")

check_cxx_source_compiles("
#include <utility>
int main() {
  int value = 1;
  auto&& forwarded = std::forward_like<int&&>(value);
  return static_cast<int>(forwarded);
}
" CORO_FORWARD_LIKE_OK)
if (NOT CORO_FORWARD_LIKE_OK)
    set(CMAKE_REQUIRED_FLAGS "-fno-builtin-std-forward_like")
    check_cxx_source_compiles("
#include <utility>
int main() {
  int value = 1;
  auto&& forwarded = std::forward_like<int&&>(value);
  return static_cast<int>(forwarded);
}
" CORO_FORWARD_LIKE_NO_BUILTIN)
    unset(CMAKE_REQUIRED_FLAGS)
    if (NOT CORO_FORWARD_LIKE_NO_BUILTIN)
        message(FATAL_ERROR "std::forward_like is not usable")
    endif ()
    set(CORO_STDLIB_CXX_FLAGS "-fno-builtin-std-forward_like")
endif ()

set(CMAKE_REQUIRED_FLAGS "${CORO_STDLIB_CXX_FLAGS}")
check_cxx_source_compiles("
#include <type_traits>
int main() {
  return std::reference_converts_from_temporary_v<const int&, long>;
}
" CORO_HAS_REFERENCE_CONVERTS_FROM_TEMPORARY)
if (NOT CORO_HAS_REFERENCE_CONVERTS_FROM_TEMPORARY)
    set(CMAKE_REQUIRED_FLAGS
        "${CORO_STDLIB_CXX_FLAGS} -D__cpp_lib_reference_from_temporary=202202L")
    check_cxx_source_compiles("
#include <type_traits>
int main() {
  return std::reference_converts_from_temporary_v<const int&, long>;
}
" CORO_CAN_ENABLE_REFERENCE_FROM_TEMPORARY)
    unset(CMAKE_REQUIRED_FLAGS)
    if (NOT CORO_CAN_ENABLE_REFERENCE_FROM_TEMPORARY)
        message(FATAL_ERROR
            "std::reference_converts_from_temporary_v is not available")
    endif ()
    set(CORO_STDLIB_DEFINITIONS "__cpp_lib_reference_from_temporary=202202L")
else ()
    unset(CMAKE_REQUIRED_FLAGS)
endif ()

set(CMAKE_CXX_FLAGS "${_coro_saved_cxx_flags}")
set(CMAKE_EXE_LINKER_FLAGS "${_coro_saved_exe_linker_flags}")

set(CORO_STDLIB_PRELUDE "")
if (NOT CORO_STDLIB_DEFINITIONS STREQUAL "")
    set(CORO_STDLIB_PRELUDE "#define __cpp_lib_reference_from_temporary 202202L
")
endif ()

macro(coro_apply_stdlib_try_compile_flags)
    if (NOT CORO_STDLIB_CXX_FLAGS STREQUAL "")
        string(APPEND CMAKE_CXX_FLAGS " ${CORO_STDLIB_CXX_FLAGS}")
        list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES CMAKE_CXX_FLAGS)
    endif ()
endmacro()

function(coro_apply_stdlib_interface target)
    if (NOT CORO_STDLIB_CXX_FLAGS STREQUAL "")
        target_compile_options(${target} INTERFACE "${CORO_STDLIB_CXX_FLAGS}")
    endif ()
    if (NOT CORO_STDLIB_DEFINITIONS STREQUAL "")
        target_compile_definitions(${target} INTERFACE "${CORO_STDLIB_DEFINITIONS}")
    endif ()
endfunction()
