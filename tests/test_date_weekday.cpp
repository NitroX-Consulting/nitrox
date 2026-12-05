// Date::WeekDay() after date arithmetic.
//
// AddDay moves the day/month/year; if it left the cached weekday at the start
// date's, every date reached through AddDay, AddWeek or ValueDate would report
// the wrong weekday. The library's two readers of WeekDay() both call Set()
// first, so no price depends on it; what this pins is that the accessor tells
// the truth for whoever reads it next.
//
// Weekdays are 1 = Monday ... 7 = Sunday.

#include "nx_test.h"

#include "NX_Date.h"

using namespace NitroX;
using namespace nxtest;

namespace
{
	// The weekday a freshly Set() date has: the reference every check compares to.
	int FreshWeekDay(const Date & dt)
	{
		Date fresh;
		fresh.Set(dt.Day(), dt.Month(), dt.Year());
		return fresh.WeekDay();
	}
}

int main()
{
	Run("AddDay keeps the weekday in step", []{
		Section("AddDay keeps the weekday in step");
		Date dt; dt.Set(2, 12, 2026);			// Wednesday
		CheckClose(dt.WeekDay(), 3, 0, "2 Dec 2026 is a Wednesday");

		dt.AddDay(3);							// Saturday 5 Dec -- was still Wednesday
		CheckClose(dt.WeekDay(), 6, 0, "plus 3 days is a Saturday");

		dt.AddDay(-6);							// Sunday 29 Nov
		CheckClose(dt.WeekDay(), 7, 0, "back 6 days is a Sunday");

		dt.AddWeek(2);							// Sunday 13 Dec
		CheckClose(dt.WeekDay(), 7, 0, "AddWeek keeps the weekday");
	});

	Run("Every step over a long walk matches a fresh Set()", []{
		Section("Every step over a long walk matches a fresh Set()");
		// Edge: cross month, year and a leap day, one day at a time and in
		// odd-sized jumps in both directions.
		Date dt; dt.Set(25, 2, 2028);
		bool allMatch = true;
		for(int i = 0; i < 800; ++i)
		{
			dt.AddDay(1);
			if(dt.WeekDay() != FreshWeekDay(dt)) allMatch = false;
		}
		for(int i = 0; i < 100; ++i)
		{
			dt.AddDay(-13);
			if(dt.WeekDay() != FreshWeekDay(dt)) allMatch = false;
		}
		Check(allMatch, "weekday after AddDay equals the weekday of the same date Set() fresh");
	});

	Run("A rolled value date reports the day it landed on", []{
		Section("A rolled value date reports the day it landed on");
		// The case that exposed it: "0USD" on a Saturday rolls to Monday, and
		// WeekDay() used to still say Saturday.
		Date sat; sat.Set(5, 12, 2026);
		sat.ValueDate("0USD");
		CheckClose(sat.Day(), 7, 0, "Saturday 5 Dec rolls to the 7th");
		CheckClose(sat.WeekDay(), 1, 0, "and the 7th is reported as a Monday -- was Saturday");

		// Christmas 2026 is a Friday; two USD business days later is Tue 29th.
		Date xmas; xmas.Set(25, 12, 2026);
		xmas.ValueDate("2USD");
		CheckClose(xmas.Day(), 29, 0, "2USD from Christmas lands on the 29th");
		CheckClose(xmas.WeekDay(), 2, 0, "which is a Tuesday -- was Friday");
	});

	return Report("date_weekday");
}
