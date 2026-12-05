#ifndef __NX_DISCOUNTLOC_NXZCCURVE_H__
#define __NX_DISCOUNTLOC_NXZCCURVE_H__

#include <cmath>
#include <vector>

#include "NX_Date.h"
#include "NX_SmartVector_NxSmartVectorImp.h"	// uses the SmartVector implementation directly
#include "NX_ZcCurve_NxHaganWest.h"

#include "NX_DiscountLoc_ZcCurve.h"


namespace NitroX
{
	class NxZcCurve: public ZcCurve
	{
	private:
		NitroXimp::NxSmartVectorImp mRates;		// SmartVector storing the zero rates.
		NxMonotoneConvex haganWestCurve;
		bool monotone;
		NxMonotoneConvex::CollarMode mCollarMode;

	public:
		void Init(const Date& startDate, char lowInterp, char midInterp, char highInterp);
		// collarMode: NoCollar for spread / deviation curves, which straddle
		// zero by construction (see NxMonotoneConvex::CollarMode).
		void InitHaganWest(const Date& startDate, NxMonotoneConvex::CollarMode collarMode = NxMonotoneConvex::SignAwareCollar);
		int Size()const;
		double ZcRate(const Date & date)const;
		double ZcRate(const Date & startDate, const Date & endDate)const;
		double DiscountFactor(const Date & date)const;
		double DiscountFactor(const Date & toDate, const Date & fromDate)const;
		void SetZeroRates(const Date& startDate, const std::vector<Date> & zcDates, const std::vector<double> & zcRates, char lowExtrapol, char interpol, char highExtrapol);
		void SetZeroRates(const Date& startDate, const std::vector<Date> & zcDates, const std::vector<double> & zcRates);
		void SetZeroRate(const Date& zcDate, double zcRate);
		void GetData(std::vector<double> & pos, std::vector<double> & zcRates)const;
	};
}

#endif /* __NX_DISCOUNTLOC_NXZCCURVE_H__ */