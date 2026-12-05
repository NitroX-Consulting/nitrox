#ifndef __NX_DATAS_NXIBORDATA_H__
#define __NX_DATAS_NXIBORDATA_H__

#include <string>
#include <memory>
#include <vector>

#include "NX_Date.h"
#include "NX_Datas_NxIndexData.h"

namespace NitroX
{
	class NxIborFixing
	{
	public:
		Date fixingDate;
		double fixingRate;
		bool operator<(const NxIborFixing & that)const	//orders schedules by increasing maturity
		{
			return this->fixingDate<that.fixingDate;
		};
	};

	class NxIborXmPastFixings
	{
	public:
		double mFixingMat;
		std::vector<NxIborFixing> vPastFixings;
		void Set(double fixingMat, std::vector<NitroX::Date> & fixingDates, const std::vector<double> & fixingRates);
		bool operator<(const NxIborXmPastFixings & that)const	//orders by increasing fixing maturity
		{
			return this->mFixingMat<that.mFixingMat;
		};
		double GetPastFixing(const Date& pastDate)const;
	};

	class NxIborPastFixings
	{
	public:
		std::string mIndexName;
		std::string mHolidayCurrencies;
		char mRollRule;
		std::vector<NxIborXmPastFixings> vIborXmPastFixings;
		void Set(std::string indexName, std::string holidayCurrencies, char rollRule, std::vector<NxIborXmPastFixings> iborXmPastFixings);
		double GetPastFixing(const double fixingMat, const Date& pastDate)const;	// fixing for the exact maturity, no interpolation
		double GetInterpolatedFixing(const Date& pastStartDate, const Date& endDate)const;	// fixing interpolated between maturities

	};

	class NxIborData: public NxIndexData
	{
	private:
		int mFixingMat;
		char mSwapsFixFreq;
		
		double mLastFixing;

		std::string mIndexName;

		std::vector<std::string> vFraTenors;
		std::vector<double> vFraQuotes;

		std::vector<std::string> vSwapTenors;
		std::vector<double> vSwapQuotes;

		std::vector<std::string> vSpreadTenors;
		std::vector<double> vSpreadQuotes;

		std::shared_ptr<NitroX::NxIborData> pSpreadIndex;
		std::shared_ptr<NitroX::NxIborPastFixings> pPastFixings;
		
		void Set(
			std::shared_ptr<NitroX::NxIndexParam> param, 
			int fixingMat,
			char swapsFixFreq,
			double lastFixing,
			const std::vector<std::string> & fraTenors, const std::vector<double> & fraQuotes,
			const std::vector<std::string> & swapTenors, const std::vector<double> & swapQuotes,
			const std::vector<std::string> & spreadTenors, const std::vector<double> & spreadQuotes, std::shared_ptr<NitroX::NxIborData> spreadIndex,
			std::shared_ptr<NitroX::NxIborPastFixings> pastFixings, bool rejectZeroRates=true
			);

		void Set(
			std::shared_ptr<NitroX::NxIndexParam> param, 
			int fixingMat,
			char swapsFixFreq,
			double lastFixing,
			const std::vector<std::string> & fraTenors, const std::vector<double> & fraQuotes,
			const std::vector<std::string> & swapTenors, const std::vector<double> & swapQuotes,
			std::shared_ptr<NitroX::NxIborPastFixings> pastFixings, bool rejectZeroRates=true
			);

	public:
		NxIborData(){};
		NxIborData(std::shared_ptr<NitroX::NxIndexParam> param);

		NxIborData(std::shared_ptr<NitroX::NxIndexParam> param, 
			int fixingMat,
			char swapsFixFreq,
			double lastFixing,
			const std::vector<std::string> & fraTenors, const std::vector<double> & fraQuotes,
			const std::vector<std::string> & swapTenors, const std::vector<double> & swapQuotes,
			std::shared_ptr<NitroX::NxIborPastFixings> pastFixings,
			bool rejectZeroRates=true
			);
		
		NxIborData(std::shared_ptr<NitroX::NxIndexParam> param, 
			int fixingMat,
			char swapsFixFreq,
			double lastFixing,
			const std::vector<std::string> & fraTenors, const std::vector<double> & fraQuotes,
			const std::vector<std::string> & swapTenors, const std::vector<double> & swapQuotes,
			const std::vector<std::string> & spreadTenors, const std::vector<double> & spreadQuotes, std::shared_ptr<NitroX::NxIborData> spreadIndex,
			std::shared_ptr<NitroX::NxIborPastFixings> pastFixings,
			bool rejectZeroRates=true
			);

		const std::string& Name()const;

		const int & FixingMat()const;
		char SwapsFixFreq()const;
		const double & LastFixing()const;

		const std::string & IndexName()const;

		const std::vector<std::string> & FraTenors()const;
		const std::vector<double> & FraQuotes()const;

		const std::vector<std::string> & SwapTenors()const;
		const std::vector<double> & SwapQuotes()const;

		const std::vector<std::string> & SpreadTenors()const;
		const std::vector<double> & SpreadQuotes()const;
		const std::shared_ptr<NitroX::NxIborData> SpreadIndex()const;


		double GetPastFixing(const Date& pastDate)const;
		double GetPastFixing(const Date& pastStartDate, const Date& pastMatDate)const;
		std::shared_ptr<NitroX::NxIborPastFixings> GetPastFixingsPtr(){return this->pPastFixings;};

	};
}

#endif /* __NX_DATAS_NXIBORDATA_H__ */