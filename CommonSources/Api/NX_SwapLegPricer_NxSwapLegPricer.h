#ifndef __NX_SWAPLEGPRICER_NXSWAPLEGPRICER_H__
#define __NX_SWAPLEGPRICER_NXSWAPLEGPRICER_H__

#include "NX_IndexLoc_Abstract.h"

#include <string>
#include <vector>

#include "NX_SwapLeg_NxSwapLeg.h"
#include "NX_InstrumentPricer_Abstract.h"

namespace NitroX
{
	class NxSwapLeg;
	class NxSwapLegCancelRes
	{
	public:
		std::vector<Date> flowDates;
		std::vector<double> notional; 
		std::vector<double> fixRate; 
		std::vector<double> floatRate; 
		std::vector<double> coverage; 
		std::vector<double> expInterest;
		std::vector<double> expPrincipal;
		std::vector<double> df;
		std::vector<double> pv;
		double totPv;
		double coef;
		Date pvDate;

	};
	class NxSwapLegPricer: public InstrumentPricer/*SwapLegPricer*/
	{
	public:

		// Mandatory from InstrumentPricer :
		std::string PricerType()const;

		// Mandatory from SwapLegPricer :
		double CalcPv(const NxSwapLeg & swapLeg, const DiscountLoc * discLoc, const IndexLoc * indexLoc,  const Date & dt, bool useFixRate = true)const;

		double CalcSensi(const NxSwapLeg &, const DiscountLoc * discLoc,  const Date & dt, const double inflaRate = -100.0)const;
		double CalcFixRate(const NxSwapLeg &, const DiscountLoc * discLoc, const IndexLoc * indexLoc, const Date & dt, double targetPv)const;
		static NxSwapLegCancelRes CalcCancellation(const NxSwapLeg & swapLeg, const DiscountLoc * discLoc, const IndexLoc * indexLoc,  const Date & cancelDt);
	};
}

#endif /* __NX_SWAPLEGPRICER_NXSWAPLEGPRICER_H__ */