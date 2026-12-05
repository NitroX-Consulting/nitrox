// Regression tests for inputs that sit at the edge of an index or a parser:
// the OIS long-end extension off an IBOR curve, IBOR past fixings, the OIS
// accrued stub, the default Date, and futures codes.
//
// Two of them (the OIS long-end join and the default Date) guard against
// undefined behaviour, which a numeric assertion cannot catch reliably --
// under the sanitizer job in CI a regression fails as a heap-buffer-overflow
// or an uninitialised read instead. The other two (past fixings, the accrued
// stub) are about values, and the expected values here are computed from the
// definitions, not from the library.
#include "nx_test.h"

#include "NX_Date.h"
#include "NX_Params_NxIndexParam.h"
#include "NX_Datas_NxIborData.h"
#include "NX_Datas_NxOisData.h"
#include "NX_DiscountLoc_NxOisShape.h"

#include <cmath>
#include <memory>
#include <string>
#include <vector>

using namespace NitroX;
using nxtest::Check;
using nxtest::CheckClose;
using nxtest::CheckThrows;

namespace
{
	const Date kToday(15, 1, 2026);

	// ---------------------------------------------------------------------
	// OIS long-end extension off an IBOR curve

	std::shared_ptr<NxIndexParam> EstrParam()
	{
		return std::make_shared<NxIndexParam>(
			"EUR", "ESTR", "EUR", "2EUR", 'm',
			"MM", 365,
			"MM", 'A', 'A',
			"MM", 'A', 'A');
	}

	std::shared_ptr<NxIndexParam> EuriborParam()
	{
		return std::make_shared<NxIndexParam>(
			"EUR", "EURIBOR", "EUR", "2EUR", 'm',
			"MM", 365,
			"MM", 'Z', 'S',
			"BB", 'A', 'S');
	}

	std::shared_ptr<NxOisData> FlatOis(const std::vector<std::string> & tenors, double rate)
	{
		const std::vector<double> quotes(tenors.size(), rate);
		const std::vector<std::string> none;
		const std::vector<double> noQuotes;
		const std::vector<Date> noDates;
		return std::make_shared<NxOisData>(
			EstrParam(), rate, tenors, quotes, none, noQuotes,
			noDates, noDates, noQuotes,		// custom instruments
			noDates, noQuotes, "MM",		// diracs
			noDates,						// steps
			noDates, noQuotes,				// past fixings
			false);
	}

	// A flat IBOR curve: 6M fixing and annual swaps out to 30Y, all at `rate`.
	std::shared_ptr<NxIborData> FlatEuribor(double rate)
	{
		const std::vector<std::string> swaps = { "1Y","2Y","3Y","5Y","7Y","10Y","15Y","20Y","30Y" };
		const std::vector<double> quotes(swaps.size(), rate);
		const std::vector<std::string> noFras;
		const std::vector<double> noFraQuotes;
		std::shared_ptr<NxIborPastFixings> noFixings;
		return std::make_shared<NxIborData>(
			EuriborParam(), 6, 'A', rate, noFras, noFraQuotes, swaps, quotes,
			noFixings, false);
	}

	// Simple ACT/360 forward between two dates, read off the shape's DFs.
	double Fwd(const NxOisShape & shape, const Date & from, const Date & to)
	{
		// DiscountFactor(toDate, fromDate) discounts a payment at fromDate
		// back *to* toDate, so the earlier date goes first.
		const double df = shape.DiscountFactor(from, to);
		return (1.0 / df - 1.0) / ((double)(to - from) / 360.0);
	}

	// An OIS curve 50 bp under a flat IBOR curve should be extended past its
	// last quote at roughly that same distance: the extension keeps the
	// IBOR-OIS forward spread it measures at the join.
	void CheckExtendedLongEnd(const NxOisShape & shape, const std::string & label)
	{
		const double fwd10y11y = Fwd(shape, Date(15, 1, 2036), Date(15, 1, 2037));
		const double fwd29y30y = Fwd(shape, Date(15, 1, 2055), Date(15, 1, 2056));
		Check(std::isfinite(fwd10y11y) && std::isfinite(fwd29y30y),
		      label + ": long-end forwards are finite");
		// One-year segments, so the simple rate is not inflated by compounding
		// over a long period.
		CheckClose(fwd10y11y, 0.025, 0.0010, label + ": 10Y-11Y forward tracks the OIS level");
		CheckClose(fwd29y30y, 0.025, 0.0010, label + ": 29Y-30Y forward tracks the OIS level");
	}

