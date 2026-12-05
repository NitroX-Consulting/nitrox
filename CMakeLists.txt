# NitroX -- build for the portable part of the library.
#
# This builds `nitrox_core`, which is everything under CommonSources/, and the
# test suite. It does NOT build the legacy XLL+ add-in (NitroX.cpp still needs
# XLL+); the generated add-in on the vendored `xll` runtime is built when
# NITROX_BUILD_XLL is ON (see below).
#
# Layout:
#   nitrox_alglib   ALGLIB 1.2.1, vendored third-party, built with its own
#                   warnings quietened so nitrox_core's stay meaningful.
#   nitrox_core     the library, 67 translation units, C++20, warning-clean.
#   nitrox_tests    the checks in tests/, registered with CTest.
#
# Usage:
#   cmake -S . -B build && cmake --build build && ctest --test-dir build

cmake_minimum_required(VERSION 3.20)

project(nitrox
    VERSION 0.1.0
    DESCRIPTION "NitroX interest-rate curve and instrument library"
    LANGUAGES CXX)

# C++20 exactly, and no compiler extensions: the extensions are what let the
# MSVC-only constructs (since removed) compile in the first place.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "" FORCE)
endif()

option(NITROX_BUILD_TESTING "Build the NitroX test suite" ON)
option(NITROX_WARNINGS_AS_ERRORS "Promote the whole warning set to errors" OFF)

# The vendored xll runtime and the NitroX.xll add-in built on it. OFF by default
# and Windows-only: it needs Microsoft's XLL SDK, which is not redistributable
# and so is not in this repo (set NITROX_XLCALL_DIR). Leaving it off still
# builds and tests the library and the portable Excel layer. See
# third_party/xll/README.md.
option(NITROX_BUILD_XLL "Build the vendored xll runtime (Windows; needs NITROX_XLCALL_DIR)" OFF)

# Build profile. "full" builds everything; "step1" builds the first public
# release only (cmake/Step1.cmake): curves, swaps, inflation, portfolio risk and
# their add-in functions, with the step-1 generated layer (generated_step1/).
# The full profile's source lists live in cmake/Full.cmake. A source tree
# without that file (the public step-1 repository) defaults to step1.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Full.cmake")
    set(_nitrox_default_profile "full")
else()
    set(_nitrox_default_profile "step1")
endif()
set(NITROX_PROFILE "${_nitrox_default_profile}" CACHE STRING "Build profile: full or step1")
set_property(CACHE NITROX_PROFILE PROPERTY STRINGS full step1)
if(NOT NITROX_PROFILE MATCHES "^(full|step1)$")
    message(FATAL_ERROR "NITROX_PROFILE must be full or step1, not ${NITROX_PROFILE}")
endif()
# Each profile file sets NITROX_PROFILE_CORE_SOURCES (the library) and
# NITROX_PROFILE_ADAPTER_SOURCES (the Excel layer's adapters and bodies).
if(NITROX_PROFILE STREQUAL "step1")
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/Step1.cmake)
    set(NITROX_PROFILE_CORE_SOURCES ${NITROX_STEP1_CORE_SOURCES})
    set(NITROX_PROFILE_ADAPTER_SOURCES ${NITROX_STEP1_ADAPTER_SOURCES})
    set(NITROX_GENERATED_DIR "${CMAKE_CURRENT_SOURCE_DIR}/NitroxXll/NitroX/generated_step1")
else()
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Full.cmake")
        message(FATAL_ERROR "NITROX_PROFILE=full needs cmake/Full.cmake, which this source tree does not have")
    endif()
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/Full.cmake)
    set(NITROX_PROFILE_CORE_SOURCES ${NITROX_FULL_CORE_SOURCES})
    set(NITROX_PROFILE_ADAPTER_SOURCES ${NITROX_FULL_ADAPTER_SOURCES})
    set(NITROX_GENERATED_DIR "${CMAKE_CURRENT_SOURCE_DIR}/NitroxXll/NitroX/generated")
endif()

