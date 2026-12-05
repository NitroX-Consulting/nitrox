#include "NX_Date.h"
#include "NX_Error.h"
#include "NX_StringTools.h"
#include "NX_TimeCompat.h"

#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <string>

namespace
{
	// NitroX::TimeCompat::LocalTime is the thread-safe, portable `localtime`.
	// It lives in NX_TimeCompat.h rather than here: this is currently its only
	// caller, but the library keeps one shared guarded helper, not a file-local one.

	// A business-day rule carries its count as a digit run ("2USD" = spot + 2).
	// `atoi` has undefined behaviour on overflow, and whatever it lands on then
	// drives a one-business-day-at-a-time walk:
	//
	//     while(bizzCount < bizzDays) { AddDay(way); if(IsOpen(ccy)) bizzCount++; }
	//
	// An MSVC build took 520 seconds to return from
	// `ValueDate("12345678901234567890USD")` -- 20 digits -- while clang and
	// gcc happened to land on a value that returned at once. The rule string
	// reaches this from a cell formula, so on Windows that is a hung Excel.
	//
	// Parsing with a range check turns undefined behaviour and an unbounded walk
	// into the error the library already raises for a malformed rule. Ordinary
	// rules are unaffected: the cap is ~16 years of spot lag, and nothing
	// legitimate comes within three orders of magnitude of it.
	const long kMaxBizzDays = 4000;

	int NxParseBizzDays(const std::string & digits)
	{
		errno = 0;
		char * end = nullptr;
		const long parsed = std::strtol(digits.c_str(), &end, 10);

		if(errno != 0 || end == digits.c_str() || parsed < 0 || parsed > kMaxBizzDays)
			throw NitroX::Error(std::string("Date Error -> Date::ValueDate() -> business-day count \"")
			      + digits + "\" is not a usable number of business days");

		return static_cast<int>(parsed);
	}
}

namespace NitroX
{

	void Date::CalcJulian()
	{
		long a = (14-this->mMonth)/12;
		long yy = this->mYear + 4800 - a;
		long mm = this->mMonth + 12 * a - 3;

		this->mJulian = this->mDay + (153 * mm +2)/5 + 365*yy + yy/4 - yy/100 + yy/400 -32045 ;
	}

	void Date::ReverseJulian()
	{
		long aa = this->mJulian + 32044;
		long bb = (4*aa+3)/146097;
		long cc = aa - (146097*bb)/4;
		long dd = (4*cc+3)/1461;
		long ee = cc - (1461*dd)/4;
		long mm = (5*ee+2)/153;

		this->mDay = (int)(1 + ee - (153*mm+2)/5);
		this->mMonth = (int)(mm + 3 - 12*(mm/10));
		this->mYear = (int)(100*bb + dd - 4800 + mm/10) ;
	}

	int Date::NbDaysInMonth(const int &mm, const int &yy)const	// Days in month mm of year yy; February follows the leap-year rule.
	{
		switch (mm)
		{
			case 2:
				return  (28+LeapYear(yy));
				break;

			case 4: case 6: case 9: case 11 :
				return 30;
				break;

			case 1: case 3: case 5: case 7: case 8: case 10: case 12:
				return 31;
				break;

			default :
				return -1 ;
		}
	}

	int Date::NbDaysInMonth()const
	{
		return this->NbDaysInMonth(this->mMonth, this->mYear);
	}

	Date::Date(const int &dd, const int &mm, const int &yyyy)
	{
		this->Set(dd, mm, yyyy);
	}

	int Date::Day()const{return this->mDay;}		//returns the day as an integer.
	int Date::Month()const{return this->mMonth;}	//returns the month as an integer.
	int Date::Year()const{return this->mYear;}	//returns the year as an integer (yyyy)	
	long Date::Julian()const{return this->mJulian;}	//returns the serial representaion of the date;
	int Date::WeekDay()const{return this->mWeekDay;} //returns the day of the week as an integer.

