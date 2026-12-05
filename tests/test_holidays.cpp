// Holiday calendar tests: EUR (TARGET2), USD, MXN, JPY, AED, SAR, Islamic
// holidays, and how unknown calendars are handled.
//
// Every "was" comment gives the wrong result an earlier version of the
// calendars produced, so a reader can see what each check guards against.
// Dates are chosen to
// fall on weekdays wherever possible, so a passing check exercises the holiday
// rule itself and not the weekend test.

#include "nx_test.h"

#include "NX_Date.h"
#include "NX_Holidays.h"

using namespace NitroX;
using namespace nxtest;

namespace
{
	Holidays gCal;

	void Closed(const char* ccy, int d, int m, int y, const char* why)
	{
		char buf[256];
		std::snprintf(buf, sizeof buf, "%s %02d/%02d/%d should be CLOSED (%s)", ccy, d, m, y, why);
		Check(!gCal.IsOpen(ccy, d, m, y), buf);
	}

	void Open(const char* ccy, int d, int m, int y, const char* why)
	{
		char buf[256];
		std::snprintf(buf, sizeof buf, "%s %02d/%02d/%d should be OPEN (%s)", ccy, d, m, y, why);
		Check(gCal.IsOpen(ccy, d, m, y), buf);
	}

	// Guard against the weekend masking a holiday rule: assert the weekday we
	// think we are testing.
	void WeekdayIs(int d, int m, int y, int expected, const char* what)
	{
		Date dt; dt.Set(d, m, y);
		char buf[256];
		std::snprintf(buf, sizeof buf, "%s: %02d/%02d/%d weekday", what, d, m, y);
		CheckClose(dt.WeekDay(), expected, 0, buf);
	}
}

