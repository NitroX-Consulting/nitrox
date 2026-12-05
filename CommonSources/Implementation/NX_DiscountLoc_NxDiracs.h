#ifndef __NX_DISCOUNTLOC_NXDIRACS_H__
#define __NX_DISCOUNTLOC_NXDIRACS_H__

#include "NX_Date.h"

#include <string>
#include <vector>

#include "NX_SmartVector_NxSmartVectorImp.h"	// uses the SmartVector implementation directly
#include "NX_DiscountLoc_ZcCurve.h"


namespace NitroX
{
	class NxDiracs: public ZcCurve
	{
	private:
		NitroXimp::NxSmartVectorImp mCumDf;			// SmartVector storing the cumulated discount factors.

	public:
		NxDiracs();
		NxDiracs(const Date & startDate);
		void Init(const Date & startDate);
		double DiscountFactor(const Date & date)const;
		double DiscountFactor(const Date & toDate, const Date & fromDate)const;
		void SetDiracs(const Date& startDate, const std::vector<Date> & diracDates, const std::vector<double> & diracRates, std::string ratesBasis);

	};
}

#endif /* __NX_DISCOUNTLOC_NXDIRACS_H__ */