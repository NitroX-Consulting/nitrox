#include "NX_Holidays.h"
#include "NX_Error.h"

#include <string>
#include <cmath>


namespace NitroX
{
	namespace
	{
		// Every weekday test in this file goes through the Julian day number
		// rather than a Date's cached weekday.
		// 1 = Monday ... 7 = Sunday, matching Date::WeekDay().
		int WeekDayOf(long jdn)
		{
			return 1 + (int)(jdn % 7);
		}

		bool IsSaturday(long jdn) { return WeekDayOf(jdn) == 6; }
		bool IsSunday  (long jdn) { return WeekDayOf(jdn) == 7; }

		// ---------------------------------------------------------------------
		// Tabular ("civil") Islamic calendar.
		//
		// The deterministic 30-year cycle with leap years 2, 5, 7, 10, 13, 16,
		// 18, 21, 24, 26 and 29. A linear 354.33-day drift from a fixed anchor
		// would accumulate error without bound (2-3 days within six years).
		//
		// Real AE/SA holidays are announced by the authorities after a moon
		// sighting, so they can still differ from this by a day or so; the
		// observed tables below override it for the years we have.
		// ---------------------------------------------------------------------
		const long kIslamicEpochJdn = 1948439L;

		long HijriToJdn(int hy, int hm, int hd)
		{
			// ceil(29.5 * (hm - 1)) without floating point
			long monthDays = (59L * (hm - 1) + 1) / 2;
			return hd + monthDays + (hy - 1) * 354L + (3L + 11L * hy) / 30L + kIslamicEpochJdn;
		}

		void JdnToHijri(long jdn, int &hy, int &hm, int &hd)
		{
			long l = jdn - 1948440L + 10632L;
			long n = (l - 1) / 10631L;
			l = l - 10631L * n + 354L;
			long j = ((10985L - l) / 5316L) * ((50L * l) / 17719L) + (l / 5670L) * ((43L * l) / 15238L);
			l = l - ((30L - j) / 15L) * ((17719L * j) / 50L) - (j / 16L) * ((15238L * j) / 43L) + 29L;
			hm = (int)((24L * l) / 709L);
			hd = (int)(l - (709L * hm) / 24L);
			hy = (int)(30L * n + j - 30L);
		}

		// Observed first day of Eid al-Fitr (1 Shawwal) and Eid al-Adha
		// (10 Dhu al-Hijjah) in Saudi Arabia, which the UAE has followed in
		// each of these years. Hijri years 1436-1447 = Gregorian 2015-2026.
		//
		// Stored as the Gregorian date so the table can be read and checked by
		// eye. To extend it, append the announced dates and bump
		// kObservedLastHijriYear. Anything outside the range falls back to
		// HijriToJdn above.
		const int kObservedFirstHijriYear = 1436;
		const int kObservedLastHijriYear  = 1447;

		struct ObservedEid
		{
			int fitrY, fitrM, fitrD;	// 1 Shawwal
			int adhaY, adhaM, adhaD;	// 10 Dhu al-Hijjah
		};

		const ObservedEid kObservedEid[] =
		{
			/* 1436 */ { 2015,  7, 17,   2015,  9, 23 },
			/* 1437 */ { 2016,  7,  6,   2016,  9, 11 },
			/* 1438 */ { 2017,  6, 25,   2017,  9,  1 },
			/* 1439 */ { 2018,  6, 15,   2018,  8, 21 },
			/* 1440 */ { 2019,  6,  4,   2019,  8, 11 },
			/* 1441 */ { 2020,  5, 24,   2020,  7, 31 },
			/* 1442 */ { 2021,  5, 13,   2021,  7, 20 },
			/* 1443 */ { 2022,  5,  2,   2022,  7,  9 },
			/* 1444 */ { 2023,  4, 21,   2023,  6, 28 },
			/* 1445 */ { 2024,  4, 10,   2024,  6, 16 },
			/* 1446 */ { 2025,  3, 30,   2025,  6,  6 },
			/* 1447 */ { 2026,  3, 20,   2026,  5, 27 }
		};

		// First day of Eid al-Fitr for a Hijri year, as a Julian day number.
		long EidFitrJdn(int hy)
		{
			if(hy >= kObservedFirstHijriYear && hy <= kObservedLastHijriYear)
			{
				const ObservedEid & e = kObservedEid[hy - kObservedFirstHijriYear];
				Date d; d.Set(e.fitrD, e.fitrM, e.fitrY);
				return d.Julian();
			}
			return HijriToJdn(hy, 10, 1);
		}