# Sanitizers. Several defects found in this library were undefined behaviour --
# the OIS shape reading iborCalBonds[-1], fixings[-1] indexed on an empty
# history, a default Date with every member uninitialised, a write past the
# notional array -- and ASan is what caught the arrangeMatCode stack overflow
# that tests/test_stringtools.cpp now guards.
#
# A clean run is NOT evidence the library is clean: defects of that kind lived
# in curve and swap code that the suite barely reaches. It is evidence that what we
# do test is clean, which is worth keeping true.
set(NITROX_SANITIZE "" CACHE STRING
    "Sanitizers to build with, e.g. address,undefined. Empty for none.")

# ---------------------------------------------------------------------------
# Warning policy
# ---------------------------------------------------------------------------
#
# The library builds clean at -Wall -Wextra apart from five categories that are
# suppressed deliberately. Each one is bulk noise from a habit rather than a set
# of individual defects, each has the finding that closes it, and each should be
# deleted from this list rather than grown:
#
#   unused-parameter      917 -- interface stubs that ignore arguments they are
#                                obliged to declare. Goes away once the
#                                Pv/CalcPv signatures are reshaped.
#   overloaded-virtual    167 -- Pv/CalcPv overloads hiding base-class names.
#                                A real API trap, fixed by the same reshape.
#   ignored-qualifiers     93 -- `const double f()` return types.
#   unused-variable        50 -- dead locals.
#   unused-private-field    4 -- fields written and never read (NxTrade::mAmount,
#                                NxFutOptReg::fut and two in the inflation index).
#                                They are meaningful domain state with no reader
#                                yet, so they are kept, not deleted.
#
# Everything else is on, and the diagnostics that have caught real defects in
# this codebase are errors. -Werror=uninitialized matters most: it would have
# caught an uninitialised SABR term at zero vol-of-vol and an uninitialised
# fixing index, both of which had to be fixed before it could be turned on.
set(NITROX_WARN_GNU
    -Wall -Wextra
    -Wno-unused-parameter
    -Wno-overloaded-virtual
    -Wno-ignored-qualifiers
    -Wno-unused-variable
    -Wno-unused-private-field
    -Werror=uninitialized
    -Werror=return-type
    -Werror=array-bounds)

# gcc has no -Wunused-private-field or -Woverloaded-virtual in the clang sense,
# and warns about unknown -Wno-* options only when something else fails, which
# makes them awkward to share. Filter to what each compiler actually knows.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU")
    list(REMOVE_ITEM NITROX_WARN_GNU -Wno-unused-private-field)
    list(APPEND NITROX_WARN_GNU
        -Wno-maybe-uninitialized   # gcc's speculative variant; the definite one is an error above
        -Werror=infinite-recursion)
endif()

