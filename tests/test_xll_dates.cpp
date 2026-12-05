// The NitroxDates category through the generated Excel layer.
//
// First category whose arguments are `long` -- Excel serial dates, registered
// as type J and passed natively rather than through an oper. That path is
// generated code nothing had run: every argument so far was text, a range or
// an optional.
//
// The dates themselves are the library's business and tests/test_holidays.cpp
// and test_daycounts.cpp own them. What is asserted here is the wrapper: that
// a serial goes in and a serial comes out, that the right library call is
// reached, and that the case folding the wrapper does -- which is
// load-bearing, and which has a sharp edge -- behaves as it does today.

#include "nx_test.h"

#include <string>
#include <vector>

#include "NX_Date.h"
#include "nx_exports.gen.h"
#include "nx_host_portable.h"

using nx::portable::Oper;
using nx::portable::Result;
using nx::portable::Take;


namespace
{
	long Serial(int d, int m, int y)
	{
		return NitroX::Date(d, m, y).ExcelJulian();
	}

	void Today()
	{
		nxtest::Section("nxDate.Today");

		// A function with no arguments at all -- the degenerate case of the
		// generated decode, and the only one of the 160 that has it.
		const Result r = Take(nxDate_Today_4());

		nxtest::Check(r.ok(), std::string("it returns: ") + r.error);
		nxtest::Check(r.value.kind() == nx::Value::Kind::Number,
			"as a number, which is what an Excel date is");
		nxtest::Check(static_cast<long>(r.value.number())
				== NitroX::Date::Today().ExcelJulian(),
			"and it is today's serial");
	}

	void AddBizzDays()
	{
		nxtest::Section("nxDate.AddBizzDays");

		// Thursday 15 Jan 2026, plus two USD business days.
		const long thursday = Serial(15, 1, 2026);
		const Result fwd = Take(nxDate_AddBizzDays_4(thursday, "2USD"));
		nxtest::Check(fwd.ok(), std::string("two days forward: ") + fwd.error);
		nxtest::Check(static_cast<long>(fwd.value.number()) > thursday,
			"lands after the start");

		// Reason: the leading '-' is read by the wrapper, not by ValueDate --
		// it decides the direction and the rule keeps its sign. That split is
		// wrapper logic and this is the only thing that covers it.
		const Result back = Take(nxDate_AddBizzDays_4(thursday, "-2USD"));
		nxtest::Check(back.ok(), std::string("two days back: ") + back.error);
		nxtest::Check(static_cast<long>(back.value.number()) < thursday,
			"a leading minus counts backwards");
	}

	void Coverage()
	{
		nxtest::Section("nxDate.Coverage");

		const long start = Serial(1, 1, 2026);
		const long end = Serial(1, 7, 2026);

		const Result half = Take(nxDate_Coverage_4(start, end, "A5"));
		nxtest::Check(half.ok(), std::string("A5 is accepted: ") + half.error);
		nxtest::CheckClose(half.value.number(), 181.0 / 365.0, 1e-12,
			"and gives actual days over 365");

		// The fold is load-bearing: Date::Coverage compares against fixed
		// spellings, so a lower-case code from a cell only works because the
		// wrapper upper-cases it first.
		const Result folded = Take(nxDate_Coverage_4(start, end, "mm"));
		nxtest::Check(folded.ok(), std::string("a lower-case code is folded: ") + folded.error);
		nxtest::CheckClose(folded.value.number(), 181.0 / 360.0, 1e-12,
			"and means the same as MM");
	}

