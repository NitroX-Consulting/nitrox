#ifndef __NX_HOLIDAYS_H__
#define __NX_HOLIDAYS_H__

#include <vector>
#include <string>


#include "NX_Date.h"

namespace NitroX
{
	class Date;
	class Holidays
	{
	public:
		bool IsHoliday(const std::string &ccyCode, const NitroX::Date &date )const;
		bool IsHoliday(const std::string &ccyCode, const int& dd, const int& mm, const int& yyyy)const;
		Date EasterDay(const int &yyyy)const;
		Date RamadanDay(const int &yyyy)const;
		Date EidFitrDay(const int &yyyy)const;
		Date EidAdhaDay(const int &yyyy)const;
		Date MuslimNewYearDay(const int &yyyy)const;
		bool IsOpen(const std::string &ccyCode, const int& dd, const int& mm, const int& yyyy)const;

		// Last Gregorian year for which this calendar rests on published dates
		// rather than on an arithmetic approximation. Returns 0 for a calendar
		// that is purely rule-based and therefore has no horizon, and -1 for an
		// unrecognised currency code, which IsOpen refuses with an error
		// rather than silently treating it as "weekends only".
		//
		// AED and SAR are the calendars with a real horizon: their Islamic
		// holidays are fixed by announcement, not by computation. Beyond the
		// horizon this class falls back to the tabular Islamic calendar, which
		// our own check against published Saudi dates for 2015-2026 puts within
		// 0 to 2 days, always late, never early.
		int ValidUntil(const std::string &ccyCode)const;

	private:
		// Vernal / autumnal equinox as observed in Japan (JST), by the standard
		// approximation. Valid 1900-2099.
		int VernalEquinoxDay(const int &yyyy)const;
		int AutumnEquinoxDay(const int &yyyy)const;

		// Japanese national holidays as defined by law, WITHOUT the substitute
		// and citizens'-holiday rules.
		bool IsJpyNationalHoliday(const Date &dt)const;
		// ... and with them (furikae kyujitsu and kokumin no kyujitsu).
		bool IsJpyHoliday(const Date &dt)const;
	};
}

#endif /* __NX_HOLIDAYS_H__ */
