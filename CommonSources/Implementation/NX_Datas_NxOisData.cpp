#include "NX_Datas_NxOisData.h"
#include "NX_Error.h"

#include <memory>
#include <algorithm>
#include <string>
#include <vector>

namespace NitroX
{
	void NxOisPastFixings::Set(const std::vector<Date> & fixingDates, const std::vector<double> & fixingRates, const std::string basis)
	{
		this->fixingsBasis = basis;
		int nbFixings = fixingDates.size();
		if(nbFixings != (int)fixingRates.size())
			throw NitroX::Error("Error : fixingDates and fixingRates must have the same size.");

		this->fixings.resize(nbFixings);
		int i;
		for(i=0;i<nbFixings;++i)
		{
			fixings[i].fixingDate = fixingDates[i];
			fixings[i].fixingRate = fixingRates[i];
			fixings[i].accrued = 1.0;
		}
		std::sort(this->fixings.begin(), this->fixings.end());

		for(i=nbFixings-1;i>=0;--i)
		{
			if(i==nbFixings-1)
			{
				this->fixings[i].accrued = 1.0;
			}
			else
			{
				this->fixings[i].accrued = this->fixings[i+1].accrued * (1 + this->fixings[i].fixingRate * Date::Coverage(this->fixings[i].fixingDate, this->fixings[i+1].fixingDate, basis));
			}
		}
	}

	double NxOisPastFixings::GetAccrued(const Date start, const Date end)const
	{
		int i, startDtIndex = -1;
		int nbFixings = (int)this->fixings.size();

		// Every read below indexes fixings[nbFixings-1], so an empty history is
		// fixings[-1] rather than an error.
		if(nbFixings==0)throw NitroX::Error("Error : no past ois fixings at all in NxOisPastFixings::GetAccrued.");

		for(i=nbFixings-1;i>=0;--i)
		{
			if(start==this->fixings[i].fixingDate)
			{
				startDtIndex = i;
				break;
			}
			if(this->fixings[i].fixingDate<start)
			{
				std::string errMsg= "Error : past ois fixing not found for start date in NxOisPastFixings::GetAccrued.";
				throw NitroX::Error(errMsg);
			}
		}
		// The loop can also fall through with no match, when every fixing is
		// later than start. That is the same "not found" case.
		if(startDtIndex<0)throw NitroX::Error("Error : past ois fixing not found for start date in NxOisPastFixings::GetAccrued.");

		double res = 1.0;
		if(this->fixings[nbFixings-1].fixingDate<end)
		{
			// The stub runs from the last fixing date to end, so it accrues at
			// the last fixing's rate -- not fixings[i], which after the search
			// above is the *start* fixing.
			res = this->fixings[startDtIndex].accrued *(1 + this->fixings[nbFixings-1].fixingRate * Date::Coverage(this->fixings[nbFixings-1].fixingDate, end, this->fixingsBasis));
			return res;
		}

		int endDtIndex = -1;
		for(i=nbFixings-1;i>=0;--i)
		{
			if(end==this->fixings[i].fixingDate)
			{
				endDtIndex = i;
				break;
			}
			if(this->fixings[i].fixingDate<end)
			{
				std::string errMsg= "Error : past ois fixing not found for end date in NxOisPastFixings::GetAccrued.";
				throw NitroX::Error(errMsg);
			}
		}
		if(endDtIndex<0)throw NitroX::Error("Error : past ois fixing not found for end date in NxOisPastFixings::GetAccrued.");

		res = this->fixings[startDtIndex].accrued / this->fixings[endDtIndex].accrued;
		return res;
	}

	NxOisData::NxOisData(std::shared_ptr<NitroX::NxIndexParam> param, const double & overnightRate,
		const std::vector<std::string> & tenors, const std::vector<double> & quotes,
		const std::vector<std::string> & fraTenors, const std::vector<double> & fraQuotes,
		const std::vector<Date> & customStartDates, const std::vector<Date> & customEndDates, const std::vector<double> & customQuotes,
		const std::vector<Date> & diracDates, const std::vector<double> & diracRates, const std::string & diracBasis,
		const std::vector<Date> & stepDates,
		const std::vector<Date> & fixingDates, const std::vector<double> & fixingRates,
		bool rejectZeroRates
		)
	{
		this->Set(param, overnightRate, tenors, quotes, fraTenors,  fraQuotes, customStartDates, customEndDates, customQuotes, diracDates, diracRates, diracBasis, stepDates, fixingDates, fixingRates, rejectZeroRates);
	}

	NxOisData::NxOisData(std::shared_ptr<NitroX::NxIndexParam> param, const double & overnightRate,
		const std::vector<std::string> & tenors, const std::vector<double> & quotes,
		const std::vector<std::string> & fraTenors, const std::vector<double> & fraQuotes,
		const std::vector<Date> & customStartDates, const std::vector<Date> & customEndDates, const std::vector<double> & customQuotes,
		const std::vector<Date> & diracDates, const std::vector<double> & diracRates, const std::string & diracBasis,
		const std::vector<Date> & stepDates,
		const NxOisPastFixings & pastFixings,
		bool rejectZeroRates
		)
	{
		this->Set(param, overnightRate, tenors, quotes, fraTenors,  fraQuotes, customStartDates, customEndDates, customQuotes, diracDates, diracRates, diracBasis, stepDates, pastFixings, rejectZeroRates);
	}

