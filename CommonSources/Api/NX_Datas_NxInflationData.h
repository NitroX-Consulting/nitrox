#ifndef __NX_DATAS_NXINFLATIONDATA_H__
#define __NX_DATAS_NXINFLATIONDATA_H__

#include <string>
#include <memory>
#include <vector>

#include "NX_Date.h"
#include "NX_Datas_NxIndexData.h"

namespace NitroX
{
	class NxInflationData: public NxIndexData
	{
	private:
		std::vector<std::string> vSwapTenors;
		std::vector<double> vSwapQuotes;

		std::vector<Date> vPubDates;
		std::vector<double> vPubValues;

		char mPeriodicity;
		int mLag;
		bool mIndexInterp;

	public:
		NxInflationData(const NxInflationData &);
		
		NxInflationData(
			std::shared_ptr<NitroX::NxIndexParam> param,
			const std::vector<std::string> &swapTenors,
			const std::vector<double> &swapQuotes,
			const std::vector<Date> &pubDates,
			const std::vector<double> &pubValues,
			char periodicity,
			int lag,
			bool indexInterp
			);
		
		const std::vector<std::string> & SwapTenors()const;
		const std::vector<double> & SwapQuotes()const;

		const std::vector<Date> & PubDates()const;
		const std::vector<double> & PubValues()const;
		
		char Periodicity()const;
		int Lag()const;
		bool IndexInterp()const;
	};
}

#endif /* __NX_DATAS_NXINFLATIONDATA_H__ */