# /permissive- is implied by /std:c++20 for new projects, but say it, because it
# is what rejects the extra qualification and the temporary-to-non-const-ref
# binding this phase removed.
#
# The /wd list calibrates /W4 to roughly what -Wall -Wextra reports, so the three
# compilers are held to a comparable standard rather than MSVC to a stricter one.
# C4244 and C4267 are the narrowing-conversion warnings; clang and gcc only
# produce those under -Wconversion, which is not in -Wall -Wextra and which this
# codebase would light up like a christmas tree.
#
# Measured 2026-09-21 on the first MSVC builds this tree has ever had, both x64 /
# Ninja / RelWithDebInfo, at bare /W4. Every code is a category clang and gcc
# decline to report under -Wall -Wextra:
#
#                                                    19.29    19.51
#   C4100  unreferenced formal parameter               784      979   == -Wno-unused-parameter (917)
#   C4267  size_t to a smaller type                    378      381   -- -Wconversion only
#   C4458  declaration hides class member               89       89   -- -Wshadow only
#   C4189  local assigned but not used                  37       37   == -Wno-unused-variable (50)
#   C4456  declaration hides previous local             13       13   -- -Wshadow only
#   C4702  unreachable code                              5        5   -- -Wunreachable-code only
#   C4706  assignment within a conditional               4        -   -- double-parenthesised already,
#                                                                        which is what -Wparentheses asks for
#   C4244  narrowing conversion                          1        1   -- LoanTrigger.cpp:824
#   C4701  POTENTIALLY uninitialised local               1        1   == -Wno-maybe-uninitialized
#                                                     -----    -----
#                                                     1,313    1,506
#
# 19.29 is cl 19.29.30154 (VS2019 Build Tools 14.29); 19.51 is cl 19.51.36257
# (VS2026 Community 18.10.1). CI's windows-latest is cl 19.51.36256, a patch off
# the latter, so the range 19.29 to 19.51 covers the runner rather than merely
# bracketing it, and the newer compiler introduces no code the older one does not
# report. C4706 is kept although 19.51 no longer raises it: 19.29 does, and
# dropping it would break the older compiler for no gain.
#
# Two notes, because the numbers are not as stable as they look:
#
#  - C4702 is reported 5 times at bare /W4 but 58 times once the bulk categories
#    above are suppressed, 52 of them the `throw; return res;` tails of the dead
#    Instrument scaffolding (since deleted, so this count is historical).
#    cl appears to stop reporting once a TU is
#    noisy enough, so every bare-/W4 count in the table is a lower bound, not a
#    total. The gate that means anything is a build with this list applied
#    reporting zero, which is what both compilers above do.
#  - C4701 is the *potentially*-uninitialised variant, the exact analogue of
#    gcc's -Wmaybe-uninitialized, which NITROX_WARN_GNU turns off as speculative.
#    It is suppressed here for the same reason and for symmetry. Its one site,
#    `futMM` in Date::GetFutureCode, was a switch over a month with no default
#    arm; it is fixed (the arm throws), so the
#    suppression now guards nothing known and stays only for the symmetry.
#
# C4996 is deliberately NOT on this list: its single site was a real
# portability gap (a bare `localtime`) and it was fixed
# rather than suppressed. Nothing reaches it today, but the exclusion stands so
# the next such call is caught.
set(NITROX_WARN_MSVC
    /permissive-
    /W4
    /EHsc
    /wd4100      # unreferenced formal parameter          == unused-parameter
    /wd4189      # local initialised but not referenced   == unused-variable
    /wd4456      # declaration hides previous local       -- -Wshadow only
    /wd4458      # declaration hides class member         -- -Wshadow only
    /wd4244      # conversion, possible loss of data      -- see above
    /wd4267      # size_t to a smaller type              -- see above
    /wd4701      # POTENTIALLY uninitialised local        == -Wno-maybe-uninitialized
    /wd4702      # unreachable code                       -- -Wunreachable-code only
    /wd4706      # assignment within a conditional        -- parenthesised on purpose
    /we4700      # uninitialised local used              == -Werror=uninitialized
    /we4715)     # not all control paths return a value  == -Werror=return-type

# Sanitizer flags go on the compile AND the link line, which is why this is a
# function rather than a bare add_compile_options.
function(nitrox_set_sanitizers target)
    if(NITROX_SANITIZE STREQUAL "")
        return()
    endif()
    if(MSVC)
        # MSVC has /fsanitize=address only, and no UBSan.
        target_compile_options(${target} PRIVATE /fsanitize=address)
    else()
        target_compile_options(${target} PRIVATE
            -fsanitize=${NITROX_SANITIZE} -fno-omit-frame-pointer -g)
        target_link_options(${target} PRIVATE -fsanitize=${NITROX_SANITIZE})
    endif()
endfunction()

function(nitrox_set_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE ${NITROX_WARN_MSVC})
    else()
        target_compile_options(${target} PRIVATE ${NITROX_WARN_GNU})
    endif()
    if(NITROX_WARNINGS_AS_ERRORS)
        target_compile_options(${target} PRIVATE $<IF:$<BOOL:${MSVC}>,/WX,-Werror>)
    endif()
endfunction()

# ---------------------------------------------------------------------------
# nitrox_alglib -- vendored third-party (ALGLIB 1.2.1, BSD-3)
# ---------------------------------------------------------------------------
#
# Only `rmatrixinverse` is actually used, by SquareMatrix::invert() for dim > 3.
# THIRD_PARTY.md notes that dropping it for a small
# LU solve would remove the dependency altogether.
add_library(nitrox_alglib OBJECT
    CommonSources/Implementation/ap.cpp
    CommonSources/Implementation/inv.cpp
    CommonSources/Implementation/lu.cpp
    CommonSources/Implementation/trinverse.cpp)