		// First day of Eid al-Adha (10 Dhu al-Hijjah); Arafat is the day before.
		long EidAdhaJdn(int hy)
		{
			if(hy >= kObservedFirstHijriYear && hy <= kObservedLastHijriYear)
			{
				const ObservedEid & e = kObservedEid[hy - kObservedFirstHijriYear];
				Date d; d.Set(e.adhaD, e.adhaM, e.adhaY);
				return d.Julian();
			}
			return HijriToJdn(hy, 12, 10);
		}

		// Is jdn inside [start, start + lengthDays - 1] for any Hijri year whose
		// holiday could plausibly fall near it? Two candidate years are enough:
		// a Gregorian year spans at most two Hijri years.
		bool InIslamicHoliday(long jdn, long (*holidayJdn)(int), int lengthDays)
		{
			int hy, hm, hd;
			JdnToHijri(jdn, hy, hm, hd);
			for(int k = -1; k <= 1; ++k)
			{
				long start = holidayJdn(hy + k);
				if(start <= jdn && jdn < start + lengthDays)
					return true;
			}
			return false;
		}

		// A fixed Hijri day-of-year holiday (Islamic New Year, the Prophet's
		// birthday, ...) tested directly on the converted date.
		bool IsHijriDate(long jdn, int hm, int hd)
		{
			int y, m, d;
			JdnToHijri(jdn, y, m, d);
			return (m == hm && d == hd);
		}

		// The UAE moved from a Friday/Saturday weekend to Saturday/Sunday on
		// 1 January 2022. Saudi Arabia remains Friday/Saturday.
		const int kAedWeekendChangeYear = 2022;
	}

	bool Holidays::IsHoliday(const std::string &ccyCode, const NitroX::Date &date )const
	{
		return !(IsOpen(ccyCode, date.Day(), date.Month(), date.Year()));
	}

	bool Holidays::IsHoliday(const std::string &ccyCode, const int& dd, const int& mm, const int& yyyy)const
	{
		return !(IsOpen(ccyCode, dd, mm, yyyy));
	}


	Date Holidays::EasterDay(const int &yyyy)const
	{
		int FirstDig, Remain19, temp;
		int tA, tB, tC, tD, tE;
		int y = yyyy;

		FirstDig = y/100;
		Remain19 = y%19 ;

		temp = (FirstDig - 15)/2 + 202 - 11 * Remain19 ;

		switch (FirstDig)
		{
		case 21: case 24: case 25: case 27: case 28: case 29: case 30: case 31: case 32: case 34: case 35: case 38:
			temp--;
			break;
		case 33: case 36: case 37: case 39: case 40 :
			temp -=2;
			break;
		}
		temp = temp%30 ;

		tA = temp + 21 ;
		if( temp == 29 )tA--;
		if( temp == 28 && Remain19 > 10)tA--;

		tB = (tA - 19)%7;

		tC = (40 - FirstDig)%4 ;
		if( tC == 3)tC++;
		if( tC > 1 )tC++;

		temp = y%100 ;
		tD = (temp + temp / 4) % 7;
		tE = ((20 - tB -tC - tD)%7) + 1 ;

		int d = tA + tE ;
		int m;
		if(d > 31)
		{
			d -= 31;
			m = 4;
		}
		else
			m=3;

		Date res;
		res.Set(d, m, y);
		return res;
	}

	// The four helpers below are part of the public surface. They resolve
	// through the observed-date table and, beyond it, the tabular Islamic
	// calendar.
	// Each returns the occurrence falling inside the given Gregorian year.
	Date Holidays::RamadanDay(const int &yyyy)const
	{
		Date jan1; jan1.Set(1, 1, yyyy);
		int hy, hm, hd;
		JdnToHijri(jan1.Julian(), hy, hm, hd);
		Date res;
		for(int k = 0; k <= 1; ++k)
		{
			res.Set(HijriToJdn(hy + k, 9, 1));
			if(res.Year() == yyyy) return res;
		}
		res.Set(HijriToJdn(hy, 9, 1));
		return res;
	}

