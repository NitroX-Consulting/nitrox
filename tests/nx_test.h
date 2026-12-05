// Minimal assertion helpers for the NitroX tests.
//
// There is no test framework in this repo and nothing that could pull one in
// portably, so this is deliberately tiny: it has to compile with nothing but a
// C++20 compiler and the CommonSources headers.
//
// Three things beyond plain assertions, each there for a reason the library
// gave us:
//
//   NX_THROWS      the library reports every failure by throwing NitroX::Error
//                  (it used to throw bare std::string, and a few const char*).
//                  Without it no test
//                  could assert that a bad input is refused, so every "must
//                  reject" behaviour would be untestable -- including the Hull-
//                  White tree's refusal of a geometry with negative branching
//                  probabilities, whose test asserts the predicate and never
//                  reaches the engine's own throw.
//
//   Run()          a throwing case used to take the rest of the binary with it:
//                  the throw escaped main, hit std::terminate, and every section
//                  after it silently never ran. Sections are now independent.
//                  Every section in every suite goes through it, so the only
//                  code outside its protection is the Report() call itself --
//                  which is why there is no separate whole-suite wrapper. An
//                  earlier draft had one as an NX_TEST_MAIN macro; it was
//                  removed because it was unusable by exactly the suites that
//                  needed it (a brace-enclosed initialiser in a macro argument
//                  splits on its own commas) and redundant for the rest.
//
//   Report()       counts aborted sections separately, because "all passed" over
//                  a suite where three sections died is the worst possible
//                  output.
#ifndef __NITROX_TESTS_NX_TEST_H__
#define __NITROX_TESTS_NX_TEST_H__

#include <cstdio>
#include <cmath>
#include <exception>
#include <string>

#include "NX_Error.h"

namespace nxtest
{
	inline int & Failures() { static int n = 0; return n; }
	inline int & Checks()   { static int n = 0; return n; }
	inline int & Aborted()  { static int n = 0; return n; }

	inline void Section(const char* name)
	{
		std::printf("\n-- %s\n", name);
	}

	inline void Check(bool ok, const std::string & what)
	{
		++Checks();
		if(ok) return;
		++Failures();
		std::printf("   FAIL  %s\n", what.c_str());
	}

	inline void CheckClose(double got, double expected, double tol, const std::string & what)
	{
		++Checks();
		if(std::fabs(got - expected) <= tol) return;
		++Failures();
		std::printf("   FAIL  %s : got %.10g, expected %.10g (tol %g)\n",
					what.c_str(), got, expected, tol);
	}

	// Relative comparison, for PVs and rates where an absolute tolerance would
	// mean something different at every notional.
	inline void CheckCloseRel(double got, double expected, double relTol, const std::string & what)
	{
		++Checks();
		const double scale = std::fabs(expected) > 1.0 ? std::fabs(expected) : 1.0;
		if(std::fabs(got - expected) <= relTol * scale) return;
		++Failures();
		std::printf("   FAIL  %s : got %.12g, expected %.12g (rel tol %g, diff %.3g)\n",
					what.c_str(), got, expected, relTol, got - expected);
	}

	// ---------------------------------------------------------------------
	// Throw assertions
	// ---------------------------------------------------------------------
	//
	// The five catch clauses are kept separate on purpose. Which one fires is
	// itself information: the library used to throw std::string almost
	// everywhere and const char* in a few places; every library throw is now
	// NitroX::Error, and a test can assert that a site throws that type and
	// not one of the old shapes.
	struct ThrowOutcome
	{
		bool threw = false;
		std::string what;			// message, however it was thrown
		const char* kind = "none";	// "NitroX::Error", "std::string", "const char*", "std::exception", "..."
	};

	template<class F>
	ThrowOutcome Catch(F && fn)
	{
		ThrowOutcome o;
		try
		{
			fn();
		}
		catch(const NitroX::Error & e)   { o.threw = true; o.kind = "NitroX::Error";  o.what = e.what(); }
		catch(const std::string & e)     { o.threw = true; o.kind = "std::string";    o.what = e; }
		catch(const char* e)             { o.threw = true; o.kind = "const char*";    o.what = e ? e : ""; }
		catch(const std::exception & e)  { o.threw = true; o.kind = "std::exception"; o.what = e.what(); }
		catch(...)                       { o.threw = true; o.kind = "...";            o.what = "<unknown>"; }
		return o;
	}

	// Assert that `fn` throws, and that the message mentions `needle`. Pass an
	// empty needle to accept any message.
	template<class F>
	ThrowOutcome CheckThrows(F && fn, const std::string & needle, const std::string & what)
	{
		++Checks();
		ThrowOutcome o = Catch(fn);
		if(!o.threw)
		{
			++Failures();
			std::printf("   FAIL  %s : returned normally, expected a throw\n", what.c_str());
			return o;
		}
		if(!needle.empty() && o.what.find(needle) == std::string::npos)
		{
			++Failures();
			std::printf("   FAIL  %s : threw %s \"%s\", expected the message to mention \"%s\"\n",
						what.c_str(), o.kind, o.what.c_str(), needle.c_str());
		}
		return o;
	}

	// The mirror image, and the more useful of the two in practice: a call that
	// is supposed to work, where a throw would otherwise escape and abort the
	// section with no indication of which line threw.
	template<class F>
	void CheckNoThrow(F && fn, const std::string & what)
	{
		++Checks();
		ThrowOutcome o = Catch(fn);
		if(!o.threw) return;
		++Failures();
		std::printf("   FAIL  %s : threw %s \"%s\"\n", what.c_str(), o.kind, o.what.c_str());
	}

	// ---------------------------------------------------------------------
	// Section isolation
	// ---------------------------------------------------------------------
	//
	// Run every section through this. A section that throws is reported and
	// counted, and the ones after it still run.
	template<class F>
	void Run(const char* name, F && fn)
	{
		ThrowOutcome o = Catch(fn);
		if(!o.threw) return;
		++Aborted();
		++Failures();
		std::printf("   ABORTED  section \"%s\" threw %s : %s\n", name, o.kind, o.what.c_str());
	}

	inline int Report(const char* suite)
	{
		if(Failures() == 0)
		{
			std::printf("\n%s: %d checks, all passed\n", suite, Checks());
			return 0;
		}
		if(Aborted() > 0)
			std::printf("\n%s: %d checks, %d FAILED, %d section(s) aborted\n",
						suite, Checks(), Failures(), Aborted());
		else
			std::printf("\n%s: %d checks, %d FAILED\n", suite, Checks(), Failures());
		return 1;
	}
}

#endif /* __NITROX_TESTS_NX_TEST_H__ */
