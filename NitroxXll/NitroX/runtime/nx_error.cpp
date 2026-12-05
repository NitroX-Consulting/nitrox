// nx::current_error() -- the one place that knows how NitroX reports failure.
//
// Every one of the 160 generated adapters ends in NX_CATCH_ALL_TO(out), which
// is `catch (...) { out.fail(nx::current_error()); }`. This is the function
// that turns whatever was thrown into the string Excel shows. Without it, a
// library throw would unwind out of an extern "C" callback and into Excel,
// which is undefined behaviour and in practice a crash. (52 of the 160 old
// hand-written wrappers had no `try` at all, and none caught `const char*`,
// `std::exception` or `...`.)
//
// The list below is not speculative. It is what this library actually throws:
//
//   NitroX::Error every library throw (NX_Error.h). Caught before
//                 std::exception, which it derives from, so its message
//                 reaches Excel verbatim.
//   std::string   the library's old house style. Kept for anything that
//                 still throws one: tests, callers' own code.
//   const char*   the library threw a handful once. Caught explicitly because a const char*
//                 is NOT caught by `catch (const std::string&)` -- there is no
//                 implicit conversion during exception matching -- and it is
//                 not a std::exception either, so without this arm it would
//                 fall through to the unknown case and lose its message.
//   ap::ap_error  ALGLIB's own exception type (ap.h). Not derived from
//                 std::exception, so it needs its own arm too. Its msg is
//                 empty for the no-argument form, which make_assertion(bool)
//                 uses, so that case gets a name rather than an empty cell.
//   std::exception  anything from the standard library: std::bad_alloc from a
//                 large curve, std::out_of_range, and so on.
//
// Reason: the arms are ordered most-derived / most-specific first, because
// exception matching takes the first arm that can catch, not the best one.

#include "nx_host.h"

#include <exception>
#include <string>

#include "ap.h"
#include "NX_Error.h"

namespace nx {

std::string current_error()
{
	// Reason: `throw;` with no exception in flight calls std::terminate, which
	// would turn a misuse of this helper into a lost Excel session. The check
	// makes the misuse reportable instead.
	if (!std::current_exception()) {
		return "Error : nx::current_error() called with no exception in flight";
	}

	try {
		throw;
	}
	catch (const ChoiceFailed& e) {
		// The one exception the generated decode throws by name, and the only
		// arm here that is not about what the library throws. A choice group
		// is one Excel argument accepting several things -- a date or a tenor
		// code, say -- and this fires when the value matches none of them.
		// Without this arm it fell to catch(...) and the user was told
		// "unknown exception" about the one failure the layer understands
		// best. Found by the first test to drive a choice group end to end.
		return "Error : argument " + e.Group()
			 + " is not one of the things it accepts.";
	}
	catch (const NitroX::Error& e) {
		// Reason: must come before std::exception, which it derives from;
		// that arm prefixes "Error : ", and the library's messages already
		// carry their own "Error ..." lead, so Excel would show it twice.
		return e.what();
	}
	catch (const std::string& e) {
		return e;
	}
	catch (const char* e) {
		return e != nullptr ? std::string(e) : std::string("Error : null message");
	}
	catch (const ap::ap_error& e) {
		return e.msg.empty() ? std::string("Error : ALGLIB assertion failed") : e.msg;
	}
	catch (const std::exception& e) {
		return std::string("Error : ") + e.what();
	}
	catch (...) {
		return "Error : unknown exception";
	}
}

}  // namespace nx