	int Date::LeapYear(const int &yy)const
	/*	The full rule: a year is a leap year if
		- it is later than 1582 (NOT implemented here), and
		- it is divisible by 4, and
		- it is not divisible by 100, unless it is also divisible by 400.
	*/
	{
		if ( yy%4 != 0 ) return 0;
		else 
		{
			if (yy%100 == 0 && yy%400 != 0)return 0;
		}
		return 1;
	}

	void Date::AddDay(const int &nbDays)
	{
		// Reason: go through Set(julian) rather than ReverseJulian() alone, so
		// mWeekDay is recomputed too; otherwise WeekDay() would still report
		// the start date's weekday after AddDay/AddWeek.
		this->Set(this->mJulian + nbDays);
	}

	void Date::AddMonth(const int &nbMonths)
	{
		int mm = this->mMonth;
		int yy = this->mYear;

		yy += nbMonths/12;
		mm += nbMonths%12;

		if(mm > 12)
		{
			mm -=12;
			yy++;
		}

		if(mm < 1)
		{
			mm +=12;
			yy--;
		}

		this->Set(this->mDay, mm, yy);
	}

	void Date::AddWeek(const int &nbWeeks)
	{
		this->AddDay(7*nbWeeks);
	}

	void Date::AddYear(const int &nbYears)
	{
		this->Set(this->mDay, this->mMonth, this->mYear+nbYears);
	}

	void Date::Set(const int &dd, const int &mm, const int &yyyy)
	{
		int truc = 31;
		if(dd>28)
			truc = NbDaysInMonth(mm, yyyy);
		
		if(dd>truc)
			this->mDay=truc;
		else
			this->mDay = dd;

		this->mMonth = mm;
		this->mYear = yyyy;
		this->CalcJulian();
		this->mWeekDay = 1 + (int)this->mJulian%7;
	}
		
	void Date::Set(const long &julian)	
	{
		this->mJulian = julian;
		this->ReverseJulian();
		this->mWeekDay = 1 + (int)this->mJulian%7;
	}

	bool Date::IsOpen(const std::string &ccyList)const
	{
		NitroX::Holidays defaultHolidays;
		return this->IsOpen(ccyList, defaultHolidays);
	}

	bool Date::IsOpen(const std::string & ccyList, const NitroX::Holidays & holidays)const
	{
		// An empty list means weekends only: Saturday and Sunday closed (not
		// "every day open", which would put schedules built with "" on
		// Saturdays). A list whose length is not a multiple of 3 is refused
		// rather than silently losing its tail ("USD,EUR" would read as USD,
		// ",EU" and nothing), and an unrecognised code is refused by
		// Holidays::IsOpen.
		const int nbChar = (int)ccyList.size();
		if(nbChar == 0)
		{
			const int weekDay = 1 + (int)(this->mJulian % 7);	// 1 = Monday ... 7 = Sunday, as Set() computes it
			return weekDay != 6 && weekDay != 7;
		}
		if(nbChar % 3 != 0)
			throw NitroX::Error("Error : holiday calendar \"" + ccyList + "\" is not a list of 3-letter codes such as \"USD\" or \"USDEUR\" (no separators).");

		const int dd = this->Day();
		const int mm = this->Month();
		const int yyyy = this->Year();

		for(int i=0; i<nbChar; i+=3)
		{
			if(holidays.IsHoliday(ccyList.substr(i, 3), dd, mm, yyyy))
				return false;
		}
		return true;
	}

	void Date::Modify(const std::string & rollHolidays, char rollRule)
	{
		if(!IsOpen(rollHolidays))
		{
			Date modifiedDate = (*this);
						
			switch(rollRule)
			{
			case 'p': case 'P':
				while(!modifiedDate.IsOpen(rollHolidays))modifiedDate.AddDay(-1);
				break;
			case 'm': case 'M':
				while(!modifiedDate.IsOpen(rollHolidays))modifiedDate.AddDay(1);
				if(modifiedDate.Month() != this->Month())	// rolling forward crossed into the next month ...
				{
					modifiedDate = (*this);
					modifiedDate.Modify(rollHolidays,'p');		// ... so go back from the original date instead, i.e. preceding.
				}
				break;
			case 'f': case 'F':
				while(!modifiedDate.IsOpen(rollHolidays))modifiedDate.AddDay(1);
				break;
			};
			(*this)=modifiedDate;
		}
	}

