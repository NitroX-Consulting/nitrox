// Tests for the test harness.
//
// Circular-looking, but the harness now makes claims that the rest of the suite
// relies on, and one of them -- "a throwing section does not cancel the ones
// after it" -- is precisely the kind of thing that is silently untrue. The
// failure mode it guards against is a green suite that ran half its checks.
//
// The checks here that must FAIL to prove the point are run against a private
// counter snapshot rather than the real one, so this suite still reports green
// when the harness is working.
#include "nx_test.h"

#include <string>
#include <stdexcept>

using namespace nxtest;

namespace
{
	// ---------------------------------------------------------------------
	// Catch() recognises each of the four ways this library signals failure
	// ---------------------------------------------------------------------
	void CatchesEveryThrowKind()
	{
		Section("Catch() names the kind of every throw the library uses");

		ThrowOutcome s = Catch([]{ throw std::string("Error in Foo : bad input"); });
		Check(s.threw, "a std::string throw is caught");
		Check(std::string(s.kind) == "std::string", "and named std::string");
		Check(s.what == "Error in Foo : bad input", "with its message intact");

		// A few library sites throw const char* instead. The distinction is
		// recorded rather than smoothed over, so a test notices when it is
		// cleaned up.
		ThrowOutcome c = Catch([]{ throw "a literal"; });
		Check(c.threw, "a const char* throw is caught");
		Check(std::string(c.kind) == "const char*", "and named const char*");
		Check(c.what == "a literal", "with its message intact");

		ThrowOutcome e = Catch([]{ throw std::runtime_error("std lib"); });
		Check(e.threw, "a std::exception is caught");
		Check(std::string(e.kind) == "std::exception", "and named std::exception");
		Check(e.what == "std lib", "with what() intact");

		ThrowOutcome u = Catch([]{ throw 42; });
		Check(u.threw, "an unknown throw is caught");
		Check(std::string(u.kind) == "...", "and named ...");

		ThrowOutcome n = Catch([]{ /* nothing */ });
		Check(!n.threw, "a call that returns normally is not reported as throwing");
		Check(std::string(n.kind) == "none", "and its kind is none");
	}

	// ---------------------------------------------------------------------
	// CheckThrows / CheckNoThrow keep the right books
	// ---------------------------------------------------------------------
	void ThrowAssertionsCount()
	{
		Section("CheckThrows passes on a matching message and fails otherwise");

		// The passing direction can be asserted directly.
		const int before = Failures();
		CheckThrows([]{ throw std::string("Error in Bar : duplicate pillar"); },
		            "duplicate pillar", "a throw whose message matches");
		Check(Failures() == before, "a matching throw records no failure");

		// The failing directions are exercised against snapshots of the
		// counters, then wound back, so this suite stays green while still
		// proving the harness reports.
		const int f0 = Failures(), c0 = Checks();
		CheckThrows([]{ /* returns normally */ }, "", "DELIBERATE: expected a throw");
		const bool reportedMissingThrow = (Failures() == f0 + 1);
		CheckThrows([]{ throw std::string("some other problem"); },
		            "duplicate pillar", "DELIBERATE: message does not match");
		const bool reportedBadMessage = (Failures() == f0 + 2);
		CheckNoThrow([]{ throw std::string("unexpected"); }, "DELIBERATE: should not throw");
		const bool reportedUnexpected = (Failures() == f0 + 3);
		Failures() = f0;
		Checks()   = c0;

		Check(reportedMissingThrow, "a call that does not throw is reported as a failure");
		Check(reportedBadMessage,   "a throw with the wrong message is reported as a failure");
		Check(reportedUnexpected,   "CheckNoThrow reports an unexpected throw");

		CheckNoThrow([]{ /* fine */ }, "a call that does not throw passes CheckNoThrow");
	}

	// ---------------------------------------------------------------------
	// The one that matters
	// ---------------------------------------------------------------------
	void AThrowingSectionDoesNotCancelTheRest()
	{
		Section("A throwing section is contained, and the next one still runs");

		// Before Run() existed, the throw below escaped main, reached
		// std::terminate, and every section after it never ran -- with the
		// suite printing nothing to say so.
		const int f0 = Failures(), c0 = Checks(), a0 = Aborted();

		bool ranAfter = false;
		Run("DELIBERATE: a section that throws", []{
			throw std::string("Error in Baz : simulated failure");
		});
		const bool counted = (Aborted() == a0 + 1) && (Failures() == f0 + 1);
		Run("the section after it", [&]{ ranAfter = true; });

		Failures() = f0;
		Checks()   = c0;
		Aborted()  = a0;

		Check(counted,  "the throwing section is counted as aborted and failed");
		Check(ranAfter, "the section after a throwing one still runs");

		// A section that merely fails a check must NOT be counted as aborted:
		// the two are different signals and conflating them would hide crashes.
		const int a1 = Aborted();
		Run("a section that fails a check without throwing", []{
			const int f = Failures(), c = Checks();
			Check(false, "DELIBERATE: a plain failing check");
			Failures() = f;
			Checks()   = c;
		});
		Check(Aborted() == a1, "a failing check is not counted as an aborted section");
	}

	// ---------------------------------------------------------------------
	// CheckCloseRel
	// ---------------------------------------------------------------------
	void RelativeComparison()
	{
		Section("CheckCloseRel scales with the expected value");

		CheckCloseRel(1000000.0, 1000000.5, 1e-6, "a PV agreeing to 0.5 in a million");
		CheckCloseRel(0.03, 0.030000001, 1e-6,    "a rate agreeing to 1e-9 absolute");

		// Below 1.0 the tolerance stops shrinking, so a near-zero expected value
		// does not demand infinite precision.
		const int f0 = Failures(), c0 = Checks();
		CheckCloseRel(1e-12, 0.0, 1e-6, "zero expected, tiny actual");
		const bool zeroIsForgiving = (Failures() == f0);
		CheckCloseRel(0.5, 0.0, 1e-6, "DELIBERATE: zero expected, large actual");
		const bool zeroStillCatches = (Failures() == f0 + 1);
		Failures() = f0;
		Checks()   = c0;

		Check(zeroIsForgiving,  "a tiny difference against an expected 0 passes");
		Check(zeroStillCatches, "a large difference against an expected 0 still fails");
	}
}

int main()
{
	Run("CatchesEveryThrowKind",                CatchesEveryThrowKind);
	Run("ThrowAssertionsCount",                 ThrowAssertionsCount);
	Run("AThrowingSectionDoesNotCancelTheRest", AThrowingSectionDoesNotCancelTheRest);
	Run("RelativeComparison",                   RelativeComparison);
	return Report("harness");
}