	void NxOisData::Set(std::shared_ptr<NitroX::NxIndexParam> param, const double & overnightRate,
			const std::vector<std::string> & tenors, const std::vector<double> & quotes,
			const std::vector<std::string> & fraTenors, const std::vector<double> & fraQuotes,
			const std::vector<Date> & customStartDates, const std::vector<Date> & customEndDates, const std::vector<double> & customQuotes,
			const std::vector<Date> & diracDates, const std::vector<double> & diracRates, const std::string & diracBasis,
			const std::vector<Date> & stepDates, 
			const std::vector<Date> & fixingDates, const std::vector<double> & fixingRates,
			bool rejectZeroRates
			)
	{
		if(fixingDates.size() != fixingRates.size())
			throw NitroX::Error("Error : fixingDates and fixingRates must have the same size.");
		NxOisPastFixings tmpPastFixings;
		tmpPastFixings.Set(fixingDates, fixingRates, param->FloatBasis());

		this->Set(param, overnightRate,
			tenors, quotes,
			fraTenors, fraQuotes,
			customStartDates, customEndDates, customQuotes,
			diracDates, diracRates, diracBasis,
			stepDates, 
			tmpPastFixings,
			rejectZeroRates
			);
	};


	void NxOisData::Set(std::shared_ptr<NitroX::NxIndexParam> param, const double & overnightRate,
			const std::vector<std::string> & tenors, const std::vector<double> & quotes,
			const std::vector<std::string> & fraTenors, const std::vector<double> & fraQuotes,
			const std::vector<Date> & customStartDates, const std::vector<Date> & customEndDates, const std::vector<double> & customQuotes,
			const std::vector<Date> & diracDates, const std::vector<double> & diracRates, const std::string & diracBasis,
			const std::vector<Date> & stepDates, 
			const NxOisPastFixings & _pastFixings,
			bool rejectZeroRates
			)
	{
		if(tenors.size() != quotes.size())
			throw NitroX::Error("Error ; tenors and quotes must have the same size.");

		if(diracDates.size() != diracRates.size())
			throw NitroX::Error("Error : diracDates and diracRates must have the same size.");


		this->mOvernightRate = overnightRate;
		this->pParam = param;
		
		int i;
		this->vTenors.resize(0);
		this->vQuotes.resize(0);
		for(i=0;i<(int)tenors.size();++i)
		{
			if(tenors[i]!="" && !(rejectZeroRates && quotes[i]==0))
			{
				this->vTenors.push_back(tenors[i]);
				this->vQuotes.push_back(quotes[i]);
			}
		}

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

		this->vCustomStartDates.resize(0);
		this->vCustomEndDates.resize(0);
		this->vCustomQuotes.resize(0);
		for(i=0;i<(int)customQuotes.size();++i)
		{
			if (!(rejectZeroRates && customQuotes[i]==0))
			{
				this->vCustomStartDates.push_back(customStartDates[i]);
				this->vCustomEndDates.push_back(customEndDates[i]);
				this->vCustomQuotes.push_back(customQuotes[i]);
			}
		}
				
		this->vDiracDates = diracDates;
		this->vDiracRates = diracRates;
		this->vStepDates = stepDates;

		this->pastFixings = _pastFixings;
	};

	const double & NxOisData::OvernightRate()const
	{
		return this->mOvernightRate;
	};
	const std::vector<std::string> & NxOisData::Tenors()const
	{
		return this->vTenors;
	};
	const std::vector<double> & NxOisData::Quotes()const
	{
		return this->vQuotes;	
	};

	const std::vector<std::string> & NxOisData::FraTenors()const
	{
		return this->vFraTenors;
	};
	const std::vector<double> & NxOisData::FraQuotes()const
	{
		return this->vFraQuotes;	
	};

	const std::vector<Date> & NxOisData::CustomStartDates()const
	{
		return this->vCustomStartDates;
	};

	const std::vector<Date> & NxOisData::CustomEndDates()const
	{
		return this->vCustomEndDates;
	};

	const std::vector<double> & NxOisData::CustomQuotes()const
	{
		return this->vCustomQuotes;	
	};


	const std::vector<Date> & NxOisData::DiracDates()const
	{
		return this->vDiracDates;
	};

	const std::vector<double> & NxOisData::DiracRates()const
	{
		return this->vDiracRates;	
	};

	const std::string & NxOisData::DiracBasis()const
	{
		return this->mDiracBasis;
	};

	const std::vector<Date> & NxOisData::StepDates()const
	{
		return this->vStepDates;
	};

	const NxOisPastFixings & NxOisData::PastFixings()const
	{
		return this->pastFixings;
	}
}
