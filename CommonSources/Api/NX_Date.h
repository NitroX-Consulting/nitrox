#ifndef __NX_DATE_H__
#define __NX_DATE_H__

// std lib includes :
#include <string>

#include "NX_Holidays.h"

namespace NitroX
{
	class Holidays;
	class Date
	{
	private:
		// A default-constructed Date is Excel serial 0 (30-Dec-1899, julian
		// 2415019), with every member consistent with that, so an unset date
		// never compares, subtracts or sorts as uninitialised memory. Serial 0
		// is also what a blank date cell becomes on its way in from Excel.
		int mDay = 30;
		int mMonth = 12;
		int mYear = 1899;
		long mJulian = 2415019;
		int mWeekDay = 1 + 2415019 % 7;

		void CalcJulian();
		void ReverseJulian();
		int NbDaysInMonth(const int &mm, const int &yy)const;	// Days in month mm of year yy; February follows the leap-year rule.

	public:
		Date(){};
		Date(const int &dd, const int &mm, const int &yyyy);

		int Day()const;		//returns the day as an integer.
		int Month()const;	//returns the month as an integer.
		int Year()const;	//returns the year as an integer (yyyy)	
		long Julian()const;	//returns the serial representaion of the date;
		int WeekDay()const; //returns the day of the week as an integer.

		int LeapYear(const int &yy)const;	// 1 if yy is a leap year, 0 otherwise.

		int NbDaysInMonth()const;

		void AddDay(const int &nbDays=1);
		void AddWeek(const int &nbWeeks=1);
		void AddMonth(const int &nbMonths=1);
		void AddYear(const int &nbYears=1);

		void Set(const int &dd, const int &mm, const int &yyyy);
		void Set(const long &julian);

		bool IsOpen(const std::string &ccyList)const;
		bool IsOpen(const std::string & ccyList, const NitroX::Holidays & holidays)const;
		void Modify(const std::string & rollHolidays, char rollRule);

		void ValueDate(std::string bizzDaysRule, int way=1);

		static Date Today();	//returns the system date.
		static double Coverage(const Date & startdt, const Date & enddt, const std::string & basis);
		static double DiscountFactor(const Date & startdt, const Date & enddt, const double & rate, const std::string & basis);
		static Date GetFutureDate(std::string futCode);
		static std::string GetFutureCode(Date today, int order);
		static Date GetFwdDate(Date today, std::string fwdCode, const std::string & holidayCcy="", const std::string & bizzDaysRule="");
		static Date GetFraInfo(Date today, std::string fraCode, std::string & fraMat);
		static Date TenorMaturity(Date start, std::string tenorCode, std::string valueDateRule, std::string rollHolidays, std::string rollRule);

		bool operator==(const Date& that)const;
		bool operator!=(const Date& that)const;
		bool operator<(const Date& that)const ;
		bool operator>(const Date& that)const ;
		bool operator<=(const Date& that)const;
		bool operator>=(const Date& that)const;

		long operator-(const Date& that)const;

		void SetFromExcel(const long &excelJulian);	// to Set the date with an julian date comming from excel.
		long ExcelJulian() const;				// to return the date coded in excel julian format.
	};
}

#endif /* __NX_DATE_H__ */