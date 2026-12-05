#ifndef __NX_DISCOUNTLOC_NXCALIBSWAP_H__
#define __NX_DISCOUNTLOC_NXCALIBSWAP_H__

#include "NX_Date.h"

#include <string>

#include "NX_DiscountLoc_ZcCurve.h"
#include "NX_Schedule.h"


namespace NitroX
{
	class NxCalibSwap
	{
	private:
		class SwapLeg: public Schedule
		{
		public:
			bool mFloat;

			double CalcSensi(const NitroX::IndexLoc * index)const
			{
				int nbFlows = this->vFlowDates.size();
				if(nbFlows==0)return 0.0;

				double res = 0.0;
				double df = 1.0;
				int i;
				for(i=1; i<nbFlows ;i++)
				{
					df = index->DiscountFactor(this->vFlowDates[i]);
					res += this->vCoverage[i] * df;
				}
				return res;
			};

			double CalcPv(const NitroX::IndexLoc * index, double fixRate=0.0)const
			{
				double res = 0.0;
				int nbFlows = this->vFlowDates.size();
				if(nbFlows==0)return 0.0;

				int i;
				double tmpRate=0.0;
				for(i=1; i<nbFlows ;i++)
				{
					tmpRate = fixRate;
					if(this->mFloat)
					{
						tmpRate+=index->IndexRate(vFlowDates[i-1], vFlowDates[i], this->Basis());
					}
					res += this->vCoverage[i] * tmpRate * index->DiscountFactor(this->vFlowDates[i]);
				}
				return res;
			};

		};

		SwapLeg mFixLeg;
		SwapLeg mFloatLeg;
		double mTargetRate;

	public:
		void Init(const Date & startDate, const Date & endDate, const std::string & rollHolidays, char rollRule, char fixFreq, const std::string & fixBasis, char floatFreq, const std::string & floatBasis)
		{
			this->mFixLeg.Init(startDate, endDate, rollHolidays, rollRule, fixFreq, fixBasis);
			this->mFixLeg.mFloat = false;

			this->mFloatLeg.Init(startDate, endDate, rollHolidays, rollRule, floatFreq, floatBasis);
			this->mFloatLeg.mFloat = true;
		};

		void Init(const Date & startDate, const std::string & matCode, const std::string & rollHolidays, char rollRule, char fixFreq, const std::string & fixBasis, char floatFreq, const std::string & floatBasis)
		{
			this->mFixLeg.Init(startDate, matCode, rollHolidays, rollRule, fixFreq, fixBasis);
			this->mFixLeg.mFloat = false;

			this->mFloatLeg.Init(startDate, matCode, rollHolidays, rollRule, floatFreq, floatBasis);
			this->mFloatLeg.mFloat = true;
		};

		void Init(const Date & today, std::string bizzDaysRule, const std::string & startCode, const std::string & matCode, const std::string & rollHolidays, char rollRule, char fixFreq, const std::string & fixBasis, char floatFreq, const std::string & floatBasis)
		{
			this->mFixLeg.Init(today, bizzDaysRule, startCode, matCode, rollHolidays, rollRule, fixFreq, fixBasis);
			this->mFixLeg.mFloat = false;

			this->mFloatLeg.Init(today, bizzDaysRule, startCode, matCode, rollHolidays, rollRule, floatFreq, floatBasis);
			this->mFloatLeg.mFloat = true;
		};

		void SetTargetRate(const double & target)
		{
			this->mTargetRate = target;
		};

		const double & TargetRate()const
		{
			return this->mTargetRate;
		};

		const Date & LastFixingDate()const
		{
			return this->mFloatLeg.LastPeriodStartDate();
		};

		bool operator<(const NxCalibSwap & that)const	//orders calibration swaps by increasing last-fixing date
		{
			return this->LastFixingDate()<that.LastFixingDate();
		};

		const Date & MatDate()const
		{
			return this->mFixLeg.EndDate();
		};

		static bool EarlierMat(const NxCalibSwap & sp1, const NxCalibSwap & sp2)
		{
			return (sp1.mFixLeg.EndDate()<sp2.mFixLeg.EndDate());
		};

		double CalcFixRate(const NitroX::IndexLoc * index)const
		{
			double sensi = this->mFixLeg.CalcSensi(index);
			if(sensi !=0.0)
			{
				return this->mFloatLeg.CalcPv(index)/sensi;
			}
			return 0.0;			
		};

	};
}

#endif /* __NX_DISCOUNTLOC_NXCALIBSWAPIMP_H__ */