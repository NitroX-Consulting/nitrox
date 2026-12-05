#ifndef __NX_DATAS_NXOISDATA_H__
#define __NX_DATAS_NXOISDATA_H__

#include <string>
#include <memory>
#include <vector>

#include "NX_Datas_NxIndexData.h"
#include "NX_Date.h"
namespace NitroX
{
	class NxOisFixing
	{
	public:
		Date fixingDate;
		double fixingRate;
		double accrued;	
		bool operator<(const NxOisFixing & that)const	//orders schedules by increasing maturity
		{
			return this->fixingDate<that.fixingDate;
		};		
	};

	class NxOisPastFixings
	{
	private:
		std::string fixingsBasis;
		std::vector<NxOisFixing> fixings;
	public:
		void Set(const std::vector<Date> & fixingDates, const std::vector<double> & fixingRates, const std::string basis);
		double GetAccrued(const Date start, const Date end)const;
	};
	

	class NxOisData: public NxIndexData
	{
	private:
		double mOvernightRate;
		std::vector<std::string> vTenors;
		std::vector<double> vQuotes;

		std::vector<std::string> vFraTenors;
		std::vector<double> vFraQuotes;

		std::vector<Date> vCustomStartDates;
		std::vector<Date> vCustomEndDates;
		std::vector<double> vCustomQuotes;

		std::vector<Date> vDiracDates;
		std::vector<double> vDiracRates;
		std::string mDiracBasis;

		std::vector<Date> vStepDates;

		NxOisPastFixings pastFixings;

	void Set(std::shared_ptr<NitroX::NxIndexParam> param, const double & overnightRate,
			const std::vector<std::string> & tenors, const std::vector<double> & quotes,
			const std::vector<std::string> & fraTenors, const std::vector<double> & fraQuotes,
			const std::vector<Date> & customStartDates, const std::vector<Date> & customEndDates, const std::vector<double> & customQuotes,
			const std::vector<Date> & diracDates, const std::vector<double> & diracRates, const std::string & diracBasis,
			const std::vector<Date> & stepDates, 
			const std::vector<Date> & fixingDates, const std::vector<double> & fixingRates,
			bool rejectZeroRates=true
			);

	void Set(std::shared_ptr<NitroX::NxIndexParam> param, const double & overnightRate,
			const std::vector<std::string> & tenors, const std::vector<double> & quotes,
			const std::vector<std::string> & fraTenors, const std::vector<double> & fraQuotes,
			const std::vector<Date> & customStartDates, const std::vector<Date> & customEndDates, const std::vector<double> & customQuotes,
			const std::vector<Date> & diracDates, const std::vector<double> & diracRates, const std::string & diracBasis,
			const std::vector<Date> & stepDates, 
			const NxOisPastFixings & pastFixings,
			bool rejectZeroRates=true
			);

	public:
		NxOisData(std::shared_ptr<NitroX::NxIndexParam> param, const double & overnightRate,
			const std::vector<std::string> & tenors, const std::vector<double> & quotes,
			const std::vector<std::string> & fraTenors, const std::vector<double> & fraQuotes,
			const std::vector<Date> & customStartDates, const std::vector<Date> & customEndDates, const std::vector<double> & customQuotes,
			const std::vector<Date> & diracDates, const std::vector<double> & diracRates, const std::string & diracBasis,
			const std::vector<Date> & stepDates,
			const std::vector<Date> & fixingDates, const std::vector<double> & fixingRates,
			bool rejectZeroRates=true
			);

		NxOisData(std::shared_ptr<NitroX::NxIndexParam> param, const double & overnightRate,
			const std::vector<std::string> & tenors, const std::vector<double> & quotes,
			const std::vector<std::string> & fraTenors, const std::vector<double> & fraQuotes,
			const std::vector<Date> & customStartDates, const std::vector<Date> & customEndDates, const std::vector<double> & customQuotes,
			const std::vector<Date> & diracDates, const std::vector<double> & diracRates, const std::string & diracBasis,
			const std::vector<Date> & stepDates,
			const NxOisPastFixings & pastFixings,
			bool rejectZeroRates=true
			);

		const double & OvernightRate()const;
		const std::vector<std::string> & Tenors()const;
		const std::vector<double> & Quotes()const;
		const std::vector<std::string> & FraTenors()const;
		const std::vector<double> & FraQuotes()const;
		const std::vector<Date> & CustomStartDates()const;
		const std::vector<Date> & CustomEndDates()const;
		const std::vector<double> & CustomQuotes()const;
		const std::vector<Date> & DiracDates()const;
		const std::vector<double> & DiracRates()const;
		const std::string & DiracBasis()const;
		const std::vector<Date> & StepDates()const;
		const NxOisPastFixings & PastFixings()const;
	};
}

#endif /* __NX_DATAS_NXINDEXDATA_H__ */