	void OisLongEnd()
	{
		nxtest::Section("OIS long-end extension when the OIS set ends inside the IBOR fixing");

		// The OIS curve stops at 3M, inside the 6M IBOR fixing: the first IBOR
		// instrument already ends past the last OIS maturity, so the join is at
		// IBOR index 0, where a careless join would read iborCalBonds[-1].
		std::shared_ptr<NxOisShape> shortOis;
		nxtest::CheckNoThrow([&] {
			shortOis = std::make_shared<NxOisShape>(kToday, FlatOis({ "1M", "3M" }, 0.025),
			                                        FlatEuribor(0.030), 'l');
		}, "an OIS set shorter than the IBOR fixing calibrates");
		if(shortOis) CheckExtendedLongEnd(*shortOis, "OIS to 3M");

		// The ordinary case -- OIS to 2Y, joining inside the IBOR swaps -- must
		// behave the same way; it never reached index 0.
		std::shared_ptr<NxOisShape> twoYearOis;
		nxtest::CheckNoThrow([&] {
			twoYearOis = std::make_shared<NxOisShape>(kToday, FlatOis({ "1M", "3M", "6M", "1Y", "2Y" }, 0.025),
			                                          FlatEuribor(0.030), 'l');
		}, "an OIS set to 2Y calibrates");
		if(twoYearOis) CheckExtendedLongEnd(*twoYearOis, "OIS to 2Y");
	}

	// ---------------------------------------------------------------------
	// NxIborXmPastFixings::Set keeps every fixing, the first included

	void IborPastFixingsKeepEveryFixing()
	{
		nxtest::Section("Every IBOR past fixing is kept, the first included");

		// Deliberately unsorted: Set sorts, and the first element after the
		// sort is the one a loop starting at 1 would skip.
		std::vector<Date> dates = { Date(14, 1, 2026), Date(12, 1, 2026), Date(13, 1, 2026) };
		const std::vector<double> rates = { 0.031, 0.029, 0.030 };
		NxIborXmPastFixings fixings;
		fixings.Set(6, dates, rates);

		CheckClose(fixings.GetPastFixing(Date(14, 1, 2026)), 0.031, 1e-15, "the first fixing passed is found");
		CheckClose(fixings.GetPastFixing(Date(12, 1, 2026)), 0.029, 1e-15, "the earliest fixing is found");
		CheckClose(fixings.GetPastFixing(Date(13, 1, 2026)), 0.030, 1e-15, "the middle fixing is found");

		CheckThrows([&] { fixings.GetPastFixing(Date(15, 1, 2026)); },
		            "Fixing not found", "a date with no fixing still throws");

		std::vector<Date> twoDates = { Date(12, 1, 2026), Date(13, 1, 2026) };
		const std::vector<double> oneRate = { 0.029 };
		NxIborXmPastFixings mismatched;
		CheckThrows([&] { mismatched.Set(6, twoDates, oneRate); },
		            "same size", "dates and rates of different lengths are refused");

		std::vector<Date> noDates;
		const std::vector<double> noRates;
		NxIborXmPastFixings empty;
		nxtest::CheckNoThrow([&] { empty.Set(6, noDates, noRates); }, "an empty history is accepted");
		CheckThrows([&] { empty.GetPastFixing(Date(12, 1, 2026)); },
		            "Fixing not found", "and has no fixing to return");
	}

	// ---------------------------------------------------------------------
	// The stub after the last OIS fixing accrues at the last fixing's rate