int main()
{
	Run("EUR is TARGET2, not a copy of the UK calendar", []{
		Section("EUR is TARGET2, not a copy of the UK calendar");
		// TARGET2 closes on exactly six days: 1 Jan, Good Friday, Easter Monday,
		// 1 May, 25 Dec and 26 Dec -- with no substitute days at all.
		WeekdayIs(3, 4, 2026, 5, "Good Friday 2026 is a Friday");
		Closed("EUR",  3,  4, 2026, "Good Friday -- was OPEN");
		Closed("EUR",  6,  4, 2026, "Easter Monday -- was OPEN");
		Closed("EUR",  1,  5, 2026, "Labour Day -- was OPEN");
		Closed("EUR", 25, 12, 2026, "Christmas Day");
		Closed("EUR",  1,  1, 2026, "New Year's Day");
		Closed("EUR", 26, 12, 2024, "26 December -- was OPEN");
		WeekdayIs(26, 12, 2024, 4, "26 Dec 2024 is a Thursday");
		// TARGET2 has no substitutes: these two were wrongly closed.
		Open("EUR",  2,  1, 2023, "no substitute for a Sunday 1 Jan -- was closed");
		Open("EUR", 27, 12, 2021, "no substitute for a weekend Christmas -- was closed");
		Open("EUR",  7,  4, 2026, "ordinary Tuesday after Easter");
	});

	Run("USD Juneteenth", []{
		Section("USD Juneteenth");
		Closed("USD", 19,  6, 2026, "Juneteenth, a Friday -- was OPEN");
		Closed("USD", 19,  6, 2025, "Juneteenth, a Thursday -- was OPEN");
		WeekdayIs(19, 6, 2025, 4, "19 Jun 2025 is a Thursday");
		Closed("USD", 20,  6, 2022, "Juneteenth observed, 19 Jun 2022 was a Sunday -- was OPEN");
		// Not a Federal Reserve holiday before 2022.
		Open("USD", 19,  6, 2019, "Juneteenth not yet a bank holiday");
		WeekdayIs(19, 6, 2019, 3, "19 Jun 2019 is a Wednesday");
		// Unchanged behaviour elsewhere in the USD calendar.
		Closed("USD",  4,  7, 2025, "Independence Day");
		Closed("USD", 26,  5, 2025, "Memorial Day, last Monday of May");
		Closed("USD", 27, 11, 2025, "Thanksgiving, 4th Thursday");
	});

	Run("MXN uses Monday, and Easter is not frozen at 2012", []{
		Section("MXN uses Monday, and Easter is not frozen at 2012");
		WeekdayIs(2, 2, 2026, 1, "2 Feb 2026 is a Monday");
		Closed("MXN",  2,  2, 2026, "Constitution Day, 1st Monday -- was OPEN");
		Open  ("MXN",  3,  2, 2026, "Tuesday is not a holiday -- was closed");
		Closed("MXN", 16,  3, 2026, "Benito Juarez, 3rd Monday of March");
		Closed("MXN", 16, 11, 2026, "Revolution Day, 3rd Monday of November");
		// Holy Thursday / Good Friday now track Easter instead of 5-6 April.
		Closed("MXN",  2,  4, 2026, "Holy Thursday -- was OPEN");
		Closed("MXN",  3,  4, 2026, "Good Friday -- was OPEN");
		Open  ("MXN",  6,  4, 2026, "6 April is not a holiday once Easter moves");
		Closed("MXN", 16,  9, 2026, "Independence Day");
		Closed("MXN", 12, 12, 2026, "Virgen de Guadalupe");
	});

	Run("JPY equinoxes, holiday changes and the two missing rules", []{
		Section("JPY equinoxes, holiday changes and the two missing rules");
		// The equinox is computed, not fixed at 20 March / 23 September.
		Closed("JPY", 20,  3, 2024, "vernal equinox 2024 is 20 March");
		Closed("JPY", 20,  3, 2025, "vernal equinox 2025 is 20 March");
		Closed("JPY", 23,  9, 2025, "autumn equinox 2025 is 23 September");
		WeekdayIs(23, 9, 2025, 2, "23 Sep 2025 is a Tuesday");
		// 2020 is the clean case: the equinox falls on Tuesday 22 September and
		// Wednesday the 23rd is an ordinary business day. The old fixed 23 September
		// closed the wrong one of the two.
		Closed("JPY", 22,  9, 2020, "autumn equinox 2020 is 22 September -- was OPEN");
		WeekdayIs(22, 9, 2020, 2, "22 Sep 2020 is a Tuesday");
		Open  ("JPY", 23,  9, 2020, "23 September is not the equinox in 2020 -- was closed");
		WeekdayIs(23, 9, 2020, 3, "23 Sep 2020 is a Wednesday");
		Closed("JPY", 22,  9, 2028, "autumn equinox 2028 is 22 September -- was OPEN");
		WeekdayIs(22, 9, 2028, 5, "22 Sep 2028 is a Friday");
		// Emperor's Birthday moved with the abdication.
		Closed("JPY", 23,  2, 2026, "Emperor's Birthday since 2020 -- was OPEN");
		Open  ("JPY", 23, 12, 2026, "23 December abolished after 2018 -- was closed");
		Closed("JPY", 23, 12, 2016, "23 December was still the Emperor's Birthday");
		// Mountain Day, introduced in 2016.
		Closed("JPY", 11,  8, 2026, "Mountain Day -- was OPEN");
		Open  ("JPY", 11,  8, 2014, "Mountain Day did not exist before 2016");
		// Substitute holiday (furikae kyujitsu).
		Closed("JPY",  6,  5, 2026, "substitute for Sunday 3 May -- was OPEN");
		WeekdayIs(6, 5, 2026, 3, "6 May 2026 is a Wednesday");
		Closed("JPY", 22,  3, 2027, "substitute for the Sunday 21 March equinox -- was OPEN");
		// Citizens' holiday (kokumin no kyujitsu): Silver Week 2026.
		Closed("JPY", 21,  9, 2026, "Respect for the Aged Day, 3rd Monday");
		Closed("JPY", 22,  9, 2026, "citizens' holiday between two holidays -- was OPEN");
		Closed("JPY", 23,  9, 2026, "autumn equinox");
		// Bank holidays around the New Year.
		Closed("JPY", 31, 12, 2026, "31 December is a bank holiday -- was OPEN");
		Closed("JPY",  2,  1, 2026, "New Year bank holiday");
	});

	Run("AED weekend moved to Sat/Sun in 2022", []{
		Section("AED weekend moved to Sat/Sun in 2022");
		Closed("AED", 20,  9, 2026, "Sunday is now a weekend -- was OPEN");
		Open  ("AED", 18,  9, 2026, "Friday is now a business day -- was closed");
		// ... and was Fri/Sat before the change.
		Open  ("AED", 19,  9, 2021, "Sunday was a business day before 2022");
		Closed("AED", 17,  9, 2021, "Friday was a weekend before 2022");
		// Astronomical dates are not bank holidays and were wrongly closed.
		Open  ("AED", 21,  6, 2027, "June solstice is not a holiday -- was closed");
		Open  ("AED", 31, 12, 2027, "31 December is not a holiday -- was closed");
		WeekdayIs(31, 12, 2027, 5, "31 Dec 2027 is a Friday");
		// Real UAE holidays.
		Closed("AED",  1, 12, 2026, "Commemoration Day");
		Closed("AED",  2, 12, 2026, "National Day");
		Closed("AED",  3, 12, 2026, "National Day");
		Closed("AED",  1,  1, 2026, "New Year's Day");
	});

	Run("SAR national and founding days", []{
		Section("SAR national and founding days");
		Closed("SAR", 23,  9, 2026, "National Day is 23 September -- was OPEN");
		Open  ("SAR", 22,  9, 2026, "22 September is not National Day -- was closed");
		WeekdayIs(23, 9, 2026, 3, "23 Sep 2026 is a Wednesday");
		Closed("SAR", 22,  2, 2026, "Founding Day, instituted in 2022 -- was OPEN");
		Open  ("SAR", 22,  2, 2021, "Founding Day did not exist before 2022");
		Open  ("SAR", 21,  6, 2027, "June solstice is not a holiday -- was closed");
		// Saudi Arabia keeps the Friday/Saturday weekend.
		Closed("SAR", 18,  9, 2026, "Friday is a weekend in Saudi Arabia");
		Open  ("SAR", 20,  9, 2026, "Sunday is a business day in Saudi Arabia");
	});

	Run("Islamic holidays come from observed dates, not a linear drift", []{
		Section("Islamic holidays come from observed dates, not a linear drift");
		// Eid al-Fitr 1447 was observed on 20 March 2026; the old linear drift from
		// a 2018 anchor put it days early and the error grew without bound.
		{
			Date fitr = gCal.EidFitrDay(2026);
			CheckClose(fitr.Day(),   20, 0, "Eid al-Fitr 2026 day");
			CheckClose(fitr.Month(),  3, 0, "Eid al-Fitr 2026 month");
			Date adha = gCal.EidAdhaDay(2026);
			CheckClose(adha.Day(),   27, 0, "Eid al-Adha 2026 day");
			CheckClose(adha.Month(),  5, 0, "Eid al-Adha 2026 month");
			Date adha24 = gCal.EidAdhaDay(2024);
			CheckClose(adha24.Day(),  16, 0, "Eid al-Adha 2024 day");
			CheckClose(adha24.Month(), 6, 0, "Eid al-Adha 2024 month");
		}
		Closed("SAR", 23,  3, 2026, "inside the Eid al-Fitr break");
		Open  ("SAR", 24,  3, 2026, "just after the Eid al-Fitr break");
	});

	Run("ValidUntil reports the data horizon", []{
		Section("ValidUntil reports the data horizon");
		Check(gCal.ValidUntil("SAR") == 2026, "SAR horizon is the last observed Eid year");
		Check(gCal.ValidUntil("AED") == 2026, "AED horizon is the last observed Eid year");
		Check(gCal.ValidUntil("EUR") == 0,    "EUR is rule-based, no horizon");
		Check(gCal.ValidUntil("CHF") == -1,   "CHF is not implemented, so it has no horizon");
	});

	Run("Unknown calendars are refused; empty means weekends", []{
		Section("Unknown calendars are refused; empty means weekends");
		Date sat; sat.Set(5, 12, 2026);
		Date sun; sun.Set(6, 12, 2026);
		Date mon; mon.Set(7, 12, 2026);
		WeekdayIs(5, 12, 2026, 6, "the Saturday");
		WeekdayIs(6, 12, 2026, 7, "the Sunday");

		// Was: "" -> every day open, so Bermudan schedules landed on Saturdays.
		Check(!sat.IsOpen(""), "empty calendar: Saturday is closed");
		Check(!sun.IsOpen(""), "empty calendar: Sunday is closed");
		Check( mon.IsOpen(""), "empty calendar: Monday is open");
		Date xmas; xmas.Set(25, 12, 2026);
		Check( xmas.IsOpen(""), "empty calendar: no holidays, Christmas (a Friday) is open");

		// Was: an unknown code silently meant weekends only.
		CheckThrows([&]{ mon.IsOpen("CHF"); }, "unknown holiday calendar \"CHF\"", "CHF is refused");
		CheckThrows([&]{ mon.IsOpen("USDCAD"); }, "\"CAD\"", "an unknown code inside a list is refused");
		CheckThrows([&]{ gCal.IsOpen("AUD", 7, 12, 2026); }, "unknown holiday calendar", "Holidays::IsOpen refuses it too");
		CheckThrows([&]{ mon.IsOpen("Usd"); }, "unknown holiday calendar", "mixed case is not a known spelling");

		// Was: a length not a multiple of 3 dropped its tail ("USD,EUR" -> USD, ",EU").
		CheckThrows([&]{ mon.IsOpen("USD,EUR"); }, "3-letter codes", "a separator is refused");
		CheckThrows([&]{ mon.IsOpen("D"); }, "3-letter codes", "a one-letter calendar is refused");

		// The known codes, both cases, still work.
		CheckNoThrow([&]{ mon.IsOpen("USDEURGBPJPYMXNMEXAEDSAR"); }, "every known code is accepted");
		CheckNoThrow([&]{ mon.IsOpen("usdeur"); }, "lower case is accepted");

		// A business-day rule carries its calendar after the count: "0D" is refused
		// now, as its "D" is no calendar; "0" alone is today with weekends rolled.
		Date d1 = sat;
		CheckThrows([&]{ d1.ValueDate("0D"); }, "3-letter codes", "the rule \"0D\" is refused");
		Date d2 = sat;
		d2.ValueDate("0");
		Check(d2 == mon, "the rule \"0\" rolls a Saturday to Monday");
		Date d3 = sat;
		d3.ValueDate("2USD");
		Check(d3.Day() == 8 && d3.Month() == 12, "\"2USD\" from a Saturday is the Tuesday");
	});

	Run("Unchanged calendars stay unchanged", []{
		Section("Unchanged calendars stay unchanged");
		// GBP was not in scope; these guard against collateral damage.
		Closed("GBP", 25, 12, 2026, "Christmas Day");
		Closed("GBP", 28, 12, 2026, "Boxing Day substitute");
		Closed("GBP",  3,  4, 2026, "Good Friday");
		Closed("GBP",  4,  5, 2026, "May Day, 1st Monday");
		Closed("GBP", 25,  5, 2026, "Spring Bank Holiday, last Monday");
		Closed("GBP", 31,  8, 2026, "Summer Bank Holiday, last Monday");
	});

	Run("Multi-currency calendars still intersect (Date::IsOpen)", []{
		Section("Multi-currency calendars still intersect (Date::IsOpen)");
		{
			Date dt; dt.Set(3, 4, 2026);	// Good Friday: EUR and GBP closed, USD open
			Check(!dt.IsOpen("EUR"),    "EUR closed on Good Friday");
			Check( dt.IsOpen("USD"),    "USD open on Good Friday");
			Check(!dt.IsOpen("USDEUR"), "USDEUR closed when either is closed");
		}
	});

	return Report("holidays");
}
