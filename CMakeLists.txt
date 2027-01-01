cmake_minimum_required(VERSION 3.20)
project(CompeteLib LANGUAGES CXX)

string(COMPARE EQUAL "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_SOURCE_DIR}" COMPETELIB_IS_TOP_LEVEL)
option(COMPETELIB_BUILD_TESTS "Build CompeteLib unit tests" ${COMPETELIB_IS_TOP_LEVEL})
option(COMPETELIB_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

add_library(CompeteLib INTERFACE)
add_library(CompeteLib::CompeteLib ALIAS CompeteLib)
target_include_directories(CompeteLib INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

if (COMPETELIB_BUILD_TESTS)
    include(CTest)
    if (BUILD_TESTING)
        find_package(GTest REQUIRED)
        find_package(fmt REQUIRED)
        include(GoogleTest)

        set(COMPETELIB_ACL_DIR "" CACHE PATH "Path to the directory containing atcoder/")

        if (COMPETELIB_ACL_DIR)
            set(COMPETELIB_ACL_INCLUDE_DIR "${COMPETELIB_ACL_DIR}")
        else ()
            include(FetchContent)
            FetchContent_Declare(
                    ac_library
                    GIT_REPOSITORY https://github.com/atcoder/ac-library.git
                    GIT_TAG v1.6
                    GIT_SHALLOW TRUE
                    SOURCE_SUBDIR __no_cmakelists__
            )
            FetchContent_MakeAvailable(ac_library)
            set(COMPETELIB_ACL_INCLUDE_DIR "${ac_library_SOURCE_DIR}")
        endif ()

        function(competelib_configure_target target)
            target_link_libraries(${target} PRIVATE CompeteLib GTest::gtest_main)
            target_include_directories(${target} PRIVATE "${COMPETELIB_ACL_INCLUDE_DIR}")
            set_target_properties(${target} PROPERTIES
                    CXX_STANDARD 23
                    CXX_STANDARD_REQUIRED ON
                    CXX_EXTENSIONS ON
            )
            target_compile_options(${target} PRIVATE -Wall -Wextra)
            if (COMPETELIB_ENABLE_SANITIZERS)
                target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
                target_link_options(${target} PRIVATE -fsanitize=address,undefined)
            endif ()
            gtest_discover_tests(${target})
        endfunction()

        add_executable(test_core
                tests/test_typings.cpp
                tests/test_numerics.cpp
                tests/test_records.cpp
                tests/test_compare.cpp
                tests/test_algorithm.cpp
                tests/test_strings.cpp
                tests/test_vector.cpp
                tests/test_data_structure.cpp
                tests/test_graph.cpp
                tests/test_utils.cpp
        )
        target_link_libraries(test_core PRIVATE fmt::fmt)
        target_compile_definitions(test_core PRIVATE COMPETE_ATCODER)
        competelib_configure_target(test_core)

        add_executable(test_debug tests/test_debug.cpp)
        competelib_configure_target(test_debug)

        add_executable(test_meta_heuristics tests/test_meta_heuristics.cpp)
        target_link_libraries(test_meta_heuristics PRIVATE fmt::fmt)
        competelib_configure_target(test_meta_heuristics)

        add_executable(test_online_judge tests/test_online_judge.cpp)
        target_compile_definitions(test_online_judge PRIVATE ONLINE_JUDGE)
        competelib_configure_target(test_online_judge)

        add_executable(test_umbrella_compete tests/test_umbrella_compete.cpp)
        target_link_libraries(test_umbrella_compete PRIVATE fmt::fmt gmpxx gmp)
        competelib_configure_target(test_umbrella_compete)

        add_executable(test_umbrella_codeforces tests/test_umbrella_codeforces.cpp)
        target_link_libraries(test_umbrella_codeforces PRIVATE fmt::fmt gmpxx gmp)
        competelib_configure_target(test_umbrella_codeforces)

        add_executable(test_umbrella_all tests/test_umbrella_all.cpp)
        target_compile_definitions(test_umbrella_all PRIVATE ONLINE_JUDGE)
        target_link_libraries(test_umbrella_all PRIVATE gmpxx gmp)
        competelib_configure_target(test_umbrella_all)

        add_executable(test_umbrella_all_local tests/test_umbrella_all_local.cpp)
        target_link_libraries(test_umbrella_all_local PRIVATE fmt::fmt gmpxx gmp)
        competelib_configure_target(test_umbrella_all_local)
    endif ()
endif ()