	void Date::ValueDate(std::string bizzDaysRule, int way)
	{
		int nbchar = bizzDaysRule.size();
		std::string bizzDaysStr = "";
		std::string ccyList = "";
		char currentChar;
		bool curNum = true;
		bool prevNum = true;

		int i;
		int bizzCount = 0;
		int bizzDays = 0;
		for(i=0; i<nbchar; i++)
		{
			currentChar = bizzDaysRule[i];
			curNum=(currentChar == '0' || currentChar == '1' || currentChar == '2' || currentChar == '3' || currentChar == '4' || currentChar == '5' || currentChar == '6' || currentChar == '7' || currentChar == '8' || currentChar == '9' );
			if(curNum)
			{
				if(prevNum)
					bizzDaysStr += currentChar;
				else
				{	
					if(bizzDaysStr!="")
					{
						bizzDays = NxParseBizzDays(bizzDaysStr);
						bizzCount = 0;
						while(bizzCount < bizzDays)
						{
							this->AddDay(way);
							if(this->IsOpen(ccyList))bizzCount++;
						}
					}
					ccyList = "";
					bizzDaysStr = "";
					bizzDaysStr += currentChar;
				}
			}
			else
			{
				ccyList += currentChar;
			}
			prevNum = curNum;
		}

		if(nbchar>0 && bizzDaysStr != "")
		{	
			bizzDays = NxParseBizzDays(bizzDaysStr);
			bizzCount = 0;
			while(bizzCount < bizzDays)
			{
				this->AddDay(way);
				if(this->IsOpen(ccyList))bizzCount++;
			}
		}
		this->Modify(ccyList, 'f');
	}

	Date Date::Today()
	{
		Date resDt;
		std::tm today{};
		const std::time_t now = std::time(nullptr);

		if(!NitroX::TimeCompat::LocalTime(today, now))throw NitroX::Error("Date Error -> Date::Today() -> the system clock could not be read as a local date");
		resDt.Set(today.tm_mday, today.tm_mon + 1, today.tm_year + 1900);
		return resDt;
	}