	void OisAccruedStub()
	{
		nxtest::Section("The stub after the last OIS fixing accrues at the last fixing's rate");

		// Mon 12, Tue 13, Wed 14 Jan 2026, ACT/360.
		const std::vector<Date> dates = { Date(12, 1, 2026), Date(13, 1, 2026), Date(14, 1, 2026) };
		const std::vector<double> rates = { 0.01, 0.02, 0.03 };
		NxOisPastFixings fixings;
		fixings.Set(dates, rates, "MM");

		// From Monday to Friday 16th: one day at 1 %, one at 2 %, then the two
		// days past the last fixing at the last fixing's 3 %.
		const double expected = (1 + 0.01 / 360) * (1 + 0.02 / 360) * (1 + 0.03 * 2 / 360);
		CheckClose(fixings.GetAccrued(Date(12, 1, 2026), Date(16, 1, 2026)), expected, 1e-15,
		           "Mon -> Fri compounds the stub at the last fixing's rate");

		// Using the *start* fixing's rate for the stub would give this instead.
		const double old = (1 + 0.01 / 360) * (1 + 0.02 / 360) * (1 + 0.01 * 2 / 360);
		Check(std::fabs(fixings.GetAccrued(Date(12, 1, 2026), Date(16, 1, 2026)) - old) > 1e-9,
		      "the start-fixing-rate value is not produced");

		// Starting on the last fixing: both readings agree, and still do.
		CheckClose(fixings.GetAccrued(Date(14, 1, 2026), Date(16, 1, 2026)), 1 + 0.03 * 2 / 360, 1e-15,
		           "a stub starting on the last fixing is unchanged");

		// Inside the history nothing changes either.
		CheckClose(fixings.GetAccrued(Date(12, 1, 2026), Date(14, 1, 2026)),
		           (1 + 0.01 / 360) * (1 + 0.02 / 360), 1e-15, "Mon -> Wed uses the two fixings");

		CheckThrows([&] { fixings.GetAccrued(Date(11, 1, 2026), Date(16, 1, 2026)); },
		            "not found", "a start date with no fixing still throws");
	}

	// ---------------------------------------------------------------------
	// Date() and the futures-code parsers

	void DefaultDate()
	{
		nxtest::Section("A default Date is Excel serial 0, consistently");

		const Date d;
		Date serial0;
		serial0.SetFromExcel(0);

		Check(d == serial0, "Date() equals Excel serial 0");
		Check(d.ExcelJulian() == 0, "its Excel serial is 0");
		Check(d.Day() == serial0.Day() && d.Month() == serial0.Month() && d.Year() == serial0.Year(),
		      "its day, month and year agree with the julian");
		Check(d.WeekDay() == serial0.WeekDay(), "its weekday agrees with the julian");

		Date later = d;
		later.AddDay(1);
		Check(later.ExcelJulian() == 1 && d < later, "arithmetic on it is ordinary date arithmetic");
	}

	void FutureCodes()
	{
		nxtest::Section("Futures codes refuse what they cannot read");

		// IMM date: third Wednesday of the month.
		Check(Date::GetFutureDate("H26") == Date(18, 3, 2026), "H26 is 18 Mar 2026");
		Check(Date::GetFutureDate("H6") == Date(15, 3, 2006), "a one-digit year still reads (H6 is 15 Mar 2006)");

		CheckThrows([] { Date::GetFutureDate("H"); },
		            "not a correct future code", "a month letter with no year is refused");

		// A Date whose month is outside 1-12 has no month letter. Set does not
		// validate the month, so one can be built.
		const Date badMonth(1, 13, 2026);
		CheckThrows([&] { Date::GetFutureCode(badMonth, 1); },
		            "not a valid month", "GetFutureCode refuses a month outside 1-12");

		Check(Date::GetFutureCode(Date(15, 1, 2026), 1) == "H26", "the front contract on 15 Jan 2026 is H26");
	}
}

int main()
{
	nxtest::Run("OisLongEnd", OisLongEnd);
	nxtest::Run("IborPastFixingsKeepEveryFixing", IborPastFixingsKeepEveryFixing);
	nxtest::Run("OisAccruedStub", OisAccruedStub);
	nxtest::Run("DefaultDate", DefaultDate);
	nxtest::Run("FutureCodes", FutureCodes);
	return nxtest::Report("edge_inputs");
}
