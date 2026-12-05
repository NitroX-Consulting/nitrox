// Day-count coverage tests -- the 30/360 day adjustment and Act/Act ISDA
// across more than one year boundary.
//
// Expected values are computed from the convention definitions, not from the
// library, so the test fails if the library drifts back towards either bug.
#include "nx_test.h"
#include "NX_Error.h"
#include "NX_Date.h"

using namespace NitroX;
using nxtest::Check;
using nxtest::CheckClose;

namespace
{
	double Cov(const Date & a, const Date & b, const std::string & basis)
	{
		return Date::Coverage(a, b, basis);
	}

	void ActActIsda()
	{
		nxtest::Section("AA is Actual/Actual ISDA across every year boundary");

		// 30-Jun-2019 -> 30-Jun-2022. 2019: 185 days remain (365-day year).
		// 2020 and 2021 are whole years. 2022: 180 days elapsed (365-day year).
		// 185/365 + 2 + 180/365 = 3 exactly.
		CheckClose(Cov(Date(30,6,2019), Date(30,6,2022), "AA"), 3.0, 1e-12,
		      "30-Jun-19 -> 30-Jun-22 is exactly 3 years");

		// Splitting only at the first year boundary gives 3.002740; assert that
		// value is not produced.
		Check(std::fabs(Cov(Date(30,6,2019), Date(30,6,2022), "AA") - 3.002740) > 1e-5,
		      "the single-boundary value 3.002740 is not produced");

		// A span straddling a leap year: 1-Jan-2019 -> 1-Jan-2021 is two whole
		// calendar years, so exactly 2 regardless of 2020 being long.
		CheckClose(Cov(Date(1,1,2019), Date(1,1,2021), "AA"), 2.0, 1e-12,
		      "1-Jan-19 -> 1-Jan-21 is exactly 2 years");

		// Single-year cases keep their old (correct) behaviour.
		CheckClose(Cov(Date(1,1,2020), Date(1,7,2020), "AA"), 182.0/366.0, 1e-12,
		      "half of leap year 2020 is 182/366");
		CheckClose(Cov(Date(1,1,2019), Date(1,7,2019), "AA"), 181.0/365.0, 1e-12,
		      "half of 2019 is 181/365");

		// One boundary only: 1-Jul-2019 -> 1-Jul-2020 = 184/365 + 182/366.
		// Note this is NOT 1.0: ACT/ACT ISDA only returns a whole number when the
		// two stub years have the same length, and 2020 is a leap year.
		CheckClose(Cov(Date(1,7,2019), Date(1,7,2020), "AA"), 184.0/365.0 + 182.0/366.0, 1e-12,
		      "1-Jul-19 -> 1-Jul-20 splits over two year lengths");

		// A long span, to show the error no longer accumulates. Both stub years
		// are 365 days, so the two partial years complete to exactly one.
		CheckClose(Cov(Date(15,3,1995), Date(15,3,2025), "AA"), 30.0, 1e-12,
		      "a 30-year span between two common years is exactly 30");
	}

	void Thirty360()
	{
		nxtest::Section("BB / 30/360 applies the ISDA day adjustment");

		// 31-Mar -> 30-Sep: d1 31 becomes 30, so 6 months = 0.5 exactly.
		CheckClose(Cov(Date(31,3,2026), Date(30,9,2026), "BB"), 0.5, 1e-12,
		      "31-Mar -> 30-Sep is half a year on BB");
		CheckClose(Cov(Date(31,3,2026), Date(30,9,2026), "30/360"), 0.5, 1e-12,
		      "31-Mar -> 30-Sep is half a year on 30/360");

		// The value without the day adjustment.
		Check(std::fabs(Cov(Date(31,3,2026), Date(30,9,2026), "BB") - 0.497222) > 1e-5,
		      "the unadjusted value 0.497222 is not produced");

		// Both ends on the 31st: 31-Mar -> 31-Dec. d1 -> 30, then d2 -> 30.
		CheckClose(Cov(Date(31,3,2026), Date(31,12,2026), "BB"), 0.75, 1e-12,
		      "31-Mar -> 31-Dec is three quarters on BB");

		// BB now agrees with 30U/360, which already had the adjustment.
		CheckClose(Cov(Date(31,1,2026), Date(31,7,2026), "BB"),
		      Cov(Date(31,1,2026), Date(31,7,2026), "30U/360"), 1e-12,
		      "BB and 30U/360 agree");

		// The raw, unadjusted form is still reachable under its own code.
		CheckClose(Cov(Date(31,3,2026), Date(30,9,2026), "30/360 RAW"), 179.0/360.0, 1e-12,
		      "30/360 RAW keeps the unadjusted count");

		// Ordinary dates are untouched by the adjustment.
		CheckClose(Cov(Date(15,1,2026), Date(15,7,2026), "BB"), 0.5, 1e-12,
		      "15-Jan -> 15-Jul is half a year");

		// 30E/360 differs from BB when d2 is the 31st: it pulls d2 back
		// unconditionally, BB only when d1 was already 30.
		CheckClose(Cov(Date(15,3,2026), Date(31,8,2026), "30E/360"), 165.0/360.0, 1e-12,
		      "30E/360 pulls a 31st end date back to 30");
		CheckClose(Cov(Date(15,3,2026), Date(31,8,2026), "BB"), 166.0/360.0, 1e-12,
		      "BB leaves a 31st end date alone when d1 is not 30");
	}

	void UnknownBasis()
	{
		nxtest::Section("An unknown basis code is rejected");
		bool threw = false;
		try { Cov(Date(1,1,2026), Date(1,7,2026), "NOPE"); }
		catch(const NitroX::Error &) { threw = true; }
		Check(threw, "an unrecognised basis code throws");
	}
}

int main()
{
	nxtest::Run("ActActIsda", ActActIsda);
	nxtest::Run("Thirty360", Thirty360);
	nxtest::Run("UnknownBasis", UnknownBasis);
	return nxtest::Report("daycounts");
}