	double Date::Coverage(const Date & startdt, const Date & enddt, const std::string & basis)
	{
		int cas = 0;
		double res = 0;

		if (basis == "A5" || basis =="A365") cas = 1;
		else
		{
			if (basis == "AA") cas = 2;
			else
			{
				if (basis == "MM" || basis == "A/360" || basis =="Act/360") cas = 3;
				else
				{
					if (basis == "BB" || basis == "30/360" || basis == "Z" || basis == "z") cas = 6;		//Bond basis: ISDA 30/360, same adjustment as 30U/360.
					else if (basis == "30/360 RAW" || basis == "BB RAW") cas = 4;		//Unadjusted 30/360 (no day-of-month adjustment).
					else
					{
						if(basis == "30E/360") cas = 5;					// Eurobond basis 30E/360
						else
						{
							if (basis == "360/360" || basis == "30U/360") cas = 6;	// BB US 30U/360
							else
							{
								if(basis == "30E/360 ISDA") cas = 7;
								else
								{
									std::string errMsg = "Error : Date::Coverage -> unknown basis code. Allowed codes are A5, A365, AA, MM, A/360, Act/360, BB, 30/360, 30/360 RAW, BB RAW, 30E/360, 360/360, 30U/360 and 30E/360 ISDA ";
									throw NitroX::Error(errMsg);
								}
							};
						};

					};
				};
			};
		};

		int d1 = startdt.Day(), d2 = enddt.Day();
		int m1 = startdt.Month(), m2 = enddt.Month();
		int y1 = startdt.Year(), y2 = enddt.Year();

		switch(cas)
		{
			case 1 :		//A5 Convention exact/365
				res = ((double)(enddt - startdt))/365.0 ;
				break;
			case 2 :		//AA  Actual/Actual ISDA: every calendar year contributes its own days over its own year length.
				if(y1==y2)	// both dates in the same year: the easy case
					res = ((double)(enddt - startdt))/(365.0 + (double)startdt.LeapYear(y1));
				else
				{
					// Splitting only at 1 Jan of the end year would charge every year but the
					// last at the *start* year's length, so a 3-year span would come out as
					// 3.002740 instead of 3. Each year boundary has to be crossed in turn.
					Date endOfFirstYear(1, 1, y1+1);
					Date startOfLastYear(1, 1, y2);
					res = ((double)(endOfFirstYear - startdt)) / (365.0 + (double)startdt.LeapYear(y1));
					res += (double)(y2 - y1 - 1);		// the whole years in between contribute exactly 1 each
					res += ((double)(enddt - startOfLastYear)) / (365.0 + (double)enddt.LeapYear(y2));
				}
				break;
			case 3 :		//MM Money Market -> Exact/360
				res = ((double)(enddt - startdt))/360.0 ;
				break;
			case 4 :		//30/360 RAW: no day adjustment at all. Not a market convention; kept for callers that need the unadjusted count.
				res = ((double)(360 * (y2-y1) + 30 * (m2-m1) + (d2 - d1))) / 360.0 ;
				break;
			case 5 :		// 30E/360 Eurobond basis
				if(d1 == 31) d1 = 30;
				if(d2 == 31) d2 = 30;
				res = ((double)(360 * (y2-y1) + 30 * (m2-m1) + (d2 - d1))) / 360.0 ;
				break;
			case 6 :		//	30U/360 ou 360/360
				if(d1 == 31) d1=30 ;
				if(d2==31 && d1==30) d2=30;		// Only these adjustments: at this level we do not know whether the trade is end-of-month, which is what the February rule would need.
				res = ((double)(360 * (y2-y1) + 30 * (m2-m1) + (d2 - d1))) / 360.0 ;
				break;
			case 7 :		// 30E/360 ISDA
				if(d1 == startdt.NbDaysInMonth(m1, y1)) d1 = 30;
				if(d2 == enddt.NbDaysInMonth(enddt.Month(), enddt.Year())) d2 = 30;

				res = ((double)(360 * (y2-y1) + 30 * (m2-m1) + (d2 - d1))) / 360.0 ;
				break;
		}
		return res;
	}

	double Date::DiscountFactor(const Date & startdt, const Date & enddt, const double & rate, const std::string & basis)
	{
		if (basis == "C" || basis == "Z")	// continuously compounded
		{
			if(basis=="Z")
			{
				double t = Date::Coverage(startdt, enddt, "BB"); // 30/360 here so that whole years give integer powers
				return (1.0/pow(1+rate, t));
			}
			else
				return (exp(-rate*(double)(enddt-startdt)/365.25));
		}
		else
			// Annual compounding for any other basis. Note RateTool::DiscountFactor
			// treats the same code as a SIMPLE rate, 1/(1 + r*cov) -- the two helpers
			// disagree. Do not "align" one to the other without deciding which
			// callers expect which.
			return pow((1+rate),-Date::Coverage(startdt, enddt, basis));
	}


	Date Date::GetFutureDate(std::string futCode)
	{
		char monthCode = futCode[0];
		int month;
		switch (monthCode)
		{
		case 'F': case 'f': month = 1; break;
		case 'G': case 'g': month = 2; break;
		case 'H': case 'h': month = 3; break;
		case 'J': case 'j': month = 4; break;
		case 'K': case 'k': month = 5; break;
		case 'M': case 'm': month = 6; break;
		case 'N': case 'n': month = 7; break;
		case 'Q': case 'q': month = 8; break;
		case 'U': case 'u': month = 9; break;
		case 'V': case 'v': month = 10; break;
		case 'X': case 'x': month = 11; break;
		case 'Z': case 'z': month = 12; break;
		default : 
			std::string errMsg =  "Error : " + futCode + " is not a correct future code.";
			throw NitroX::Error(errMsg);
			break;
		}

		// The year is the one or two characters after the month letter ("H6",
		// "H26"). Reason: reading futCode[1] and futCode[2] unconditionally
		// would run past the end of a one-letter code, so a code with no year
		// is refused.
		if(futCode.size() < 2)
		{
			std::string errMsg =  "Error : " + futCode + " is not a correct future code.";
			throw NitroX::Error(errMsg);
		}
		int year = 2000;
		year += atoi(futCode.substr(1, 2).c_str());
		
		Date res;
		res.Set(1, month, year);
		
		int decal = 0;				// days to add to the 1st of the month to land on the 3rd Wednesday
		int wkDay = res.WeekDay();
		if(wkDay<= 3)decal = 14 + 3 - wkDay;	
		else decal = 21 + 3 - wkDay;
		res.AddDay(decal);
		return res;
	}

