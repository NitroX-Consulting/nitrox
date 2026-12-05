#ifndef __NX_SCHEDULE_H__
#define __NX_SCHEDULE_H__

#include <vector>
#include "NX_Error.h"
#include <string>

#include "NX_Date.h"
#include "NX_StringTools.h"


namespace NitroX
{
	class Schedule
	{
	private:
		// Steps `dt` back `nbSteps` periods from the roll anchor it already holds.
		// One place, so the counting loop and the generation loop cannot disagree.
		static void StepBack(Date & dt, char frequency, int freqNb, int nbSteps, bool applyEom)
		{
			if(frequency=='*')			//	Mexican TIIE: 28-day periods
			{
				dt.AddDay(-nbSteps * 28);
				return;					//	a 28-day cycle has no month-end to preserve
			}
			if(frequency=='+')
				dt.AddYear(-nbSteps * freqNb);
			else
				dt.AddMonth(-nbSteps * freqNb);

			if(applyEom)
				dt.Set(dt.NbDaysInMonth(), dt.Month(), dt.Year());
		}

	public:	// TODO: make protected again once the Bermudan pricers stop reading these members directly.
		std::vector<Date> vFlowDates;
		std::vector<double> vCoverage;

		std::string mBasis;
		char mFreq;

	public:
		const std::vector<Date> & FlowDates()const
		{
			return this->vFlowDates;
		}
		
		const std::vector<double> & Coverage()const
		{
			return this->vCoverage;
		}

		// Generates the coupon schedule between two dates.
		//
		// The unadjusted maturity is the roll anchor: anniversaries are generated
		// from it and only then adjusted, so one adjusted date never shifts the
		// next. `eom` requests the end-of-month rule, which applies only when the
		// anchor is itself the last day of its month.
		void Init(const Date & startDate, const Date & endDate, const std::string & rollHolidays, char rollRule, char frequency, const std::string & basis, const bool firstLongPeriod = false, const bool eom = false)
		{
			this->mBasis = basis;
			this->mFreq = frequency;

			Date startDt = startDate;
			startDt.Modify(rollHolidays, rollRule);

			Date endDt = endDate;
			Date tmpEndDt = endDt;
			tmpEndDt.Modify(rollHolidays, rollRule);
			if(tmpEndDt<=startDt)
				endDt.Modify(rollHolidays,'f');
			else
				endDt=tmpEndDt;

			// Anniversaries roll back from the unadjusted maturity, never from the
			// adjusted one. Rolling from the adjusted date shifted every coupon in
			// the schedule whenever the maturity landed on a weekend or holiday:
			// a 5Y quarterly from Monday 1-Jun-2026 put 14 of 20 dates on the 2nd.
			const Date rollAnchor = endDate;

			// The end-of-month rule only bites when the anchor is the last day of
			// its month; otherwise an ordinary anniversary roll is already right.
			const bool applyEom = eom && (rollAnchor.Day() == rollAnchor.NbDaysInMonth());

			
			int freqNb(0);
			switch(frequency)	//covers Bermudan schedules with 2, 3, 4, 5... year frequencies
			{
			case '1':
				freqNb=1;
				frequency='+';
				break;
			case '2':
				freqNb=2;
				frequency='+';
				break;
			case '3':
				freqNb=3;
				frequency='+';
				break;
			case '4':
				freqNb=4;
				frequency='+';
				break;
			case '5':
				freqNb=5;
				frequency='+';
				break;
			case '6':
				freqNb=6;
				frequency='+';
				break;
			case '7':
				freqNb=7;
				frequency='+';
				break;
			case '8':
				freqNb=8;
				frequency='+';
				break;
			case '9':
				freqNb=9;frequency='+';
				break;
			default:
				freqNb = StringTool::freqToFixingMat(frequency);
				break;
			};

			int i;
			if(freqNb>0)
			{	//freq > 0, so not a zero-coupon (FRA) schedule
				Date tmpdt = rollAnchor;
				i=0;
				while(tmpdt>startDt)
				{
					++i;
					tmpdt = rollAnchor;
					StepBack(tmpdt, frequency, freqNb, i, applyEom);
				}
			}
			else
			{	//zero-coupon schedule: two dates only, also used for FRAs and futures
				i=1;		
			}

			int nbdt = i+1;

			std::vector<Date> stdDates;

			stdDates.resize(nbdt);
			this->vFlowDates.resize(nbdt);
			this->vCoverage.resize(nbdt);

			// roll the anniversary dates backwards from the end
			stdDates[0] = startDt;
			this->vFlowDates[0] = stdDates[0];
			this->vCoverage[0] = 0.0;

			stdDates[nbdt-1] = endDt;		//already adjusted above, including the degenerate-maturity case
			for(i = 0; i<nbdt-2; ++i)
			{
				stdDates[nbdt-i-2] = rollAnchor;
				StepBack(stdDates[nbdt-i-2], frequency, freqNb, i+1, applyEom);
			}

			//then walk the payment dates and coverages forward from the start
			for(i=1; i<nbdt; i++)
			{
				this->vFlowDates[i] = stdDates[i];
				this->vFlowDates[i].Modify(rollHolidays, rollRule);
				this->vCoverage[i] = Date::Coverage(this->vFlowDates[i-1], this->vFlowDates[i], basis);
			}

			// Modified following can collapse payDate[0] onto payDate[1]. When it does, drop the duplicate.
			if(nbdt>2 && this->vFlowDates[0]==this->vFlowDates[1])
			{
				this->vFlowDates.erase(this->vFlowDates.begin());
				this->vCoverage.erase(this->vCoverage.begin());
				this->vCoverage[0]=0.0;
			}

			// Further adjustment, to avoid a micro first short period:
			if(firstLongPeriod && this->vFlowDates.size()>2)
			{
				// One period forward from the start, in the schedule's own unit
				// (28 days for TIIE, months otherwise), not always months.
				Date limitShortPeriodEnd = this->vFlowDates[0];
				if(frequency=='*')
					limitShortPeriodEnd.AddDay(28);
				else if(frequency=='+')
					limitShortPeriodEnd.AddYear(freqNb);
				else
					limitShortPeriodEnd.AddMonth(freqNb);
				limitShortPeriodEnd.AddDay(-5);	//the -5 days stops the roll rule from discarding a legitimate date
				if(this->vFlowDates[1]<limitShortPeriodEnd)
				{
					this->vFlowDates[1] = this->vFlowDates[0];
					this->vCoverage[1]=0.0;
					this->vCoverage[2] = Date::Coverage(this->vFlowDates[1], this->vFlowDates[2], basis);
					this->vFlowDates.erase(this->vFlowDates.begin());
					this->vCoverage.erase(this->vCoverage.begin());
				}
			}
			
		};

