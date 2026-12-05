#include "NX_DiscountLoc_NxDiracs.h"
#include "NX_Error.h"

#include <cmath>
#include <algorithm>
#include <vector>
#include <string>

namespace NitroX
{
	class DiracInput
	{
	public:
		double mPos;
		double mRate;

		bool operator<(const DiracInput & that)const	//required by the sort algorithms
		{
			return this->mPos<that.mPos;
		};
	};

	NxDiracs::NxDiracs()
	{
		this->mCumDf.Init('f', 'f', 'f');
	};

	NxDiracs::NxDiracs(const Date & startDate)
	{
		this->Init(startDate);
	};

	void NxDiracs::Init(const Date & startDate)
	{
		this->mStartDate = startDate;
		this->mCumDf.Init('f', 'f', 'f');
		this->mCumDf.InsertData(0.0, 1.0);
	}

	double NxDiracs::DiscountFactor(const Date & date)const
	{
		if(this->mCumDf.Size()==0)return 1.0;
		if(this->mStartDate >= date) return 1.0;
		
		double pos = date - this->mStartDate;
		return this->mCumDf.getVal(pos);
	};

	double NxDiracs::DiscountFactor(const Date & toDate, const Date & fromDate)const
	{
		if(this->mCumDf.Size()==0)return 1.0;
		if(fromDate == toDate) return 1.0;
		
		return this->DiscountFactor(fromDate)/this->DiscountFactor(toDate);	
	};

	void NxDiracs::SetDiracs(const Date& startDate, const std::vector<Date> & diracDates, const std::vector<double> & diracRates, std::string ratesBasis)
	{
		int nbDates = diracDates.size();
		if(nbDates != (int)diracRates.size())
		{
			throw NitroX::Error("Error : diracDates and diracRates vectors must have the same size.");
		};

		this->mStartDate = startDate;
		std::vector<DiracInput> diracInputs(nbDates);

		int i;
		for(i=0; i<nbDates; ++i)
		{
			diracInputs[i].mPos = diracDates[i]-this->mStartDate;
			diracInputs[i].mRate = diracRates[i];
		};
		
		std::sort(diracInputs.begin(), diracInputs.end()); //sort jumpInputs into increasing order
		
		std::vector<double> pos(nbDates+1);
		std::vector<double> cumDf(nbDates+1);
		pos[0] = 0.0;
		cumDf[0] = 1.0;
		for(i=1; i<=nbDates; ++i)
		{
			pos[i] = diracInputs[i-1].mPos;
			cumDf[i] = cumDf[i-1] * exp(-diracInputs[i-1].mRate/365.25);
		};
		this->mCumDf.InsertData(pos, cumDf);
	};
}
