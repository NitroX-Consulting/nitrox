# The NitroX checks.
#
# Each file is a standalone executable using the assertion helpers in nx_test.h,
# registered with CTest so `ctest --test-dir build` runs the lot. They link the
# whole of nitrox_core rather than the two or three translation units they touch,
# which is the point: it means the tests are compiled against the library as it
# ships, and a link error in any part of it fails the test build.
#
# tests/build.sh builds the same set with nothing but a compiler, and stays for
# the case where CMake is not to hand. The two lists must not drift: a test that
# is in one and not the other is a test CI does not run.

# Globbed rather than listed, because tests/build.sh holds the other copy of
# this list and the two were already out of step once, between #6 and #7. The
# CONFIGURE_DEPENDS makes a new file reconfigure rather than be silently missed.
file(GLOB NITROX_TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/test_*.cpp")
# The step-1 profile builds only the tests of step-1 code (cmake/Step1.cmake).
if(NITROX_PROFILE STREQUAL "step1")
    set(_kept "")
    foreach(src IN LISTS NITROX_TEST_SOURCES)
        get_filename_component(_name "${src}" NAME_WE)
        if(_name IN_LIST NITROX_STEP1_TESTS)
            list(APPEND _kept "${src}")
        endif()
    endforeach()
    set(NITROX_TEST_SOURCES ${_kept})
endif()

foreach(src IN LISTS NITROX_TEST_SOURCES)
    get_filename_component(test "${src}" NAME_WE)
    add_executable(${test} "${src}")
    # Reason: linking the runtime into every test, not just the ones that use
    # it, keeps this loop uniform and matches why the tests link the whole of
    # nitrox_core -- a link error anywhere fails the test build.
    target_link_libraries(${test} PRIVATE nitrox_core nitrox_xllruntime nitrox_xlladapters)
    target_include_directories(${test} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    nitrox_set_warnings(${test})
    nitrox_set_sanitizers(${test})
    add_test(NAME ${test} COMMAND ${test})
endforeach()