	std::string Date::GetFutureCode(Date today, int order)
	{
		int todMM = today.Month();
		int todYY= today.Year()-2000;
		int todDD = today.Day();

		char futMM;
		switch(todMM)
		{
		case 1: case 2: case 3:
			futMM='H';
			break;
		case 4: case 5: case 6:
			futMM='M';
			break;
		case 7: case 8: case 9:
			futMM='U';
			break;
		case 10: case 11: case 12:
			futMM='Z';
			break;
		// Reason: a Date whose month is outside 1-12 (Set does not validate it)
		// would otherwise leave futMM uninitialised and build a code from it
		// (MSVC warning C4701).
		default:
			throw NitroX::Error(std::string("Error : month ") + StringTool::intToString(todMM) + " is not a valid month in Date::GetFutureCode.");
		}
		std::string futCode = "";
		futCode += futMM ;
		futCode += StringTool::intToString(todYY);
		Date futDt = Date::GetFutureDate(futCode);
		if(futDt<=today)
		{
			switch(futMM)
			{
			case 'H':
				futMM = 'M';
				break;
			case 'M':
				futMM = 'U';
				break;
			case 'U':
				futMM = 'Z';
				break;
			case 'Z':
				futMM = 'H';
				todYY +=1;
				break;
			}
			futCode = "";
			futCode += futMM ;
			futCode += StringTool::intToString(todYY);
		}
		if(order<=1)return futCode;

		futDt = Date::GetFutureDate(futCode);
		futDt.AddMonth(3*(order-1));

		int futMonth = futDt.Month();
		int futYY = futDt.Year()-2000;
		switch(futMonth)
		{
		case 1: case 2: case 3:
			futMM='H';
			break;
		case 4: case 5: case 6:
			futMM='M';
			break;
		case 7: case 8: case 9:
			futMM='U';
			break;
		case 10: case 11: case 12:
			futMM='Z';
			break;
		default:
			throw NitroX::Error(std::string("Error : month ") + StringTool::intToString(futMonth) + " is not a valid month in Date::GetFutureCode.");
		}
		futCode = "";
		futCode += futMM ;
		futCode += StringTool::intToString(futYY);
		return futCode;
	}

	Date Date::GetFwdDate(Date today, std::string fwdCode, const std::string & holidayCcy, const std::string & bizzDaysRule)
	{
		if(fwdCode=="")return today;
		if(fwdCode == "ON" || fwdCode == "on")	//overnight
		{
			return GetFwdDate(today, "1D", holidayCcy);
		}
		if(fwdCode == "TN" || fwdCode == "tn")	//tom-next
		{
			NitroX::Date tomorrow = today;
			tomorrow.AddDay();
			tomorrow.Modify(holidayCcy, 'f');
			return GetFwdDate(tomorrow, "1D", holidayCcy);
		}

		if(fwdCode == "SN" || fwdCode == "sn")	//spot-next
		{
			NitroX::Date valueDate = today;
			valueDate.ValueDate(bizzDaysRule);
			return GetFwdDate(valueDate, "1D", holidayCcy);
		}

		Date res;
		char firstChar = fwdCode[0];
		switch(firstChar)
		{
		case '0': case '1': case '2': case '3': case '4': case '5': case '6': case '7': case '8': case '9':
			{
			res = today;
			fwdCode = StringTool::arrangeMatCode(fwdCode);
			std::string buff = fwdCode;
			int nbchar = buff.size();
			char matTp = buff[nbchar-1];
			// Parsed from a std::string, not a fixed char buffer: the code comes
			// straight from a cell and can be any length.
			int matNb = atoi(buff.substr(0, nbchar-1).c_str());
			switch(matTp)
				{
				case 'B': case 'b':
					{
					std::string bizzDayRule = StringTool::intToString(matNb) + holidayCcy;
					res.ValueDate(bizzDayRule);
					}
					break;
				case 'D': case 'd':
					res.AddDay(matNb);
					break;
				case 'W': case 'w':
					res.AddWeek(matNb);
					break;
				case 'Y': case 'y':
					res.AddYear(matNb);
					break;
				case 'M': case 'm':
					res.AddMonth(matNb);
					break;
				case '*':	// Mexican TIIE: 28-day periods
					res.AddDay(28*matNb);
					break;
				}
			break;
			}
		default :	// a futures code
			res = Date::GetFutureDate(fwdCode);
			break;
		}
		return res;
	}


