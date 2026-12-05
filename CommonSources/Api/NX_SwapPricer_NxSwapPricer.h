#ifndef __NX_SWAPPRICER_NXSWAPPRICER_H__
#define __NX_SWAPPRICER_NXSWAPPRICER_H__

#include "NX_IndexGlob_Abstract.h"

#include <string>
#include <vector>

#include "NX_Swap_NxSwap.h"
#include "NX_SwapLegPricer_NxSwapLegPricer.h"


namespace NitroX
{
	class NxSwap;
	class NxSwapCancelRes
	{
	public:
		std::vector<NxSwapLegCancelRes> legCancelRes;
		std::vector<std::string> resCcy;
		std::vector<double> resCcyAmount;
		Date cancelDate;
	};
	class NxSwapPricer: public InstrumentPricer
	{
	public:
		// Mandatory from InstrumentPricer :
		std::string PricerType()const;

		// Mandatory from SwapPricer :
		double CalcSensi(const int & legIndex, const IndexGlob &,  const Date & dt)const;
		double CalcFixRate(const NxSwap &, const int & legIndex, const IndexGlob &,  const Date & dt, double targetPv)const;
		static NxSwapCancelRes CalcCancellation(const NxSwap &, const IndexGlob &,  const Date & cancelDt);
	};
}

#endif /* __NX_SWAPPRICER_NXSWAPPRICER_H__ */