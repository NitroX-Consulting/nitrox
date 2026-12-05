#ifndef __NX_DATAS_NXSR3FUTURE_H__
#define __NX_DATAS_NXSR3FUTURE_H__

#include <string>

#include "NX_Date.h"

namespace NitroX
{
	/// One 3M SOFR future (CME SR3), as an OIS curve takes it in.
	///
	/// Its reference quarter runs from the third Wednesday of the contract
	/// month to the third Wednesday three months later (IMM to IMM). The curve
	/// is fitted to the forward over that quarter: the futures rate
	/// (100 - price) less the convexity adjustment, which the caller computes
	/// (the demo workbook uses Ho-Lee from a lognormal vol) and passes in bp.
	///
	/// Reason: as three bare ranges (start, end, forward) passed to
	/// nxData.OisIndex, the sheet could not show one contract as an object,
	/// and a contract was only as well formed as the formulas around it.
	///
	/// A price of zero or less means "not priced" (a blank price cell): the
	/// object still exists, so the sheet shows it, but the curve skips it, as
	/// it skips a blank custom quote.
	class NxSr3Future
	{
	public:
		/// Args:
		///     code: month letter and year, e.g. "Z26" (any case; one or two
		///           year digits, as Date::GetFutureDate reads them).
		///     price: futures price, 100 - rate in percent; <= 0 = not priced.
		///     convexityBp: futures rate minus forward, in bp.
		/// Throws std::string on a code that is not a futures code, or on a
		/// price of 100 or more (a rate of zero or below is not an SR3 quote
		/// this curve can use).
		NxSr3Future(const std::string & code, double price, double convexityBp);

		const std::string & Code()const { return mCode; }
		const Date & StartDate()const { return mStart; }
		const Date & EndDate()const { return mEnd; }
		double Price()const { return mPrice; }
		double ConvexityBp()const { return mConvexityBp; }
		bool IsPriced()const { return mPrice > 0.0; }
		/// The futures rate, (100 - price) / 100, as a decimal; 0 if not priced.
		double FuturesRate()const;
		/// The forward the curve is fitted to: futures rate - convexity; 0 if
		/// not priced.
		double Forward()const;

	private:
		std::string mCode;
		Date mStart;
		Date mEnd;
		double mPrice;
		double mConvexityBp;
	};
}

#endif /* __NX_DATAS_NXSR3FUTURE_H__ */
