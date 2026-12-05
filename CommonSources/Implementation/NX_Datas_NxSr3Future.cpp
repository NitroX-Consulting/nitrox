#include "NX_Datas_NxSr3Future.h"
#include "NX_Error.h"

#include <string>

namespace NitroX
{
	namespace
	{
		const char kMonthCodes[] = "FGHJKMNQUVXZ";

		/// The code of the contract three months after the one given, so its
		/// IMM date ends the reference quarter ("Z26" -> "H27").
		std::string QuarterLaterCode(const Date & start)
		{
			int month = start.Month() + 3;
			int year = start.Year();
			if(month > 12)
			{
				month -= 12;
				++year;
			}
			const int yy = year % 100;
			std::string code(1, kMonthCodes[month - 1]);
			code += static_cast<char>('0' + yy / 10);
			code += static_cast<char>('0' + yy % 10);
			return code;
		}
	}

	NxSr3Future::NxSr3Future(const std::string & code, double price, double convexityBp)
		: mCode(code), mPrice(price), mConvexityBp(convexityBp)
	{
		// Reason: GetFutureDate reads the year with atoi, so "Z2x" or "Z" plus
		// junk would quietly become some year; an SR3 code is a month letter
		// and one or two digits, nothing else.
		const bool shapeOk = code.size() >= 2 && code.size() <= 3
			&& code[1] >= '0' && code[1] <= '9'
			&& (code.size() == 2 || (code[2] >= '0' && code[2] <= '9'));
		if(!shapeOk)
			throw NitroX::Error("Error : \"" + code + "\" is not an SR3 contract code: a month letter"
							  " and the year, e.g. \"Z26\".");
		mStart = Date::GetFutureDate(code);	// throws on a letter that is no month code
		mEnd = Date::GetFutureDate(QuarterLaterCode(mStart));
		if(price >= 100.0)
			throw NitroX::Error("Error : the price of " + code + " is " + std::to_string(price)
							  + ": an SR3 price is 100 minus a positive rate in percent.");
	}

	double NxSr3Future::FuturesRate()const
	{
		return this->IsPriced() ? (100.0 - mPrice) / 100.0 : 0.0;
	}

	double NxSr3Future::Forward()const
	{
		return this->IsPriced() ? this->FuturesRate() - mConvexityBp / 10000.0 : 0.0;
	}
}