	Date Holidays::EidFitrDay(const int &yyyy)const
	{
		Date jan1; jan1.Set(1, 1, yyyy);
		int hy, hm, hd;
		JdnToHijri(jan1.Julian(), hy, hm, hd);
		Date res;
		for(int k = 0; k <= 1; ++k)
		{
			res.Set(EidFitrJdn(hy + k));
			if(res.Year() == yyyy) return res;
		}
		res.Set(EidFitrJdn(hy));
		return res;
	}

	Date Holidays::EidAdhaDay(const int &yyyy)const
	{
		Date jan1; jan1.Set(1, 1, yyyy);
		int hy, hm, hd;
		JdnToHijri(jan1.Julian(), hy, hm, hd);
		Date res;
		for(int k = 0; k <= 1; ++k)
		{
			res.Set(EidAdhaJdn(hy + k));
			if(res.Year() == yyyy) return res;
		}
		res.Set(EidAdhaJdn(hy));
		return res;
	}

	Date Holidays::MuslimNewYearDay(const int &yyyy)const
	{
		Date jan1; jan1.Set(1, 1, yyyy);
		int hy, hm, hd;
		JdnToHijri(jan1.Julian(), hy, hm, hd);
		Date res;
		for(int k = 0; k <= 1; ++k)
		{
			res.Set(HijriToJdn(hy + k, 1, 1));
			if(res.Year() == yyyy) return res;
		}
		res.Set(HijriToJdn(hy, 1, 1));
		return res;
	}

	// Equinox day in JST by the standard approximation. Distinct constants
	// apply before and after 1980; valid 1900-2099. A fixed 20 March /
	// 23 September would be a day off in some years.
	int Holidays::VernalEquinoxDay(const int &yyyy)const
	{
		double v;
		if(yyyy > 1979)
			v = 20.8431 + 0.242194 * (yyyy - 1980) - (int)((yyyy - 1980) / 4);
		else
			v = 20.8357 + 0.242194 * (yyyy - 1980) - (int)((yyyy - 1983) / 4);
		return (int)v;
	}

	int Holidays::AutumnEquinoxDay(const int &yyyy)const
	{
		double v;
		if(yyyy > 1979)
			v = 23.2488 + 0.242194 * (yyyy - 1980) - (int)((yyyy - 1980) / 4);
		else
			v = 23.2588 + 0.242194 * (yyyy - 1980) - (int)((yyyy - 1983) / 4);
		return (int)v;
	}

	// Japanese national holidays as the law defines them, before the substitute
	// and citizens'-holiday rules are applied.
	bool Holidays::IsJpyNationalHoliday(const Date &dt)const
	{
		int day   = dt.Day();
		int month = dt.Month();
		int year  = dt.Year();
		int weekday = WeekDayOf(dt.Julian());

		switch(month)
		{
		case 1:
			if(day == 1) return true;							// New Year's Day
			if(weekday == 1 && day > 7 && day <= 14) return true;		// Coming of Age Day, 2nd Monday
			break;
		case 2:
			if(day == 11) return true;							// National Foundation Day
			if(day == 23 && year >= 2020) return true;			// Emperor's Birthday (Naruhito)
			break;
		case 3:
			if(day == VernalEquinoxDay(year)) return true;		// Vernal Equinox
			break;
		case 4:
			if(day == 29) return true;							// Showa Day
			break;
		case 5:
			if(day == 3 || day == 4 || day == 5) return true;	// Golden Week
			break;
		case 7:
			// Marine Day: 3rd Monday, moved for the Tokyo Olympics.
			if(year == 2020) { if(day == 23) return true; }
			else if(year == 2021) { if(day == 22) return true; }
			else if(weekday == 1 && day > 14 && day <= 21) return true;
			// Sports Day was moved into July for the Olympics.
			if(year == 2020 && day == 24) return true;
			if(year == 2021 && day == 23) return true;
			break;
		case 8:
			// Mountain Day, introduced in 2016 and moved for the Olympics.
			if(year >= 2016)
			{
				if(year == 2020) { if(day == 10) return true; }
				else if(year == 2021) { if(day == 8) return true; }
				else if(day == 11) return true;
			}
			break;
		case 9:
			if(weekday == 1 && day > 14 && day <= 21) return true;	// Respect for the Aged Day, 3rd Monday
			if(day == AutumnEquinoxDay(year)) return true;			// Autumnal Equinox
			break;
		case 10:
			// Sports Day, 2nd Monday -- suspended in the two Olympic years.
			if(year != 2020 && year != 2021 && weekday == 1 && day > 7 && day <= 14) return true;
			break;
		case 11:
			if(day == 3 || day == 23) return true;				// Culture Day, Labour Thanksgiving
			break;
		case 12:
			// Emperor's Birthday under Akihito, abolished after his abdication.
			if(day == 23 && year <= 2018) return true;
			break;
		}
		return false;
	}

