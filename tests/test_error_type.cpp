// NitroX::Error -- the one exception type the library throws.
//
// Three things are checked: the type itself (message, context, WithContext),
// that real library failures now arrive as NitroX::Error rather than the old
// std::string / const char*, and that a solver failure says which
// pillar it was solving for.
#include "nx_test.h"
#include "NX_Error.h"
#include "NX_Date.h"
#include "Matrix.h"

#include <stdexcept>
#include <string>
#include <vector>

using namespace NitroX;
using nxtest::Check;

namespace
{
	void MessageOnly()
	{
		nxtest::Section("A message with no context reads exactly as before");
		const Error e("Error in NxSwap::Pv : no pricer.");
		Check(std::string(e.what()) == "Error in NxSwap::Pv : no pricer.", "what() is the message verbatim");
		Check(e.Message() == "Error in NxSwap::Pv : no pricer.", "Message() is the message");
		Check(e.Context().empty(), "Context() is empty");
	}

	void WithContextArgument()
	{
		nxtest::Section("A context is appended in brackets and kept apart");
		const Error e("Error : NxOisIndex could not calibrate.", "USD-SOFR pillar 2031-03-17, quote 3.4500%");
		Check(std::string(e.what()) == "Error : NxOisIndex could not calibrate. [USD-SOFR pillar 2031-03-17, quote 3.4500%]",
			std::string("what() = message [context]: ") + e.what());
		Check(e.Message() == "Error : NxOisIndex could not calibrate.", "Message() excludes the context");
		Check(e.Context() == "USD-SOFR pillar 2031-03-17, quote 3.4500%", "Context() is the context");
	}

	void EmptyContextIsNoContext()
	{
		// Edge case: an empty context must not leave "[]" behind in the Excel cell.
		nxtest::Section("An empty context is the same as none");
		const Error e("Error : x.", "");
		Check(std::string(e.what()) == "Error : x.", "no trailing brackets");
		Check(std::string(e.WithContext("").what()) == "Error : x.", "WithContext(\"\") changes nothing");
	}

	void ContextAddedWhileUnwinding()
	{
		nxtest::Section("A caller can add the context the thrower did not know");
		std::string got;
		try
		{
			try { throw Error("Error : solver diverged.", "pillar 2030-01-02"); }
			catch(const Error & inner) { throw inner.WithContext("EUR-ESTR curve"); }
		}
		catch(const Error & outer) { got = outer.what(); }
		Check(got == "Error : solver diverged. [pillar 2030-01-02, EUR-ESTR curve]", "contexts chain innermost first: " + got);
	}

	void IsAStdException()
	{
		nxtest::Section("NitroX::Error is a std::runtime_error");
		bool caught = false;
		try { throw Error("Error : y."); }
		catch(const std::runtime_error & e) { caught = std::string(e.what()) == "Error : y."; }
		Check(caught, "catch(const std::runtime_error&) catches it with the message intact");
	}

	void LibraryThrowsIt()
	{
		nxtest::Section("Library failures arrive as NitroX::Error, not std::string");
		auto basis = nxtest::Catch([]{ Date::Coverage(Date(1,1,2026), Date(1,7,2026), "NOPE"); });
		Check(std::string(basis.kind) == "NitroX::Error", std::string("an unknown basis: ") + basis.kind);

		std::string mat;
		auto fra = nxtest::Catch([&]{ Date::GetFraInfo(Date(5,1,2026), "3x", mat); });
		Check(std::string(fra.kind) == "NitroX::Error", std::string("a malformed FRA code: ") + fra.kind);
	}

	void FormerCharPointerThrow()
	{
		// Failure case that used to be invisible: these threw `const char*`
		// and `catch(const std::string&)` never caught them.
		nxtest::Section("The former const char* throws are NitroX::Error too");
		auto o = nxtest::Catch([]{
			Matrix m(2, 3);
			std::vector<double> v(2, 1.0);
			std::vector<double> r = m * v;
			(void)r;
		});
		Check(std::string(o.kind) == "NitroX::Error", std::string("Matrix * vector of the wrong size: ") + o.kind);
		Check(o.what.find("Matrix Error") != std::string::npos, "and keeps its message: " + o.what);
	}
}

int main()
{
	nxtest::Run("MessageOnly", MessageOnly);
	nxtest::Run("WithContextArgument", WithContextArgument);
	nxtest::Run("EmptyContextIsNoContext", EmptyContextIsNoContext);
	nxtest::Run("ContextAddedWhileUnwinding", ContextAddedWhileUnwinding);
	nxtest::Run("IsAStdException", IsAStdException);
	nxtest::Run("LibraryThrowsIt", LibraryThrowsIt);
	nxtest::Run("FormerCharPointerThrow", FormerCharPointerThrow);
	return nxtest::Report("test_error_type");
}
