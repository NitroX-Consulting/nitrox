// nx::current_error() -- the string every generated adapter will show Excel.
//
// These are the throw shapes this library actually produces, and each is worth
// a check because getting any of them wrong is invisible in normal use and
// shows up only as a wrong or empty cell at the worst moment.
//
// Note what is NOT asserted here: that the generated catch-all catches. That
// belongs to NX_CATCH_ALL_TO and cannot be exercised until a backend supplies
// Out<Abi>::fail. What is asserted is the part that is already decidable --
// the mapping from the thrown thing to the message.

#include "nx_test.h"

#include <exception>
#include <stdexcept>
#include <string>

#include "ap.h"
#include "nx_host.h"

namespace
{
	// Run `fn`, which is expected to throw, and return what current_error()
	// makes of it. Reason: current_error() uses `throw;`, so it is only
	// meaningful with an exception in flight -- the call has to happen inside
	// a catch block, which is what this wrapper is for.
	template<class F>
	std::string Caught(F fn)
	{
		try
		{
			fn();
		}
		catch(...)
		{
			return nx::current_error();
		}
		return "<did not throw>";
	}

	void ThrownString()
	{
		nxtest::Section("std::string -- the house style, 221 sites");
		const std::string msg = "Error : NxIborShape could not calibrate";
		nxtest::Check(Caught([&] { throw msg; }) == msg,
			"a thrown std::string comes back verbatim");
	}

	void ThrownNitroXError()
	{
		nxtest::Section("NitroX::Error -- every library throw since 2026-12");
		// Reason: it is a std::exception, and that arm prefixes "Error : ".
		// The library's messages carry their own lead, so the NitroX::Error
		// arm must come first or Excel shows "Error : Error : ...".
		const std::string msg = "Error : NxSwap has no pricer.";
		nxtest::Check(Caught([&] { throw NitroX::Error(msg); }) == msg,
			"a NitroX::Error comes back verbatim, not prefixed");
		nxtest::Check(Caught([&] { throw NitroX::Error(msg, "EUR 5Y"); }) == msg + " [EUR 5Y]",
			"and with its context");
	}

	void ThrownCharPointer()
	{
		nxtest::Section("const char* -- neither a std::string nor a std::exception");
		// Reason: this is the arm that is easy to leave out. A const char* is
		// not caught by catch(const std::string&) -- exception matching does no
		// conversions -- and it is not a std::exception either, so without its
		// own arm the message would be lost entirely. A few library sites do
		// throw const char*.
		nxtest::Check(Caught([] { throw "bare literal"; }) == "bare literal",
			"a thrown const char* keeps its message");
	}

	void ThrownApError()
	{
		nxtest::Section("ap_error -- ALGLIB, and not derived from std::exception");
		nxtest::Check(Caught([] { throw ap::ap_error("matrix is singular"); })
				== "matrix is singular",
			"ap_error with a message reports it");

		// make_assertion(bool) throws the no-argument form, whose msg is empty;
		// an empty string in the cell would say nothing at all.
		nxtest::Check(Caught([] { throw ap::ap_error(); })
				== "Error : ALGLIB assertion failed",
			"ap_error with no message still names itself");
	}

	void ThrownStdException()
	{
		nxtest::Section("std::exception -- bad_alloc, out_of_range and friends");
		const std::string got = Caught([] { throw std::out_of_range("bad index"); });
		nxtest::Check(got.find("bad index") != std::string::npos,
			"a std::exception reports what()");
	}

	void ThrownAnythingElse()
	{
		nxtest::Section("anything else");
		nxtest::Check(Caught([] { throw 42; }) == "Error : unknown exception",
			"an unrecognised throw still yields a message rather than escaping");
	}

	void ThrownChoiceFailed()
	{
		nxtest::Section("nx::ChoiceFailed -- thrown by the generated decode itself");
		// Reason: ChoiceFailed is not derived from std::exception, so without
		// its own arm it reached catch(...) and became "unknown exception" --
		// the least useful message for the one failure the layer can explain
		// precisely.
		const std::string msg = Caught([]{ throw nx::ChoiceFailed("IrOptionCalib"); });
		nxtest::Check(msg.find("IrOptionCalib") != std::string::npos,
			"the message names the group: " + msg);
		nxtest::Check(msg.find("unknown") == std::string::npos,
			"and is not the catch-all: " + msg);
	}

	void NothingInFlight()
	{
		nxtest::Section("no exception in flight");
		// Reason: `throw;` outside a catch calls std::terminate, which would
		// take the whole Excel session with it. Misuse must be reportable.
		nxtest::Check(nx::current_error()
				== "Error : nx::current_error() called with no exception in flight",
			"called with nothing in flight it reports that, rather than terminating");
	}
}

int main()
{
	nxtest::Run("ThrownString", ThrownString);
	nxtest::Run("ThrownNitroXError", ThrownNitroXError);
	nxtest::Run("ThrownCharPointer", ThrownCharPointer);
	nxtest::Run("ThrownApError", ThrownApError);
	nxtest::Run("ThrownStdException", ThrownStdException);
	nxtest::Run("ThrownAnythingElse", ThrownAnythingElse);
	nxtest::Run("ThrownChoiceFailed", ThrownChoiceFailed);
	nxtest::Run("NothingInFlight", NothingInFlight);

	return nxtest::Report("test_nx_error");
}