	// The two Japanese substitute-holiday rules:
	//  - furikae kyujitsu: a national holiday falling on a Sunday is observed on
	//    the next day that is not itself a national holiday;
	//  - kokumin no kyujitsu: a day squeezed between two national holidays is
	//    itself a holiday (this is what closes 22 September in "Silver Week").
	bool Holidays::IsJpyHoliday(const Date &dt)const
	{
		if(IsJpyNationalHoliday(dt)) return true;

		long jdn = dt.Julian();

		// Substitute holiday: walk back over consecutive national holidays and
		// see whether the run starts on a Sunday.
		if(!IsSunday(jdn))
		{
			Date probe;
			for(long back = jdn - 1; back > jdn - 8; --back)
			{
				probe.Set(back);
				if(!IsJpyNationalHoliday(probe)) break;
				if(IsSunday(back)) return true;
			}
		}

		// Citizens' holiday: a single non-holiday weekday between two holidays.
		if(!IsSunday(jdn) && !IsSaturday(jdn))
		{
			Date prev, next;
			prev.Set(jdn - 1);
			next.Set(jdn + 1);
			if(IsJpyNationalHoliday(prev) && IsJpyNationalHoliday(next)) return true;
		}

		return false;
	}

	int Holidays::ValidUntil(const std::string &ccyCode)const
	{
		if(ccyCode=="AED" || ccyCode=="aed" || ccyCode=="SAR" || ccyCode=="sar")
		{
			// The last Gregorian year covered by kObservedEid.
			return kObservedEid[kObservedLastHijriYear - kObservedFirstHijriYear].adhaY;
		}
		if(ccyCode=="USD" || ccyCode=="usd" || ccyCode=="EUR" || ccyCode=="eur"
		|| ccyCode=="GBP" || ccyCode=="gbp" || ccyCode=="JPY" || ccyCode=="jpy"
		|| ccyCode=="MXN" || ccyCode=="mxn" || ccyCode=="MEX" || ccyCode=="mex")
		{
			return 0;	// rule-based, no horizon
		}
		return -1;		// unknown code: IsOpen refuses it
	}

