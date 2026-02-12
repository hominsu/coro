set_property(DIRECTORY APPEND PROPERTY COMPILE_OPTIONS -w)

set(gtest_build_tests OFF CACHE BOOL "" FORCE)
set(gtest_build_samples OFF CACHE BOOL "" FORCE)
add_subdirectory(googletest EXCLUDE_FROM_ALL)