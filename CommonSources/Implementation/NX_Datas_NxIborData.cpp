#include "NX_Datas_NxIborData.h"
#include "NX_Error.h"

#include <memory>
#include <algorithm>
#include <string>
#include <vector>

#include "NX_StringTools.h"

namespace NitroX
{
	NxIborData::NxIborData(std::shared_ptr<NitroX::NxIndexParam> param)
	{
		this->pParam = param;
	}

	NxIborData::NxIborData(std::shared_ptr<NitroX::NxIndexParam> param, 
			int fixingMat,
			char swapsFixFreq,
			double lastFixing,
			const std::vector<std::string> & fraTenors, const std::vector<double> & fraQuotes,
			const std::vector<std::string> & swapTenors, const std::vector<double> & swapQuotes,
			std::shared_ptr<NitroX::NxIborPastFixings> pastFixings,
			bool rejectZeroRates
			)
	{
		this->Set(param, fixingMat, swapsFixFreq, lastFixing,	fraTenors, fraQuotes, swapTenors, swapQuotes, pastFixings, rejectZeroRates);
	}

	NxIborData::NxIborData(std::shared_ptr<NitroX::NxIndexParam> param, 
			int fixingMat,
			char swapsFixFreq,
			double lastFixing,
			const std::vector<std::string> & fraTenors, const std::vector<double> & fraQuotes,
			const std::vector<std::string> & swapTenors, const std::vector<double> & swapQuotes,
			const std::vector<std::string> & spreadTenors, const std::vector<double> & spreadQuotes, std::shared_ptr<NitroX::NxIborData> spreadIndex,
			std::shared_ptr<NitroX::NxIborPastFixings> pastFixings,
			bool rejectZeroRates
			)
	{
		this->Set(param, fixingMat, swapsFixFreq, lastFixing,	fraTenors, fraQuotes, swapTenors, swapQuotes, spreadTenors, spreadQuotes, spreadIndex, pastFixings, rejectZeroRates);
	}

	void NxIborData::Set(std::shared_ptr<NitroX::NxIndexParam> param, 
			int fixingMat,
			char swapsFixFreq,
			double lastFixing,
			const std::vector<std::string> & fraTenors, const std::vector<double> & fraQuotes,
			const std::vector<std::string> & swapTenors, const std::vector<double> & swapQuotes,
			const std::vector<std::string> & spreadTenors, const std::vector<double> & spreadQuotes, std::shared_ptr<NitroX::NxIborData> spreadIndex,
			std::shared_ptr<NitroX::NxIborPastFixings> pastFixings,
			bool rejectZeroRates
		)
	{
		this->Set(param, fixingMat, swapsFixFreq, lastFixing,	fraTenors, fraQuotes, swapTenors, swapQuotes, pastFixings, rejectZeroRates);
		if(spreadTenors.size() != spreadQuotes.size())
			throw NitroX::Error("Error ; spread tenors and spread quotes vectors must have the same size.");
		
		// skip empty tenors:
		int i;
		this->vSpreadTenors.resize(0);
		this->vSpreadQuotes.resize(0);
		for(i=0;i<(int)spreadTenors.size();++i)
		{
			if(spreadTenors[i]!="")
			{
				this->vSpreadTenors.push_back(spreadTenors[i]);
				this->vSpreadQuotes.push_back(spreadQuotes[i]);
			}
		}
		
		this->pSpreadIndex = spreadIndex;
	};

