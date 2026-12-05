// NxSr3Future: one 3M SOFR future as an OIS curve takes it in.
//
// The reference quarter is IMM to IMM, the third Wednesday of the contract
// month to the third Wednesday three months later; the forward the curve fits
// is (100 - price) / 100 less the convexity, which the caller passes in bp.
// The IMM dates are checked against the calendar, not against the library's
// own date code, so a wrong weekday rule cannot pass by agreeing with itself.
#include "nx_test.h"

#include <string>

#include "NX_Date.h"
#include "NX_Datas_NxSr3Future.h"

using namespace NitroX;
using nxtest::Check;
using nxtest::CheckClose;
using nxtest::CheckThrows;

namespace
{
	bool Same(const Date & d, int day, int month, int year)
	{
		return d.Day() == day && d.Month() == month && d.Year() == year;
	}

	void ImmQuarterFromTheCode()
	{
		nxtest::Section("IMM start and end from the contract code");

		// The demo's four contracts, dates read off a calendar.
		const NxSr3Future z26("Z26", 96.42, 0.017);
		Check(Same(z26.StartDate(), 16, 12, 2026), "Z26 starts on Wed 2026-12-16");
		Check(Same(z26.EndDate(), 17, 3, 2027), "and ends on H27's IMM, Wed 2027-03-17");
		const NxSr3Future u27("U27", 96.92, 0.2);
		Check(Same(u27.StartDate(), 15, 9, 2027) && Same(u27.EndDate(), 15, 12, 2027),
		      "U27 runs 2027-09-15 to 2027-12-15");

		// April and July 2026 start on a Wednesday: the third one is the 15th.
		const NxSr3Future j26("J26", 96.5, 0.0);
		Check(Same(j26.StartDate(), 15, 4, 2026) && Same(j26.EndDate(), 15, 7, 2026),
		      "J26 runs 2026-04-15 to 2026-07-15 (1st of the month a Wednesday)");
		const NxSr3Future m26("m26", 96.5, 0.0);
		Check(Same(m26.StartDate(), 17, 6, 2026), "lower case is read; M26 starts 2026-06-17");
		// Serial month, and the year rolls over.
		const NxSr3Future v28("V28", 97.0, 0.0);
		Check(Same(v28.StartDate(), 18, 10, 2028) && Same(v28.EndDate(), 17, 1, 2029),
		      "V28 runs 2028-10-18 to 2029-01-17 (the end crosses the year)");
		Check(z26.Code() == "Z26", "the code is kept as typed");
	}

	void ForwardIsRateLessConvexity()
	{
		nxtest::Section("forward = (100 - price) / 100 - convexity");

		const NxSr3Future f("H27", 96.62, 0.063);
		CheckClose(f.FuturesRate(), 0.0338, 1e-15, "futures rate 3.38%");
		CheckClose(f.Forward(), 0.0338 - 0.063e-4, 1e-15, "less 0.063 bp");
		Check(f.IsPriced(), "a price is a priced contract");

		// A negative convexity (an override) raises the forward.
		const NxSr3Future g("H27", 96.62, -0.5);
		CheckClose(g.Forward(), 0.0338 + 0.5e-4, 1e-15, "a negative convexity is added back");
	}

	void BlankPriceIsNotPriced()
	{
		nxtest::Section("edge: a blank price makes an unpriced contract");

		const NxSr3Future f("Z26", 0.0, 0.017);
		Check(!f.IsPriced(), "price 0 is not priced");
		Check(f.Forward() == 0.0 && f.FuturesRate() == 0.0,
		      "its forward is 0, which the curve skips like a blank custom quote");
		Check(Same(f.StartDate(), 16, 12, 2026), "but it still knows its quarter");
	}

	void BadInputsAreRefused()
	{
		nxtest::Section("failure: bad codes and prices");

		CheckThrows([]{ NxSr3Future("A26", 96.0, 0.0); }, "not a correct future code",
		            "a letter that is no month code");
		CheckThrows([]{ NxSr3Future("Z", 96.0, 0.0); }, "not an SR3 contract code",
		            "a code with no year");
		CheckThrows([]{ NxSr3Future("Z2x", 96.0, 0.0); }, "not an SR3 contract code",
		            "a year that is not digits");
		CheckThrows([]{ NxSr3Future("Z2026", 96.0, 0.0); }, "not an SR3 contract code",
		            "a four-digit year");
		CheckThrows([]{ NxSr3Future("Z26", 100.0, 0.0); }, "100 minus a positive rate",
		            "a price of 100 (rate 0)");
	}
}

int main()
{
	nxtest::Run("ImmQuarterFromTheCode", ImmQuarterFromTheCode);
	nxtest::Run("ForwardIsRateLessConvexity", ForwardIsRateLessConvexity);
	nxtest::Run("BlankPriceIsNotPriced", BlankPriceIsNotPriced);
	nxtest::Run("BadInputsAreRefused", BadInputsAreRefused);
	return nxtest::Report("test_sr3_future");
}
