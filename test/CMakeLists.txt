find_package(Threads REQUIRED)

file(GLOB TEST_SRC_FILES CONFIGURE_DEPENDS
        ${PROJECT_SOURCE_DIR}/test/*.cc
)

foreach (_test_file ${TEST_SRC_FILES})
    get_filename_component(_test_name ${_test_file} NAME_WE)

    add_executable(${_test_name}
            ${_test_file}
    )

    target_link_libraries(${_test_name} PRIVATE
            ${PROJECT_NAME}
            GTest::gtest_main
            Threads::Threads
    )

    add_test(${_test_name} ${_test_name})
    set_tests_properties(${_test_name} PROPERTIES TIMEOUT 5)
endforeach ()

set_tests_properties(shared_task_test PROPERTIES TIMEOUT 30)

add_test(NAME when_all_input_compile_test
        COMMAND ${CMAKE_COMMAND}
        -S ${CMAKE_CURRENT_SOURCE_DIR}/compile_contract
        -B ${CMAKE_CURRENT_BINARY_DIR}/compile_contract
        -DCORO_SOURCE_DIR=${PROJECT_SOURCE_DIR}
        -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
        "-DCMAKE_CXX_FLAGS=${CMAKE_CXX_FLAGS}"
        "-DCMAKE_EXE_LINKER_FLAGS=${CMAKE_EXE_LINKER_FLAGS}"
)
set_tests_properties(when_all_input_compile_test PROPERTIES TIMEOUT 60)

add_test(NAME rvalue_reference_task_compile_test
        COMMAND ${CMAKE_COMMAND}
        -S ${CMAKE_CURRENT_SOURCE_DIR}/rvalue_task_contract
        -B ${CMAKE_CURRENT_BINARY_DIR}/rvalue_task_contract
        -DCORO_SOURCE_DIR=${PROJECT_SOURCE_DIR}
        -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
        "-DCMAKE_CXX_FLAGS=${CMAKE_CXX_FLAGS}"
        "-DCMAKE_EXE_LINKER_FLAGS=${CMAKE_EXE_LINKER_FLAGS}"
)
set_tests_properties(rvalue_reference_task_compile_test PROPERTIES TIMEOUT 60)

if (CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    add_test(NAME dangling_contract_test
            COMMAND ${CMAKE_COMMAND}
            -S ${CMAKE_CURRENT_SOURCE_DIR}/dangling_contract
            -B ${CMAKE_CURRENT_BINARY_DIR}/dangling_contract
            -DCORO_SOURCE_DIR=${PROJECT_SOURCE_DIR}
            -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
            "-DCMAKE_CXX_FLAGS=${CMAKE_CXX_FLAGS}"
            "-DCMAKE_EXE_LINKER_FLAGS=${CMAKE_EXE_LINKER_FLAGS}"
    )
    set_tests_properties(dangling_contract_test PROPERTIES TIMEOUT 120)
endif ()