	void NxIborData::Set(std::shared_ptr<NitroX::NxIndexParam> param, 
			int fixingMat,
			char swapsFixFreq,
			double lastFixing,
			const std::vector<std::string> & fraTenors, const std::vector<double> & fraQuotes,
			const std::vector<std::string> & swapTenors, const std::vector<double> & swapQuotes,
			std::shared_ptr<NitroX::NxIborPastFixings> pastFixings,
			bool rejectZeroRates
			)
	{
		if(fraTenors.size() != fraQuotes.size())
			throw NitroX::Error("Error ; fra tenors and fra quotes vectors must have the same size.");

		if(swapTenors.size() != swapQuotes.size())
			throw NitroX::Error("Error ; swap tenors and swap quotes vectors must have the same size.");

		this->pParam = param;

		this->mFixingMat = fixingMat;
		this->mSwapsFixFreq = swapsFixFreq;

		this->mIndexName = this->NxIndexData::Name() + StringTool::intToString(this->mFixingMat);

		this->mLastFixing = lastFixing;

		// skip empty tenors:
		int i;
		this->vFraTenors.resize(0);
		this->vFraQuotes.resize(0);
		for(i=0;i<(int)fraTenors.size();++i)
		{
			if(fraTenors[i]!="" && !(rejectZeroRates && fraQuotes[i]==0))
			{
				this->vFraTenors.push_back(fraTenors[i]);
				this->vFraQuotes.push_back(fraQuotes[i]);
			}
		}

		this->vSwapTenors.resize(0);
		this->vSwapQuotes.resize(0);
		for(i=0;i<(int)swapTenors.size();++i)
		{
			if(swapTenors[i]!="" && !(rejectZeroRates && swapQuotes[i]==0))
			{
				this->vSwapTenors.push_back(swapTenors[i]);
				this->vSwapQuotes.push_back(swapQuotes[i]);
			}
		}

		this->pPastFixings = pastFixings;
	};

	const std::string& NxIborData::Name()const
	{
		return this->mIndexName;
	};

	const int & NxIborData::FixingMat()const{return this->mFixingMat;};
	char NxIborData::SwapsFixFreq()const{return this->mSwapsFixFreq;};
	const double & NxIborData::LastFixing()const{return this->mLastFixing;};

	const std::string & NxIborData::IndexName()const{return this->mIndexName;};

	const std::vector<std::string> & NxIborData::FraTenors()const{return this->vFraTenors;};
	const std::vector<double> & NxIborData::FraQuotes()const{return this->vFraQuotes;};

	const std::vector<std::string> & NxIborData::SwapTenors()const{return this->vSwapTenors;};
	const std::vector<double> & NxIborData::SwapQuotes()const{return this->vSwapQuotes;};
	
	const std::vector<std::string> & NxIborData::SpreadTenors()const{return this->vSpreadTenors;};
	const std::vector<double> & NxIborData::SpreadQuotes()const{return this->vSpreadQuotes;};

	const std::shared_ptr<NitroX::NxIborData> NxIborData::SpreadIndex()const{return this->pSpreadIndex;};

	double NxIborData::GetPastFixing(const Date& pastDate)const
	{
		return this->pPastFixings->GetPastFixing(this->FixingMat(), pastDate);
	}

	double NxIborData::GetPastFixing(const Date& pastStartDate, const Date& pastMatDate)const
	{
		return this->pPastFixings->GetInterpolatedFixing(pastStartDate, pastMatDate);
	}

	void NxIborXmPastFixings::Set(double fixingMat, std::vector<NitroX::Date> & fixingDates, const std::vector<double> & fixingRates)
	{
		//insert and sort the past fixings
		// Reason: the rates are read by the dates' index, so a shorter rate
		// vector would be read past its end.
		if(fixingDates.size() != fixingRates.size())
			throw NitroX::Error("Error : fixingDates and fixingRates must have the same size in NxIborXmPastFixings::Set.");
		this->mFixingMat = fixingMat;
		this->vPastFixings.resize(fixingDates.size());
		int i;
		// From 0: starting at 1 would drop the first fixing and leave element 0
		// a default Date to be sorted in with the rest.
		for(i=0;i<(int)fixingDates.size();++i)
		{
			this->vPastFixings[i].fixingDate=fixingDates[i];
			this->vPastFixings[i].fixingRate=fixingRates[i];
		}
		std::sort(this->vPastFixings.begin(),this->vPastFixings.end());
	}