	Date Date::GetFraInfo(Date today, std::string fraCode, std::string & fraMat)
	{
		Date res;
		char firstChar = fraCode[0];
		switch(firstChar)
		{
		case '0': case '1': case '2': case '3': case '4': case '5': case '6': case '7': case '8': case '9':
			break;
		default :	// a futures code
			if(fraMat=="")fraMat = "3M";
			return Date::GetFutureDate(fraCode);
			break;
		}
		// reaching here means the code parsed as a FRA, not a future

		// Reason: a code starting with a digit is only a FRA if it reads
		// <start>x<end> in months, end after start. Anything else -- a plain
		// tenor such as "1M" above all -- is refused here with a clear message,
		// rather than being read as start 1, end 0 and failing much later as
		// "-1M is not a correct future code". Each half may carry a trailing M,
		// which workbooks may use.
		const auto months = [](const std::string& part, int& out) {
			std::string digits = part;
			if (!digits.empty() && (digits.back() == 'M' || digits.back() == 'm'))
				digits.pop_back();
			if (digits.empty() || digits.size() > 3)
				return false;
			for (char c : digits)
				if (c < '0' || c > '9')
					return false;
			out = std::stoi(digits);
			return true;
		};
		const std::size_t cross = fraCode.find_first_of("xX");
		int startcode = 0;
		int endcode = 0;
		if (cross == std::string::npos
			|| !months(fraCode.substr(0, cross), startcode)
			|| !months(fraCode.substr(cross + 1), endcode)
			|| endcode <= startcode)
		{
			throw NitroX::Error("Error : FRA code \"" + fraCode
							  + "\" is not of the form AxB, start and end in months with"
								" B after A (e.g. \"0x3\", \"3x6\"), nor a future code.");
		}

		res = today;
		res.AddMonth(startcode);	// add the months to today before applying the value-date rule

		fraMat = std::to_string(endcode - startcode) + "M";

		return res;
	}

	Date Date::TenorMaturity(NitroX::Date start, std::string tenorCode, std::string valueDateRule, std::string rollHolidays, std::string rollRule)
	{
		if(valueDateRule!="")start.ValueDate(valueDateRule);
		Date res = GetFwdDate(start, tenorCode);
		if(rollRule!="")res.Modify(rollHolidays, rollRule[0]);
		return res;
	}

	bool Date::operator==(const Date& that)const{return this->mJulian==that.mJulian;}
	bool Date::operator!=(const Date& that)const{return this->mJulian!=that.mJulian;}
	bool Date::operator<(const Date& that)const {return this->mJulian<that.mJulian;}
	bool Date::operator>(const Date& that)const {return this->mJulian>that.mJulian;}
	bool Date::operator<=(const Date& that)const{return this->mJulian<=that.mJulian;}
	bool Date::operator>=(const Date& that)const{return this->mJulian>=that.mJulian;}

	long Date::operator-(const Date& that)const{return this->mJulian-that.mJulian;}

	void Date::SetFromExcel(const long &excelJulian)
	{
		this->Set(excelJulian+2415019);
	}

	long Date::ExcelJulian() const
	{
		return this->Julian() - 2415019;
	}
}
