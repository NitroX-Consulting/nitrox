// Schedule generation tests -- rolling from the unadjusted maturity, the
// end-of-month rule, and the first-period limit in the schedule's own
// frequency unit.
#include "nx_test.h"
#include "NX_Date.h"
#include "NX_Schedule.h"
#include <cstdio>

using namespace NitroX;
using nxtest::Check;
using nxtest::CheckClose;

namespace
{
	std::string Show(const Date & d)
	{
		char buf[32];
		std::snprintf(buf, sizeof(buf), "%02d-%02d-%04d", d.Day(), d.Month(), d.Year());
		return std::string(buf);
	}

	// How many of the schedule's interior dates fall on the given day-of-month.
	int CountOnDay(const Schedule & s, int dayOfMonth)
	{
		int n = 0;
		const std::vector<Date> & f = s.FlowDates();
		for(size_t i = 0; i < f.size(); ++i)
			if(f[i].Day() == dayOfMonth) ++n;
		return n;
	}

	void RollsFromUnadjustedMaturity()
	{
		nxtest::Section("Anniversaries roll from the unadjusted maturity");

		// 5Y quarterly from Monday 1-Jun-2026. The maturity, 1-Jun-2031, is a
		// Sunday, so modified-following pushes it to Monday 2-Jun-2031. The old
		// code then rolled every anniversary back from the 2nd; the schedule must
		// instead roll from the 1st and adjust each date afterwards.
		Date start(1, 6, 2026);
		Date end(1, 6, 2031);
		Schedule s;
		s.Init(start, end, "USD", 'm', 'Q', "MM");

		const std::vector<Date> & f = s.FlowDates();
		Check(f.size() == 21, "5Y quarterly has 21 dates (start + 20 coupons)");

		// Every unadjusted anniversary falls on the 1st. Only those that land on a
		// weekend or holiday may move, and they move forward, never to the 2nd of
		// a month whose 1st was a business day.
		int onFirst = CountOnDay(s, 1);
		Check(onFirst >= 12, "most dates sit on the 1st, not the 2nd (got " +
		                     std::to_string(onFirst) + " on the 1st)");

		// The last flow is the adjusted maturity.
		Check(f.back() == Date(2, 6, 2031), "maturity adjusts to Mon 2-Jun-2031, got " + Show(f.back()));

		// And the schedule is strictly increasing.
		bool increasing = true;
		for(size_t i = 1; i < f.size(); ++i)
			if(!(f[i-1] < f[i])) increasing = false;
		Check(increasing, "flow dates strictly increase");
	}

	void EndOfMonth()
	{
		nxtest::Section("The end-of-month rule");

		// A 30-Jun anchor is the last day of June. Semi-annual coupons under the
		// EOM rule pay on 31 Dec, not 30 Dec.
		Date start(31, 12, 2024);
		Date end(30, 6, 2027);

		Schedule without;
		without.Init(start, end, "", 'f', 'S', "MM", false, false);
		Schedule with;
		with.Init(start, end, "", 'f', 'S', "MM", false, true);

		// Without the flag the interior December date is the 30th.
		Check(CountOnDay(without, 30) >= 1, "without EOM some coupon falls on the 30th");

		// With the flag every generated anniversary is a month end.
		const std::vector<Date> & f = with.FlowDates();
		bool allMonthEnd = true;
		for(size_t i = 1; i < f.size(); ++i)
			if(f[i].Day() != f[i].NbDaysInMonth()) allMonthEnd = false;
		Check(allMonthEnd, "with EOM every coupon lands on a month end");

		Check(CountOnDay(with, 31) >= 2, "with EOM the December coupons are on the 31st");

		// EOM must not fire when the anchor is an ordinary date.
		Schedule ordinary;
		// Ends Jul 2027: 15 Jan 2028 is a Saturday, and the empty calendar
		// closes weekends, so it would roll to the 17th.
		ordinary.Init(Date(15,1,2025), Date(15,7,2027), "", 'f', 'S', "MM", false, true);
		const std::vector<Date> & g = ordinary.FlowDates();
		bool allFifteenth = true;
		for(size_t i = 0; i < g.size(); ++i)
			if(g[i].Day() != 15) allFifteenth = false;
		Check(allFifteenth, "EOM is inert when the anchor is not a month end");
	}

	void FirstPeriodUnit()
	{
		nxtest::Section("The first-period limit uses the schedule's own unit");

		// freqToFixingMat('*') is 28, meaning 28 DAYS. Read as AddMonth(28) --
		// 28 months -- every 28-day schedule would look like it had a micro
		// first period and have its first coupon absorbed, giving an opening
		// period of 56 days instead of 28.
		Schedule tiie;
		tiie.Init(Date(15, 1, 2026), Date(14, 1, 2027), "MXN", 'f', '*', "MM", true);
		const std::vector<Date> & f = tiie.FlowDates();
		long firstPeriod = f[1] - f[0];
		Check(firstPeriod <= 31, "the first TIIE period is one 28-day cycle, not two (got " +
		                         std::to_string(firstPeriod) + " days)");
		Check(f.size() == 14, "no coupon is lost to a spurious merge, got " +
		                      std::to_string(f.size()) + " dates");

		// The mirror image: an annual schedule, where freqNb is 1 and reading it
		// as one month made the limit 12x too short, so a genuine 26-day stub was
		// left in place instead of being absorbed into the first coupon.
		Schedule yearly;
		yearly.Init(Date(20, 12, 2026), Date(15, 1, 2031), "", 'f', '1', "MM", true);
		const std::vector<Date> & g = yearly.FlowDates();
		long stub = g[1] - g[0];
		Check(stub > 31, "the 26-day stub on an annual schedule is absorbed (first period now " +
		                 std::to_string(stub) + " days)");
		Check(g.size() == 5, "absorbing the stub leaves 5 dates, got " +
		                     std::to_string(g.size()));
	}

	void StillGeneratesSaneSchedules()
	{
		nxtest::Section("Ordinary schedules are unchanged");

		// A plain 2Y semi-annual on dates that need no adjustment at all.
		Schedule s;
		s.Init(Date(15, 3, 2027), Date(15, 3, 2029), "", 'f', 'S', "MM");
		const std::vector<Date> & f = s.FlowDates();
		Check(f.size() == 5, "2Y semi-annual has 5 dates, got " + std::to_string(f.size()));
		Check(f[0] == Date(15,3,2027) && f[1] == Date(15,9,2027) &&
		      f[2] == Date(15,3,2028) && f[3] == Date(15,9,2028) &&
		      f[4] == Date(15,3,2029), "semi-annual dates are the plain anniversaries");

		// Coverages on ACT/360 sum to roughly the two years.
		double total = 0.0;
		const std::vector<double> & c = s.Coverage();
		for(size_t i = 0; i < c.size(); ++i) total += c[i];
		CheckClose(total, 731.0/360.0, 1e-9, "ACT/360 coverages sum to the elapsed days");
	}
}

int main()
{
	nxtest::Run("RollsFromUnadjustedMaturity", RollsFromUnadjustedMaturity);
	nxtest::Run("EndOfMonth", EndOfMonth);
	nxtest::Run("FirstPeriodUnit", FirstPeriodUnit);
	nxtest::Run("StillGeneratesSaneSchedules", StillGeneratesSaneSchedules);
	return nxtest::Report("schedule");
}