	double NxIborXmPastFixings::GetPastFixing(const Date& pastDate)const
	{
		int i;
		for(i=0;i<(int)this->vPastFixings.size();++i)
		{
			if(pastDate==this->vPastFixings[i].fixingDate)return this->vPastFixings[i].fixingRate;
			if(pastDate<this->vPastFixings[i].fixingDate)break;
		}
		//falling out of the loop means the date was not found
		std::string errMsg = "Fixing not found 1.";
		throw NitroX::Error(errMsg);
	}

	void NxIborPastFixings::Set(std::string indexName, std::string holidayCurrencies, char rollRule, std::vector<NxIborXmPastFixings> iborXmPastFixings)
	{
		this->mIndexName=indexName;
		this->mRollRule=rollRule;
		this->mHolidayCurrencies=holidayCurrencies;
		this->vIborXmPastFixings=iborXmPastFixings;
		std::sort(this->vIborXmPastFixings.begin(),this->vIborXmPastFixings.end());
	}

	double NxIborPastFixings::GetPastFixing(const double fixingMat, const Date& pastDate)const
	{
		int i;
		for(i=0;i<(int)this->vIborXmPastFixings.size();++i)
		{
			if(this->vIborXmPastFixings[i].mFixingMat==fixingMat)return vIborXmPastFixings[i].GetPastFixing(pastDate);
		}
		//falling out of the loop means the date was not found
		std::string errMsg = "Fixing not found 2.";
		throw NitroX::Error(errMsg);
	}

	double NxIborPastFixings::GetInterpolatedFixing(const Date& pastStartDate, const Date& endDate)const
	{
		int nbXmFixings = this->vIborXmPastFixings.size();
		if(nbXmFixings<1)
		{
			std::string errMsg = "Fixing not found 3.";
			throw NitroX::Error(errMsg);
		}

		std::vector<double> fixingValues(nbXmFixings);
		std::vector<Date> fixingEndDates(nbXmFixings);

		int i;
		for(i=0;i<nbXmFixings;++i)
		{
			fixingValues[i] = this->vIborXmPastFixings[i].GetPastFixing(pastStartDate);
			fixingEndDates[i] = pastStartDate;
			if(this->vIborXmPastFixings[i].mFixingMat==0.25)
			{
				fixingEndDates[i].AddWeek(1);
			}
			else
			{
				if(this->vIborXmPastFixings[i].mFixingMat==0.5)
				{
					fixingEndDates[i].AddWeek(2);
				}
				else
				{
					if(this->vIborXmPastFixings[i].mFixingMat==0.75)
					{
						fixingEndDates[i].AddWeek(3);
					}
					else
					{
						if(this->vIborXmPastFixings[i].mFixingMat==0.01)
						{
							fixingEndDates[i].AddDay(1);
						}
						else
						{
							fixingEndDates[i].AddMonth((int)this->vIborXmPastFixings[i].mFixingMat);
						}
					}

				}
			}
			fixingEndDates[i].Modify(this->mHolidayCurrencies, this->mRollRule);
		}
		for(i=0;i<nbXmFixings;++i)
		{
			if(fixingEndDates[i]>endDate)break;
		}
		if(i==0)return fixingValues[0];	//flat interpolation below the shortest fixing
		if(i>=nbXmFixings)return fixingValues[nbXmFixings-1]; //flat interpolation beyond the longest fixing

		// linear interpolation:
		int nbj = endDate-pastStartDate;
		int nbj1 = fixingEndDates[i-1]-pastStartDate;
		int nbj2 = fixingEndDates[i]-pastStartDate;

		double res = fixingValues[i-1] + (nbj-nbj1) * (fixingValues[i]-fixingValues[i-1])/(nbj2-nbj1);
		return res;
	}
}