		void Init(const Date & startDate, const std::string & matCode, const std::string & rollHolidays, char rollRule, char frequency, const std::string & basis)
		{
			Date startDt = startDate;
			startDt.Modify(rollHolidays, 'f');	//the start date must be a business day
			Date end = Date::GetFwdDate(startDt, matCode, rollHolidays);
			this->Init(startDt, end, rollHolidays, rollRule, frequency, basis, true);
		};

		void Init(const Date & tradeDate, std::string bizzDaysRule, const std::string & matCode, const std::string & rollHolidays, char rollRule, char frequency, const std::string & basis)
		{
			Date tradeDt = tradeDate;
			tradeDt.Modify(rollHolidays, rollRule);
			Date startDate = tradeDt;
			if(bizzDaysRule != "")startDate.ValueDate(bizzDaysRule);
			this->Init(startDate, matCode, rollHolidays, rollRule, frequency, basis);
		}
		
		void Init(const Date & today, std::string bizzDaysRule, const std::string & startCode, const std::string & matCode, const std::string & rollHolidays, char rollRule, char frequency, const std::string & basis)
		{
			Date tradeDate;
			if(startCode == "")
				tradeDate = today;	// no start code: start from today, then roll to spot.
			else
				tradeDate = Date::GetFwdDate(today, startCode, rollHolidays);

			// special cases: ON (overnight), TN (tom-next) and SN (spot-next)
			if(matCode == "ON" || matCode == "on")	//overnight
			{
				return this->Init(tradeDate, "1D", rollHolidays, 'f', frequency, basis);
			}
			if(matCode == "TN" || matCode == "tn")	//tom-next
			{
				tradeDate.AddDay();
				tradeDate.Modify(rollHolidays, 'f');
				return this->Init(tradeDate, "1D", rollHolidays, 'f', frequency, basis);
			}
			if(matCode == "SN" || matCode == "sn")	//spot-next
			{
				return this->Init(tradeDate, bizzDaysRule, "1D", rollHolidays, 'f', frequency, basis);
			}

			return this->Init(tradeDate, bizzDaysRule, matCode, rollHolidays, rollRule, frequency, basis);//convenient for swaptions, to get the exercise date
		};

		const std::string & Basis()const
		{
			return this->mBasis;
		};

		const Date & EndDate()const
		{
			int nbFlows = this->vFlowDates.size();
			if(nbFlows>0)
				return this->vFlowDates[nbFlows-1];
			else
				throw NitroX::Error("Error : no possible end date for an empty schedule");
		};