	void CoverageActSlash360IsUnreachable()
	{
		nxtest::Section("Act/360 cannot be reached through the wrapper");

		// Asserted as CURRENT behaviour, not as correct behaviour, in the
		// same spirit as the fractional-tenor cases in test_stringtools.cpp.
		//
		// Date::Coverage accepts the literal "Act/360" and says so in its own
		// error message. The wrapper upper-cases first, which turns it into
		// "ACT/360" -- a spelling Coverage does not accept. So the one
		// mixed-case code in the allowed list is unreachable from Excel, and
		// the error names it as allowed while rejecting it. A known issue;
		// fixing it should make this test fail.
		const long start = Serial(1, 1, 2026);
		const long end = Serial(1, 7, 2026);

		const Result r = Take(nxDate_Coverage_4(start, end, "Act/360"));
		nxtest::Check(!r.ok(), "Act/360 is rejected, though Coverage lists it");
		nxtest::Check(r.error.find("unknown basis") != std::string::npos,
			std::string("with the unknown-basis message: ") + r.error);

		// The synonym that does survive the fold.
		const Result ok = Take(nxDate_Coverage_4(start, end, "A/360"));
		nxtest::Check(ok.ok(), "while A/360, which means the same thing, works");
	}

	void IsHoliday()
	{
		nxtest::Section("nxDate.IsHoliday");

		// 1 Jan 2026 is a Thursday and New Year's Day.
		const Result newYear = Take(nxDate_IsHoliday_4(Serial(1, 1, 2026), "USD"));
		nxtest::Check(newYear.ok(), std::string("it answers: ") + newYear.error);
		nxtest::Check(newYear.value.kind() == nx::Value::Kind::Boolean,
			"as a boolean");
		nxtest::Check(newYear.value.boolean(), "1 Jan is a USD holiday");

		// Reason: the sheet asks the opposite question to the library's
		// IsOpen, and a sign flip here would be invisible.
		const Result ordinary = Take(nxDate_IsHoliday_4(Serial(15, 1, 2026), "USD"));
		nxtest::Check(ordinary.ok() && !ordinary.value.boolean(),
			"an ordinary Thursday is not");

		// The same call over the wide ABI, which is the one 64-bit Excel
		// uses. Nothing else in the suite drives Abi12 with a text argument.
		const Result wide = Take(nxDate_IsHoliday_12(Serial(1, 1, 2026), L"USD"));
		nxtest::Check(wide.ok() && wide.value.boolean(),
			"and the wide ABI agrees");
	}

	void TenorMatDate()
	{
		nxtest::Section("nxDate.TenorMatDate");

		const long start = Serial(15, 1, 2026);

		// Reason: the last three are optional in the model, so they register
		// as opers rather than text. Passing "" for them used to compile --
		// const char* converts to void* -- and read a string literal as a
		// range; nx::PortableCell is a distinct type now, so it does not.
		const Oper none = Oper::Missing();
		const Result r = Take(nxDate_TenorMatDate_4(start, "1Y", &none, &none, &none));
		nxtest::Check(r.ok(), std::string("a 1Y tenor resolves: ") + r.error);
		nxtest::Check(static_cast<long>(r.value.number()) == Serial(15, 1, 2027),
			"15 Jan 2026 plus 1Y is 15 Jan 2027");

		// Reason: the three optional-looking strings are each guarded by an
		// empty check in the wrapper, and an empty RollRule indexed at [0]
		// would be undefined. All three empty is the common case from a
		// sheet.
		const Oper holidays = Oper::Str("USD");
		const Oper following = Oper::Str("F");
		const Result rolled =
			Take(nxDate_TenorMatDate_4(start, "1Y", &none, &holidays, &following));
		nxtest::Check(rolled.ok(), std::string("and with a roll rule: ") + rolled.error);
		nxtest::Check(static_cast<long>(rolled.value.number()) >= Serial(15, 1, 2027),
			"following never moves the date earlier");
	}
}

int main()
{
	nxtest::Run("Today", Today);
	nxtest::Run("AddBizzDays", AddBizzDays);
	nxtest::Run("Coverage", Coverage);
	nxtest::Run("CoverageActSlash360IsUnreachable", CoverageActSlash360IsUnreachable);
	nxtest::Run("IsHoliday", IsHoliday);
	nxtest::Run("TenorMatDate", TenorMatDate);

	return nxtest::Report("test_xll_dates");
}
