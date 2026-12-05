#ifndef __NX_DISCOUNTLOC_ZCCURVE_H__
#define __NX_DISCOUNTLOC_ZCCURVE_H__

#include "NX_Date.h"

namespace NitroX
{
	class ZcCurve
	{
	protected:
		Date mStartDate;
	public:
		ZcCurve(){};
		ZcCurve(const Date & startDate);
		virtual ~ZcCurve(){};

		const Date& StartDate()const;
		void Init(const Date & startDate);
		virtual double DiscountFactor(const Date & date)const=0;
		virtual double DiscountFactor(const Date & toDate, const Date & fromDate)const=0;
	};
}

#endif /* __NX_DISCOUNTLOC_ZCCURVE_H__ */