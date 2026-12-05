#ifndef __NX_TIMECOMPAT_H__
#define __NX_TIMECOMPAT_H__

#include <ctime>

// `localtime` is not reentrant, and the reentrant spellings disagree across
// platforms: MSVC has localtime_s(tm*, const time_t*), POSIX has
// localtime_r(const time_t*, tm*) -- the same two arguments in the opposite
// order. So an MSVC-style call compiles wherever a <time.h> provides the
// name and gives the wrong answer everywhere but Windows.
//
// This header is the one guarded helper for it. A file-local copy would let
// another caller fall back to bare `localtime`, which is non-reentrant and, on
// MSVC, a C4996 deprecation warning. NX_Date.cpp is its only caller today --
// the header exists so the next `localtime` has somewhere correct to go.
//
// std::chrono::current_zone() would be the C++20 answer, but the tzdb it needs
// is not yet shipped by every standard library this builds on.

namespace NitroX
{
	namespace TimeCompat
	{
		// Fills `out` with the local calendar time for `t`.
		// Returns false if the platform call failed; callers must check.
		inline bool LocalTime(std::tm & out, std::time_t t)
		{
#ifdef _MSC_VER
			return localtime_s(&out, &t) == 0;
#else
			return localtime_r(&t, &out) != nullptr;
#endif
		}
	}
}

#endif