		const Date & StartDate()const
		{
			int nbFlows = this->vFlowDates.size();
			if(nbFlows>0)
				return this->vFlowDates[0];
			else
				throw NitroX::Error("Error : no possible start date for an empty schedule");
		};

		const Date & LastPeriodStartDate()const
		{
			int nbFlows = this->vFlowDates.size();
			if(nbFlows>1)
				return this->vFlowDates[nbFlows-2];
			else
				throw NitroX::Error("Error : no possible end date for an empty schedule");
		};

		bool operator<(const Schedule & that)const	//orders schedules by increasing maturity
		{
			return this->EndDate()<that.EndDate();
		};

	// CDS-specific initialisation
	private:
		static Date NextCdsDate(const Date & dt, const std::string & rollHolidays)
		{
			int year(dt.Year());
			Date twentyDecCurrentYear(20, 12, year);
			twentyDecCurrentYear.Modify(rollHolidays, 'f');	//rollRule is always following for cds.
			if(dt>=twentyDecCurrentYear)
			{
				Date twentyMarNextYear(20, 3, year+1);
				twentyMarNextYear.Modify(rollHolidays, 'f');	//rollRule is always following for cds.
				return twentyMarNextYear;
			}
			
			Date twentySepCurrentYear(20, 9, year);
			twentySepCurrentYear.Modify(rollHolidays, 'f');	//rollRule is always following for cds.
			if(dt>=twentySepCurrentYear)
			{
				return twentyDecCurrentYear;
			};
			
			Date twentyJunCurrentYear(20, 6, year);
			twentyJunCurrentYear.Modify(rollHolidays, 'f');	//rollRule is always following for cds.
			if(dt>=twentyJunCurrentYear)
			{
				return twentySepCurrentYear;
			};
			
			Date twentyMarCurrentYear(20, 3, year);
			twentyMarCurrentYear.Modify(rollHolidays, 'f');	//rollRule is always following for cds.
			if(dt>=twentyMarCurrentYear)
			{
				return twentyJunCurrentYear;
			};
			return twentyMarCurrentYear;
		};
	public:
		void CdsInit(const Date & startDate, const Date & endDate, const std::string & rollHolidays, const std::string & basis, bool lastBroken=false) 
		{
			this->vFlowDates.resize(0);
			this->vCoverage.resize(0);
			this->mBasis = basis;
			this->mFreq = 'Q';

			if(endDate<=startDate)
			{
				std::string errMsg("Error in Schedule::CdsInit : endDate<=startDate not allowed.");
				throw NitroX::Error(errMsg);
			}
			Date nextDate;
			
			Date startDt = startDate;
			startDt.Modify(rollHolidays, 'f');	//rollRule is always following for cds.

			Date endDt(endDate);
			endDt.Modify(rollHolidays, 'f');
			
			// the CDS start date is the first element of the schedule
			this->vFlowDates.push_back(startDt);
			this->vCoverage.push_back(0);
			Date nextCdsDt(this->vFlowDates.back());

			do
			{
				nextCdsDt=Schedule::NextCdsDate(this->vFlowDates.back(), rollHolidays);
				double coverage = Date::Coverage(this->vFlowDates.back(), nextCdsDt, basis);
				this->vFlowDates.push_back(nextCdsDt);
				this->vCoverage.push_back(coverage);
			}
			while (nextCdsDt < endDt);
			if(lastBroken)
			{
				size_t nbDates = this->vFlowDates.size();
				if(nbDates>1)
				{
					this->vFlowDates[nbDates-1]=endDt;
					this->vCoverage[nbDates-1]=Date::Coverage(this->vFlowDates[nbDates-2], this->vFlowDates[nbDates-1], basis);
				};
			}
		};

		void CdsInit(const Date & startDate, const std::string & matCode, const std::string & rollHolidays, const std::string & basis)
		{
			Date startDt = startDate;
			startDt.Modify(rollHolidays, 'f');	//the start date must be a business day
			Date end = Date::GetFwdDate(startDt, matCode, rollHolidays);
			this->CdsInit(startDt, end, rollHolidays, basis);
		};

		void CdsInit(const Date & tradeDate, std::string bizzDaysRule, const std::string & matCode, const std::string & rollHolidays, const std::string & basis)
		{
			Date tradeDt = tradeDate;
			tradeDt.Modify(rollHolidays, 'f');
			Date startDate = tradeDt;
			if(bizzDaysRule != "")startDate.ValueDate(bizzDaysRule);
			this->CdsInit(startDate, matCode, rollHolidays, basis);
		}
	};
}

#endif /* __NX_SCHEDULE_H__ */