	bool Holidays::IsOpen(const std::string &ccyCode, const int& dd, const int& mm, const int& yyyy)const
	{
		// Reason: an unrecognised code (CHF, CAD, AUD, a typo) would fall
		// through every branch below and silently mean "weekends only", so a
		// schedule rolled on an unimplemented calendar would look right.
		if(ValidUntil(ccyCode) < 0)
			throw NitroX::Error("Error : unknown holiday calendar \"" + ccyCode
				+ "\". Known: USD, EUR, GBP, JPY, MXN (or MEX), AED, SAR -- upper or lower case. "
				  "Use an empty calendar for weekends only.");

		int day = dd;
		int month = mm;
		int year = yyyy;

		Date tmpDt;
		tmpDt.Set(day, month, year);

		long jdn = tmpDt.Julian();
		int weekday = tmpDt.WeekDay();

		// Weekends. The UAE switched from Friday/Saturday to Saturday/Sunday on
		// 1 January 2022; Saudi Arabia is still Friday/Saturday.
		if (ccyCode=="AED" || ccyCode=="aed")
		{
			if(year >= kAedWeekendChangeYear)
			{
				if (weekday == 6 || weekday == 7) return false;
			}
			else
			{
				if (weekday == 5 || weekday == 6) return false;
			}
		}
		else if (ccyCode=="SAR" || ccyCode=="sar")
		{
			if (weekday == 5 || weekday == 6) return false;		//Friday/Saturday weekend
		}
		else
		{
			if (weekday == 6 || weekday == 7) return false;		//Saturday/Sunday weekend
		}

		if(ccyCode=="USD" || ccyCode=="usd")
		{
			// Federal Reserve calendar: a holiday falling on a Sunday is observed
			// on the Monday; a holiday falling on a Saturday is not observed.
			switch(month)
			{
			case 1:
				if(day==1)						//New Year's Day
					return false;
				if(weekday==1)					//a Monday in January, and ...
				{
					if(day==2)					//... Monday the 2nd, so the 1st was a Sunday and today is the observed holiday
						return false;
					if(day>=15 && day<=21)		//... the 3rd Monday, which always falls between the 15th and the 21st: Martin Luther King Day
						return false;
				}
				break;
			case 2:
				if(weekday==1 && day>=15 && day<=21)	//3rd Monday of February: Presidents' Day
					return false;
				break;
			case 5:
				if(weekday==1 && day>=25 && day<=31)	//last Monday of May: Memorial Day
					return false;
				break;
			case 6:
				// Juneteenth, a federal holiday since 2021 and a Federal Reserve
				// bank holiday from 2022 onwards.
				if(year >= 2022)
				{
					if(day==19)
						return false;
					if(day==20 && weekday==1)	// 19 June fell on a Sunday
						return false;
				}
				break;
			case 7:
				if(day==4)						//Independence Day
					return false;
				if(day==5 && weekday==1)		//4 July on a Sunday is observed on the Monday; on a Saturday it is not observed
					return false;
				break;
			case 9:
				if(weekday==1 && day>=1 && day<=7)	//1st Monday of September: Labor Day
					return false;
				break;
			case 10:
				if(weekday==1 && day>=8 && day<=14)	//2nd Monday of October: Columbus Day
					return false;
				break;
			case 11:
				if(day==11)					//11 November: Veterans Day
					return false;
				if(day==12 && weekday==1)	//11 November on a Sunday is observed on the 12th; on a Saturday it is not observed
					return false;
				if(weekday==4 && day>=22 && day<=28)	//4th Thursday of November: Thanksgiving
					return false;
				break;
			case 12:
				if(day==25)					//Christmas Day
					return false;
				if(day==26 && weekday==1)	//Christmas on a Sunday is observed on the Monday; on a Saturday it is not observed
					return false;
				break;
			};
			return true;
		};

		if(ccyCode=="EUR" || ccyCode=="eur")
		{
			// TARGET2, which is the calendar that matters for EUR settlement:
			// exactly six closing days (New Year's Day, Good Friday, Easter
			// Monday, 1 May, 25 and 26 December) and no Monday substitutes,
			// unlike the UK calendar.
			if(month==1 && day==1) return false;					// New Year's Day
			if(month==5 && day==1) return false;					// Labour Day
			if(month==12 && (day==25 || day==26)) return false;		// Christmas, 26 December

			if(month==3 || month==4)
			{
				Date easter = this->EasterDay(year);
				Date goodFriday; goodFriday.Set(easter.Julian() - 2);
				Date easterMonday; easterMonday.Set(easter.Julian() + 1);
				if(tmpDt == goodFriday || tmpDt == easterMonday) return false;
			}
			return true;
		};

		if(ccyCode=="GBP" || ccyCode=="gbp")
		{
			Date easter = this->EasterDay(year);
			Date easterFriday; easterFriday.Set(easter.Julian() - 2);
			Date easterMonday; easterMonday.Set(easter.Julian() + 1);
			switch(month)
			{
			case 1:
				if(day==1)		//New Year's Day
					return false;
				if(weekday==1 && (day==2 || day==3)) //1 January on a weekend is observed on the Monday
					return false;
				break;
			case 3: case 4:
				if(tmpDt == easterFriday || tmpDt == easterMonday)	//Good Friday and Easter Monday
					return false;
				break;
			case 5:
				if(weekday==1)
				{
					if(day<= 7)		//1st Monday of May: May Day
						return false;
					if(day>= 25)		//last Monday of May: Spring Bank Holiday
						return false;
				};
				break;
			case 8:
				if(weekday==1 && day>= 25)	//last Monday of August: Summer Bank Holiday
					return false;
				break;
			case 12:
				if(day==25)		//Christmas Day
					return false;
				if(day==26)		//always closed: either Boxing Day itself, or Christmas moved off a Sunday
					return false;
				if(weekday==1 || weekday==2)
				{
					if(day==27)		//either Christmas fell on Saturday the 25th and is observed today, or it fell on Sunday and this is the Boxing Day observance
						return false;
					if(day==28)		//Christmas on a Friday or Saturday pushes Boxing Day to here
						return false;
				};
				break;
			};
			return true;
		};

		if(ccyCode=="JPY" || ccyCode=="jpy")
		{
			// Bank holidays on top of the national ones: the New Year period and
			// 31 December. These take no substitute day.
			if(month==1 && (day==2 || day==3)) return false;
			if(month==12 && day==31) return false;

			if(IsJpyHoliday(tmpDt)) return false;
			return true;
		};

		if(ccyCode=="MXN" || ccyCode=="mxn" || ccyCode=="MEX" || ccyCode=="mex")
		{
			// Banxico calendar. Weekdays run 1 = Monday ... 7 = Sunday, and Holy
			// Thursday/Friday move with Easter each year.
			switch(month)
			{
			case 1:
				if(day==1)	//Jan 1st
					return false;
				break;
			case 2:
				if(day<=7 && weekday==1)
					return false;	//Constitution Day, 1st Monday
				break;
			case 3:
				if(weekday==1 && day>14 && day<=21)	//Benito Juarez, 3rd Monday
					return false;
				break;
			case 5:
				if(day== 1)	//Trabajo
					return false;
				break;
			case 9:
				if(day==16 )	//Independencia
					return false;
				break;
			case 11:
				if(weekday==1 && day>14 && day<=21)	//Revolution Day, 3rd Monday
					return false;
				break;
			case 12:
				if(day== 25)	//Christmas
					return false;
				if(day==12)	//Virgen de Guadalupe
					return false;
				// Presidential handover, every six years.
				if(day==1 && (year - 2024) % 6 == 0)
					return false;
				break;
			}
			// Holy Thursday and Good Friday move with Easter.
			if(month==3 || month==4)
			{
				Date easter = this->EasterDay(year);
				if(jdn == easter.Julian() - 3 || jdn == easter.Julian() - 2)
					return false;
			}
			return true;
		};

		if(ccyCode=="AED" || ccyCode=="aed")
		{
			// Eid al-Fitr is taken as 1-3 Shawwal and Eid al-Adha as Arafat
			// (9 Dhu al-Hijjah) plus 10-12 Dhu al-Hijjah. Dates come from the
			// observed table where we have it and from the tabular Islamic
			// calendar beyond it -- see ValidUntil().
			//
			// The March equinox, the June solstice and 31 December are not UAE
			// bank holidays.
			if(InIslamicHoliday(jdn, EidFitrJdn, 3)) return false;
			{
				int hy, hm, hd;
				JdnToHijri(jdn, hy, hm, hd);
				for(int k = -1; k <= 1; ++k)
				{
					long adha = EidAdhaJdn(hy + k);
					if(adha - 1 <= jdn && jdn <= adha + 2) return false;	// Arafat + Eid al-Adha
				}
			}
			if(IsHijriDate(jdn, 1, 1)) return false;			// Islamic New Year
			if(IsHijriDate(jdn, 3, 12)) return false;			// Prophet's birthday

			switch(month)
			{
			case 1:
				if(day==1)	//Jan 1st
					return false;
				break;
			case 11:
				// Commemoration Day was 30 November until 2018.
				if(day==30 && year>=2015 && year<=2018)
					return false;
				break;
			case 12:
				if(day==1 && year>=2019)	//Commemoration Day
					return false;
				if(day==2 || day==3)		//National Day
					return false;
				break;
			}
			return true;
		};

		if(ccyCode=="SAR" || ccyCode=="sar")
		{
			// Saudi Arabia observes longer Eid breaks than the UAE and does not
			// observe the Prophet's birthday or 1 January.
			if(InIslamicHoliday(jdn, EidFitrJdn, 4)) return false;
			{
				int hy, hm, hd;
				JdnToHijri(jdn, hy, hm, hd);
				for(int k = -1; k <= 1; ++k)
				{
					long adha = EidAdhaJdn(hy + k);
					if(adha - 1 <= jdn && jdn <= adha + 3) return false;	// Arafat + Eid al-Adha
				}
			}

			switch(month)
			{
			case 2:
				if(day==22 && year>=2022)	//Founding Day, instituted in 2022
					return false;
				break;
			case 9:
				if(day==23)	//National Day (23 September)
					return false;
				break;
			}
			return true;
		};
	return true;
	}

}
