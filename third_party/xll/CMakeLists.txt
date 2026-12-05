# Vendored xlladdins/xll -- see README.md for provenance and local changes.
#
# This target is OFF by default and Windows-only. It is not yet wired into the
# add-in: NitroX.cpp is still XLL+ and cannot be built here at all. It exists so
# the backend behind runtime/nx_host.h can be developed and compiled before the
# 7,105-line _Impl port lands.
#
# Three facts this target encodes, all established by the 2026-09-21 build spike
# (RFC 001 "Risks"); each one silently breaks the build if dropped:
#
#   1. defines.c is C, not C++. It uses C99 designated array initializers
#      ([xlerr##a] = (b)) and says so in its own first comment.
#   2. UNICODE/_UNICODE are mandatory. Without them the XCHAR of XLOPER12 stays
#      narrow and register.h / addin.h fail to compile outright.
#   3. The x64 import library is the one under the SDK's x64 directory. The
#      32-bit one fails an x64 link with LNK4272.

if(NOT WIN32)
    return()
endif()

# Microsoft's XLCALL.H / XLCALL.CPP / XLCALL32.LIB are NOT vendored: the Excel
# XLL SDK redistribution terms cover them and a third party's copy does not
# grant us the right to ship them. Point this at your own SDK extraction.
# The compiled .xll is unaffected -- only the SDK sources are restricted.
set(NITROX_XLCALL_DIR "" CACHE PATH
    "Directory holding Microsoft's XLCALL.H, XLCALL.CPP and x64/XLCALL32.LIB \
from the Excel XLL SDK. Required to build the xll target; see \
third_party/xll/README.md for where to get it.")

if(NOT NITROX_XLCALL_DIR)
    message(FATAL_ERROR
        "NITROX_BUILD_XLL is ON but NITROX_XLCALL_DIR is not set.\n"
        "Microsoft's XLL SDK files are not redistributable and so are not "
        "vendored here. See third_party/xll/README.md.")
endif()

foreach(_f XLCALL.H XLCALL.CPP x64/XLCALL32.LIB)
    if(NOT EXISTS "${NITROX_XLCALL_DIR}/${_f}")
        message(FATAL_ERROR
            "NITROX_XLCALL_DIR does not contain ${_f} "
            "(looked in ${NITROX_XLCALL_DIR}).")
    endif()
endforeach()

# Reason: the root project() declares CXX only, and defines.c is C (fact 1
# below). enable_language() must run in the directory scope that needs it;
# doing it here rather than at the root keeps C off the build entirely unless
# this optional, Windows-only target is switched on.
enable_language(C)

add_library(xll STATIC
    xll/auto.cpp
    xll/debug.cpp
    xll/dllmain.cpp
    xll/error.cpp
    xll/defines.c
    "${NITROX_XLCALL_DIR}/XLCALL.CPP"
)

# Fact 1: one C file in an otherwise C++ target.
set_source_files_properties(xll/defines.c PROPERTIES LANGUAGE C)

target_include_directories(xll PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/xll"
    "${NITROX_XLCALL_DIR}"
)

# Fact 2: not optional -- the headers do not compile without it.
target_compile_definitions(xll PUBLIC UNICODE _UNICODE)

target_compile_features(xll PUBLIC cxx_std_20)

if(MSVC)
    # The spike built this clean at /W4 /permissive-; keep it that way so a
    # regression in the vendored copy is visible rather than absorbed.
    target_compile_options(xll PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:/permissive- /W4 /EHsc>
        /utf-8
    )
    if(NITROX_WARNINGS_AS_ERRORS)
        target_compile_options(xll PRIVATE /WX)
    endif()
endif()

# Fact 3: the x64 import library, not the one beside the headers.
target_link_libraries(xll PUBLIC
    "${NITROX_XLCALL_DIR}/x64/XLCALL32.LIB"
    Shlwapi.lib
    User32.lib
    Advapi32.lib
    Ole32.lib
    Oleaut32.lib
)