target_include_directories(nitrox_alglib PUBLIC CommonSources/Implementation)

# Not our code, so not our warnings -- it has its own null-pointer-subtraction
# and sign-compare noise. Kept separate so nitrox_core can stay clean.
if(MSVC)
    target_compile_options(nitrox_alglib PRIVATE /W0)
else()
    target_compile_options(nitrox_alglib PRIVATE -w)
endif()

set_target_properties(nitrox_alglib PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Reason: these objects are folded into nitrox_core, and MSVC's ASan refuses to
# link instrumented and uninstrumented STL users together (LNK2038 on
# annotate_string/annotate_vector), so without this no MSVC ASan build links.
nitrox_set_sanitizers(nitrox_alglib)

# ---------------------------------------------------------------------------
# nitrox_core
# ---------------------------------------------------------------------------
set(NITROX_CORE_SOURCES ${NITROX_PROFILE_CORE_SOURCES} $<TARGET_OBJECTS:nitrox_alglib>)
add_library(nitrox_core STATIC ${NITROX_CORE_SOURCES})

# Api/ and Implementation/ are both PUBLIC on purpose: 29 headers in Api/ include
# a header that only exists in Implementation/, so the two are not a layering
# boundary today.
target_include_directories(nitrox_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/CommonSources/Api
    ${CMAKE_CURRENT_SOURCE_DIR}/CommonSources/Implementation)

nitrox_set_warnings(nitrox_core)
nitrox_set_sanitizers(nitrox_core)
set_target_properties(nitrox_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
# The portable part of the Excel-layer runtime.
#
# nx_host.h is declarations only and deliberately compiles without Excel or the
# SDK -- without NX_HAS_EXCEL the two ABIs are `const void*`. That is what lets
# the generated layer, and this, be built and tested on clang and gcc as well as
# MSVC. Only the backend that actually talks to Excel is Windows-only.
add_library(nitrox_xllruntime STATIC
    NitroxXll/NitroX/runtime/nx_error.cpp
    NitroxXll/NitroX/runtime/nx_value.cpp
    NitroxXll/NitroX/runtime/nx_bounds.cpp
    NitroxXll/NitroX/runtime/nx_host_portable.cpp
)
target_include_directories(nitrox_xllruntime PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/NitroxXll/NitroX/runtime"
    "${NITROX_GENERATED_DIR}"
)
target_link_libraries(nitrox_xllruntime PUBLIC nitrox_core)
nitrox_set_warnings(nitrox_xllruntime)
nitrox_set_sanitizers(nitrox_xllruntime)

# The Excel layer itself: the generated adapters plus the bodies they call,
# from the profile file (cmake/Step1.cmake or cmake/Full.cmake).
#
# The adapter + body source list is named because it is compiled TWICE: once
# against the portable backend for the test suite, and once against the Excel
# backend for the .xll. `Abi::Oper` is a different type in the two builds, so
# one set of objects cannot serve both.
set(NITROX_XLL_ADAPTER_SOURCES ${NITROX_PROFILE_ADAPTER_SOURCES})
add_library(nitrox_xlladapters STATIC ${NITROX_XLL_ADAPTER_SOURCES})
target_link_libraries(nitrox_xlladapters PUBLIC nitrox_xllruntime nitrox_core)
target_include_directories(nitrox_xlladapters PUBLIC
    "${NITROX_GENERATED_DIR}"
)
nitrox_set_warnings(nitrox_xlladapters)
nitrox_set_sanitizers(nitrox_xlladapters)

if(NITROX_BUILD_XLL)
    add_subdirectory(third_party/xll)

    # -----------------------------------------------------------------------
    # NitroX.xll -- the add-in Excel actually loads
    # -----------------------------------------------------------------------
    #
    # First cut, and deliberately thin. None of the 160 generated adapters is
    # here: an adapter translation unit calls In/Out, and the backend that
    # defines them against real XLOPERs (nx_host_xll.cpp) is the next step. So
    # this links the vendored xll runtime and the generated registration table
    # and nothing else, which is enough to prove the parts that are not the
    # backend -- that CMake emits a loadable 64-bit .xll, that Excel finds
    # xlAutoOpen, that registration succeeds, and that a cell gets a value.
    #
    # -----------------------------------------------------------------------
    # The Excel backend, and the adapters compiled against it
    # -----------------------------------------------------------------------
    #
    # `NX_HAS_EXCEL` is what switches nx_host.h from the portable cell type to
    # the real XLOPERs in nx_abi_excel.h. It is PUBLIC because it changes the
    # meaning of `Abi::Oper` in every header that sees it -- an adapter compiled
    # without it and a backend compiled with it would agree at link time and
    # disagree about what a pointer points at, which is the one mistake this
    # layer is least able to survive.
    #
    # nx_error / nx_value / nx_bounds are compiled into this target rather than
    # shared with nitrox_xllruntime. They are backend-neutral today, but sharing
    # one set of objects between a build that defines NX_HAS_EXCEL and one that
    # does not is an ODR trap for the sake of three small translation units.
    add_library(nitrox_xllexcel STATIC
        NitroxXll/NitroX/runtime/nx_error.cpp
        NitroxXll/NitroX/runtime/nx_value.cpp
        NitroxXll/NitroX/runtime/nx_bounds.cpp
        NitroxXll/NitroX/xll/nx_host_xll.cpp
    )
    target_compile_definitions(nitrox_xllexcel PUBLIC NX_HAS_EXCEL)
    target_include_directories(nitrox_xllexcel PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/NitroxXll/NitroX/runtime"
        "${NITROX_GENERATED_DIR}"
    )
    target_link_libraries(nitrox_xllexcel PUBLIC xll nitrox_core)
    nitrox_set_warnings(nitrox_xllexcel)

    # The same 160 adapters and 160 bodies as nitrox_xlladapters, compiled a
    # second time against the Excel ABI. See NITROX_XLL_ADAPTER_SOURCES.
    add_library(nitrox_xlladapters_excel STATIC ${NITROX_XLL_ADAPTER_SOURCES})
    target_link_libraries(nitrox_xlladapters_excel PUBLIC nitrox_xllexcel)
    nitrox_set_warnings(nitrox_xlladapters_excel)

    # Reason: nx_registrations.gen.cpp is NOT listed here. It is already in
    # NITROX_XLL_ADAPTER_SOURCES, and with /WHOLEARCHIVE below both copies reach
    # the linker -- which is LNK2005 on the table, not a silent duplicate.
    add_library(nitrox_xll SHARED
        NitroxXll/NitroX/xll/nx_xll_main.cpp
    )
    target_link_libraries(nitrox_xll PRIVATE nitrox_xlladapters_excel)

    # Reason: without /WHOLEARCHIVE the add-in exports nothing but its own
    # diagnostics, and every one of the 160 registrations is refused by Excel.
    #
    # A linker pulls an object out of a static library only when something
    # already being linked refers to a symbol in it. Nothing does: the 320
    # adapter entry points exist to be found by name through the DLL export
    # table, by Excel, at run time. So the objects are dropped, their
    # __declspec(dllexport) never happens, and the failure surfaces a long way
    # from its cause -- xlfRegister returns xltypeErr for every function, which
    # reads like a bad type string rather than a missing symbol.
    #
    # Measured: 15 exports before this line, 335 after.
    target_link_options(nitrox_xll PRIVATE
        "/WHOLEARCHIVE:$<TARGET_FILE:nitrox_xlladapters_excel>")

    # Excel loads "NitroX.xll", not "nitrox_xll.dll". Both halves matter: the
    # extension is how Excel's add-in manager recognises it at all, and the
    # capitalised stem is the name every existing workbook's formulas were
    # written against.
    set_target_properties(nitrox_xll PROPERTIES
        OUTPUT_NAME "NitroX"
        PREFIX ""
        SUFFIX ".xll")

    target_include_directories(nitrox_xll PRIVATE
        "${NITROX_GENERATED_DIR}")

    # xll carries UNICODE/_UNICODE and the XLCALL include path as PUBLIC usage
    # requirements, so linking it is enough -- see third_party/xll/CMakeLists.txt
    # for why those are not optional.
    target_link_libraries(nitrox_xll PRIVATE xll)

    nitrox_set_warnings(nitrox_xll)
endif()

if(NITROX_BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()
