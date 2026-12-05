#include "NX_SwapPricer_NxSwapPricer.h"
#include "NX_Error.h"

#include <memory>
#include <string>

#include "NX_SwapLegPricer_NxSwapLegPricer.h"

#include "NX_StringTools.h"

namespace NitroX
{
	std::string NxSwapPricer::PricerType() const
	{
		std::string res = "NxSwapPricer";
		return res;
	}

	// Mandatory from SwapPricer :

	double NxSwapPricer::CalcSensi(const int & legIndex, const IndexGlob &,  const Date & dt)const
	{
		return 0.0;
	}

	double NxSwapPricer::CalcFixRate(const NxSwap & swap, const int & legIndex, const IndexGlob & indexGlob,  const Date & dt, double targetPv)const
	{
			int nbLegs = swap.NbLegs();
			if(legIndex<0)
			{
				std::string errMsg = "Error : legIndex cannot be negative.";
				throw NitroX::Error(errMsg);
			}
			if(legIndex>=nbLegs)
			{
				std::string errMsg = "Error : this swap has " + NitroX::StringTool::intToString(nbLegs) + ", legIndex can only be between 0 and "+ NitroX::StringTool::intToString(nbLegs-1);
				throw NitroX::Error(errMsg);
			}
			double otherLegsPv = 0.0;
			int i;
			for(i=0;i<nbLegs;++i)
			{
				if(i!=legIndex)otherLegsPv += swap.Coef(i) * swap.Leg(i)->CalcPv(indexGlob, dt);
			}
			
			double res = swap.Leg(legIndex)->CalcFixRate(indexGlob, (targetPv-otherLegsPv)/swap.Coef(legIndex), dt);
			return res;
	}

	NxSwapCancelRes NxSwapPricer::CalcCancellation(const NxSwap & swap, const IndexGlob & indexGlob,  const Date & cancelDt)
	{
		NxSwapCancelRes res;
		res.cancelDate = cancelDt;
		int nbLegs = swap.NbLegs();

		res.legCancelRes.resize(nbLegs);

		//1: count the swap's currencies
		res.resCcy.resize(0);
		res.resCcyAmount.resize(0);
		int i,j;
		for(i=0;i<nbLegs;++i)
		{
			for(j=0;j<(int)res.resCcy.size();++j)
			{
				if(swap.Leg(i)->Ccy()==res.resCcy[j])break;
			}
			if(j>=(int)res.resCcy.size())
			{
				res.resCcy.push_back(swap.Leg(i)->Ccy());
				res.resCcyAmount.push_back(0.0);
			}
		}

		//2: run each leg's cancellation and accumulate per currency
		for(i=0;i<nbLegs;++i)
		{
			std::shared_ptr<DiscountLoc> pDiscountLoc;
			pDiscountLoc = indexGlob.GetDiscountLoc(swap.Leg(i)->Ccy());

			const std::shared_ptr<IndexLoc> pIndexLoc = swap.Leg(i)->ResolveIndexLoc(indexGlob);
			const IndexLoc * indexLoc = pIndexLoc.get();
			res.legCancelRes[i] = NxSwapLegPricer::CalcCancellation(*swap.Leg(i), &(*pDiscountLoc), indexLoc, cancelDt);
			// accumulate this leg's PV under the right currency
			for(j=0;j<(int)res.resCcy.size();++j)
			{
				if(swap.Leg(i)->Ccy()==res.resCcy[j])
				{
					res.legCancelRes[i].coef = swap.Coef(i);
					res.resCcyAmount[j] += swap.Coef(i) * res.legCancelRes[i].totPv;
					break;
				}	
			}
		}
		return res;

	}

}