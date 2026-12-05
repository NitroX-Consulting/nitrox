#include "NX_Datas_NxInflationData.h"

#include <memory>
#include <string>
#include <vector>


namespace NitroX
{
	NxInflationData::NxInflationData(
		std::shared_ptr<NitroX::NxIndexParam> param, 
		const std::vector<std::string> &swapTenors, 
		const std::vector<double> &swapQuotes, 
		const std::vector<Date> &pubDates, 
		const std::vector<double> &pubValues, 
		char periodicity, 
		int lag,
		bool indexInterp
		)
	{
		this->pParam = param;
		this->vSwapTenors = swapTenors;
		this->vSwapQuotes = swapQuotes;
		this->vPubDates = pubDates;
		this->vPubValues = pubValues;
		this->mPeriodicity = periodicity;
		this->mLag = lag;
		this->mIndexInterp = indexInterp;
	}

		const std::vector<std::string> & NxInflationData::SwapTenors()const
		{
			return this->vSwapTenors;
		}

		const std::vector<double> & NxInflationData::SwapQuotes()const
		{
			return this->vSwapQuotes;
		}

		const std::vector<Date> & NxInflationData::PubDates()const
		{
			return this->vPubDates;
		}

		const std::vector<double> & NxInflationData::PubValues()const
		{
			return this->vPubValues;
		}
		
		char NxInflationData::Periodicity()const
		{
			return this->mPeriodicity;
		}

		int NxInflationData::Lag()const
		{
			return this->mLag;
		}

		bool NxInflationData::IndexInterp()const
		{
			return this->mIndexInterp;
		}
}