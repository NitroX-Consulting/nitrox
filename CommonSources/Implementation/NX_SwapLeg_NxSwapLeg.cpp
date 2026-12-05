#include "NX_SwapLeg_NxSwapLeg.h"
#include "NX_Error.h"

#include <algorithm>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

#include "NX_SwapLegPricer_NxSwapLegPricer.h"	//so it can be initialised with a default pricer

#include "NX_RateTools.h"

namespace NitroX
{
	void NxSwapLeg::Init()
	{
		// the default FixCouponPricer is an NxFixCouponPricer
		std::shared_ptr<NxSwapLegPricer> defaultPricer = std::shared_ptr<NxSwapLegPricer>(new NxSwapLegPricer);
		this->pPricer = defaultPricer;
		this->mCcy = "";
		this->mBasis = "";
		this->mFreq = '\0';
		this->mFixRate = 0.0;	// never left uninitialised
		this->mFloatRate = "";
		this->mNotionalExchange = false;
		this->vNotional.resize(0);
		this->vFlowDates.resize(0);
		this->vCoverage.resize(0);
	}

	NxSwapLeg::NxSwapLeg()
	{
		this->Init();
	};

	void NxSwapLeg::Init(const Date & startDate, const Date & endDate, const std::string & rollHolidays, char rollRule, char frequency, const std::string & basis, 
			const std::string & ccy, double fixRate, std::string floatRate, bool notionalExchange, double notional)
	{
		this->Init();
		this->Schedule::Init(startDate, endDate, rollHolidays, rollRule, frequency, basis);
		this->mCcy = ccy;
		this->mFixRate = fixRate;
		this->mFloatRate = floatRate;
		this->mNotionalExchange = notionalExchange;
		
		int nbDates = this->vFlowDates.size();
		this->vNotional.resize(nbDates);
		if(nbDates>0)
		{
			this->vNotional[nbDates-1]=0.0;
			int i;
			for(i=0;i<nbDates-1;++i)
				this->vNotional[i]=notional;				
		}
	}

	void NxSwapLeg::Init(const Date & startDate, const std::string & matCode, const std::string & rollHolidays, char rollRule, char frequency, const std::string & basis,
		const std::string & ccy, double fixRate, std::string floatRate, bool notionalExchange, double notional)
	{
		this->Init();
		this->Schedule::Init(startDate, matCode, rollHolidays, rollRule, frequency, basis);
		this->mCcy = ccy;
		this->mFixRate = fixRate;
		this->mFloatRate = floatRate;
		this->mNotionalExchange = notionalExchange;
		
		int nbDates = this->vFlowDates.size();
		this->vNotional.resize(nbDates);
		if(nbDates>0)
		{
			this->vNotional[nbDates-1]=0.0;
			int i;
			for(i=0;i<nbDates-1;++i)
				this->vNotional[i]=notional;				
		}
	}

	void NxSwapLeg::Init(const Date & tradeDate, std::string bizzDaysRule, const std::string & matCode, const std::string & rollHolidays, char rollRule, char frequency, const std::string & basis,
		const std::string & ccy, double fixRate, std::string floatRate, bool notionalExchange, double notional)
	{
		this->Init();
		this->Schedule::Init(tradeDate, bizzDaysRule, matCode, rollHolidays, rollRule, frequency, basis);
		this->mCcy = ccy;
		this->mFixRate = fixRate;
		this->mFloatRate = floatRate;
		this->mNotionalExchange = notionalExchange;
		
		int nbDates = this->vFlowDates.size();
		this->vNotional.resize(nbDates);
		if(nbDates>0)
		{
			this->vNotional[nbDates-1]=0.0;
			int i;
			for(i=0;i<nbDates-1;++i)
				this->vNotional[i]=notional;				
		}
	}

	void NxSwapLeg::Init(const Date & today, std::string bizzDaysRule, const std::string & startCode,  const std::string & matCode, const std::string & rollHolidays, char rollRule, char frequency, const std::string & basis,
		const std::string & ccy, double fixRate, std::string floatRate, bool notionalExchange, double notional)
	{
		this->Init();
		this->Schedule::Init(today, bizzDaysRule, startCode, matCode, rollHolidays, rollRule, frequency, basis);
		this->mCcy = ccy;
		this->mFixRate = fixRate;
		this->mFloatRate = floatRate;
		this->mNotionalExchange = notionalExchange;
		
		int nbDates = this->vFlowDates.size();
		this->vNotional.resize(nbDates);
		if(nbDates>0)
		{
			this->vNotional[nbDates-1]=0.0;
			int i;
			for(i=0;i<nbDates-1;++i)
				this->vNotional[i]=notional;				
		}
	}


	const std::vector<double> & NxSwapLeg::SetAccreting(const double & accretingRate)
	{
		int nbDates = this->NbFlowDates();
		// Reason: vNotional[i] is the notional of the period that starts at
		// FlowDate(i), so the last entry is the notional after maturity -- 0,
		// and the step down to it is the final redemption. Accreting that entry
		// too would turn the redemption into a small negative flow on any leg
		// with notional exchange.
		int i;
		for(i=1;i<nbDates-1;++i)
		{
			this->vNotional[i] = this->vNotional[i-1] * (1 + this->Coverage(i) * accretingRate);
		}
		if(nbDates>0)
			this->vNotional[nbDates-1] = 0.0;
		return this->vNotional;
	}

	void NxSwapLeg::SetAccreting(const std::vector<Date> & sourceFlowDates, const std::vector<double> & sourceNotionals)
	{
		// Reason: the loop below reads sourceNotionals[sourceIndex] with
		// sourceIndex bounded by the date count, so an empty schedule or one with
		// fewer notionals than dates would read past the end.
		if(sourceFlowDates.empty())
			throw NitroX::Error("Error : SetAccreting was given an empty notional schedule.");
		if(sourceNotionals.size() != sourceFlowDates.size())
			throw NitroX::Error("Error : SetAccreting was given " + std::to_string(sourceFlowDates.size())
				+ " dates but " + std::to_string(sourceNotionals.size()) + " notionals.");

		int sourceIndex = 0;
		int nbSourceDates = sourceFlowDates.size();
		
		int nbDates = this->NbFlowDates();
		int i;
		// The last entry is the after-maturity notional and stays 0 (see above).
		for(i=0;i<nbDates-1;++i)
		{
			if(sourceIndex<nbSourceDates-1)
			{
				if(sourceFlowDates[sourceIndex+1] <= this->FlowDate(i))
				{
					++sourceIndex;
				}
			}
			this->vNotional[i] = sourceNotionals[sourceIndex];
		}
		if(nbDates>0)
			this->vNotional[nbDates-1] = 0.0;
	}

	// operators implementation

	bool NxSwapLeg::operator==(const NxSwapLeg& that)const
	{
		if(this->Ccy() != that.Ccy())return false;
		if(this->IndexName() != that.IndexName())return false;
		if(this->FixRate() != that.FixRate()) return false;
		if(this->Frequency() != that.Frequency())return false;
		if(this->Basis() != that.Basis())return false;
		if(this->StartDate() != that.StartDate())return false;
		if(this->EndDate() != that.EndDate())return false;
		if(this->NotionalExchange() != that.NotionalExchange())return false;

		return true;
	}

	bool NxSwapLeg::operator!=(const NxSwapLeg& that)const
	{
		return(!(*this==that));
	}
	bool NxSwapLeg::operator<(const NxSwapLeg& that)const
	{
		// Reason: std::map and std::set need a strict weak ordering ("every
		// field less" is not one). Lexicographic over exactly the fields
		// operator== compares, so that !(a<b) && !(b<a) holds exactly when
		// a == b.
		const char thisFreq = this->Frequency(), thatFreq = that.Frequency();
		const bool thisExch = this->NotionalExchange(), thatExch = that.NotionalExchange();
		return std::tie(this->Ccy(), this->IndexName(), this->FixRate(), thisFreq, this->Basis(),
						this->StartDate(), this->EndDate(), thisExch)
			 < std::tie(that.Ccy(), that.IndexName(), that.FixRate(), thatFreq, that.Basis(),
						that.StartDate(), that.EndDate(), thatExch);
	}

	// mandatory implementation of pure virtual functions inherited from Instrument :

	void NxSwapLeg::SetPricer(std::shared_ptr<InstrumentPricer> pricer)
	{
		// Reason: test the cast result, not the pPricer member (never null,
		// since Init() installs a default), or a pricer of the wrong type would
		// be accepted and the next PV would crash. A null argument is refused
		// before PricerType() dereferences it.
		if(!pricer)
			throw NitroX::Error("Error : no pricer given for a NxSwapLeg instrument.");
		std::shared_ptr<NxSwapLegPricer> tmpPricer = std::dynamic_pointer_cast<NxSwapLegPricer>(pricer);
		if(!tmpPricer)
			throw NitroX::Error("Error : " + pricer->PricerType() + " cannot price NxSwapLeg instrument.");

		this->pPricer = tmpPricer;	
	}

	std::shared_ptr<NxSwapLegPricer> NxSwapLeg::Pricer()const
	{
		return this->pPricer;
	}

	std::vector<NxLegFlow> NxSwapLeg::Flows(const Date & cutOff, const IndexLoc * indexLoc, double couponRate)const
	{
		std::vector<NxLegFlow> res;
		const int nbFlows = this->NbFlowDates();
		if(nbFlows < 1)return res;
		const bool notionalExchange = this->NotionalExchange();

		// A leg that has not started yet: its initial exchange is still to come
		// (a forward-starting leg, or a forward-starting cancel). The row is
		// there even without an exchange, as a zero, so the cancellation table
		// keeps the shape it always had.
		if(cutOff <= this->FlowDate(0))
		{
			NxLegFlow f;
			f.date = this->FlowDate(0);
			f.period = 0;
			f.notional = 0.0;
			f.coverage = this->Coverage(0);
			f.floatRate = 0.0;
			f.interest = 0.0;
			f.principal = notionalExchange ? -this->Notional(0) : 0.0;
			res.push_back(f);
		}

		// Reason: the first period paying on or after the cut-off, and every one
		// after it, the running one at full coverage -- the rule every leg
		// valuation (PV, cancellation, sensitivities) uses. Dates are
		// increasing, so the scan stops at the first one in range.
		int first = 1;
		while(first < nbFlows && !(cutOff <= this->FlowDate(first)))++first;

		const std::string & basis = this->Basis();
		for(int i = first; i < nbFlows; ++i)
		{
			NxLegFlow f;
			f.date = this->FlowDate(i);
			f.period = i;
			f.notional = this->Notional(i-1);	// a period accrues on the notional at its start
			f.coverage = this->Coverage(i);
			f.floatRate = (indexLoc != NULL) ? indexLoc->IndexRate(this->FlowDate(i-1), this->FlowDate(i), basis) : 0.0;
			f.interest = f.coverage * (couponRate + f.floatRate) * f.notional;
			f.principal = notionalExchange ? this->Notional(i-1) - this->Notional(i) : 0.0;
			res.push_back(f);
		}
		return res;
	}

	std::shared_ptr<IndexLoc> NxSwapLeg::ResolveIndexLoc(const IndexGlob & indexGlob)const
	{
		if(this->IndexName() == "")return std::shared_ptr<IndexLoc>();
		try
		{
			return indexGlob.GetIndexLoc(this->Ccy(), this->IndexName());
		}
		catch(const NitroX::Error &)
		{
			// Reason: a curve set may carry the index under its tenor-suffixed
			// name ("EURIBOR6") while the leg names the family ("EURIBOR"); the
			// leg's frequency says which tenor.
			std::string altName = this->IndexName();
			altName += StringTool::intToString(StringTool::freqToFixingMat(this->Frequency()));
			return indexGlob.GetIndexLoc(this->Ccy(), altName);
		}
	}

	NxWallet NxSwapLeg::Pv(const DiscountLoc * discLoc, const IndexLoc * indexLoc,  const Date & pvDt)const
	{
		NxWallet res;
		if(this->NbFlowDates() < 1)return res;

		// Cut at the pricing date: a flow before it is treated as paid. The
		// leg pricer's CalcPv cuts at the curve date instead; the two agree
		// whenever they are the same date (tests/test_pvpaths.cpp).
		double totPv = 0.0;
		const std::vector<NxLegFlow> flows = this->Flows(pvDt, indexLoc, this->CouponFixRate());
		for(size_t k = 0; k < flows.size(); ++k)
		{
			// The principal is a flow on its date like the interest, so it takes the
			// same discount factor. Booking it at face value would overstate a 10y
			// 1mm redemption at DF 0.70 by about 300k, and hide the principal's
			// rate sensitivity from portfolio DV01.
			totPv += discLoc->DiscountFactor(pvDt, flows[k].date) * (flows[k].interest + flows[k].principal);
		}
		res.Add(this->Ccy(), totPv);
		return res;
	}

	// specific swapleg functions :

	const std::string & NxSwapLeg::Ccy()const{return this->mCcy;}	// currency of the swap leg coupon payments.
	
	char NxSwapLeg::Frequency()const{return this->mFreq;}		// frequency of the swap leg coupons.
	
	const std::string & NxSwapLeg::Basis()const{return this->mBasis;}	// basis of the swap leg rate.
	
	const double & NxSwapLeg::FixRate()const{return this->mFixRate;}

	double NxSwapLeg::CouponFixRate()const
	{
		// Reason: a zero-coupon inflation swap quotes its fixed rate compounded
		// annually -- the leg pays N * ((1 + r)^t - 1) at maturity -- but every
		// coupon loop computes Coverage(i) * rate * N, which for basis "Z" is a
		// simple 30/360 rate. Multiplying the quoted rate in directly would value
		// the leg as simple interest: right at 1Y, but a 10Y swap at its own par
		// rate would be worth about -2% of notional. The par-rate side
		// converts BB -> Z over StartDate()/EndDate() (NxSwapLegPricer::
		// CalcFixRate, CalcSensi); this is the exact inverse over the same
		// dates, so a swap struck at its par rate prices to zero.
		if(this->mBasis == "Z" || this->mBasis == "z")
			return RateTool::ConvertRate(this->StartDate(), this->EndDate(), this->mFixRate, "Z", "BB");
		return this->mFixRate;
	}
	
	const std::string & NxSwapLeg::IndexName()const{return this->mFloatRate;}
	
	const Date& NxSwapLeg::StartDate()const
	{
		if(this->vFlowDates.size()>0)
		{
			return this->vFlowDates[0];
		}
		else
			throw NitroX::Error("Error : Swap Leg is empty.");
	}

	const Date& NxSwapLeg::EndDate()const
	{
		int nbDates = this->vFlowDates.size();
		if(nbDates>0)
			return this->vFlowDates[nbDates-1];
		else
			throw NitroX::Error("Error : Swap Leg is empty.");
	}

	bool NxSwapLeg::NotionalExchange()const	// typicaly true in the case of a swap leg of a cross currency swap, false for a single currency vanilla swap.

	{
		return this->mNotionalExchange;
	}	

	int NxSwapLeg::NbFlowDates()const
	{
		return (int)(this->vFlowDates.size());
	}

	const double & NxSwapLeg::Notional(const int & i)const
	{
		return this->vNotional[i];
	}

	const Date & NxSwapLeg::FlowDate(const int & i)const
	{
		return this->vFlowDates[i];	
	}

	const double & NxSwapLeg::Coverage(const int & i)const
	{
		return this->vCoverage[i];
	}
	
	void NxSwapLeg::SetFixRate(double fixRate)
	{
		this->mFixRate = fixRate;
	}

	// mandatory implementation of pure virtual functions inherited from Instrument
	std::string NxSwapLeg::InstrumentType()const
	{
		return "SwapLeg";
	}

	double NxSwapLeg::CalcSensi(const IndexGlob & indexGlob,  const Date & dt)const
	{
		std::shared_ptr<DiscountLoc> pDiscountLoc;
		pDiscountLoc = indexGlob.GetDiscountLoc(this->Ccy());

		return this->Pricer()->CalcSensi(*this, &(*(pDiscountLoc)), dt);
	}
	
	double NxSwapLeg::CalcSensi(const DiscountLoc * discLoc,  const Date & dt, const double inflaRate)const
	{
		return this->Pricer()->CalcSensi((*this), discLoc, dt, inflaRate) ;
	}

	double NxSwapLeg::CalcSensiIrr(const double & irr, const std::string & irrBasis) const
	{
		int nbDates = this->NbFlowDates();
		if(nbDates < 2)return 0.0;

		double res = 0.0;
		Date dt = this->vFlowDates[0];
		int i;
		for(i=1;i<nbDates;++i)
		{
			res += Date::DiscountFactor(dt, this->FlowDate(i), irr, irrBasis) * this->Coverage(i) * this->Notional(i-1);
		}
		return res;	
	}

	double NxSwapLeg::CalcPv(const IndexGlob & indexGlob,  const Date & dt)const
	{
		std::shared_ptr<DiscountLoc> pDiscountLoc;
		pDiscountLoc = indexGlob.GetDiscountLoc(this->Ccy());

		const std::shared_ptr<IndexLoc> pIndexLoc = this->ResolveIndexLoc(indexGlob);
		const IndexLoc * indexLoc = pIndexLoc.get();
		// Reason: a seasoned leg is priced, not refused. Every index rates a
		// period that started before the curve from its history -- OIS compounds
		// its past fixings (NxOisIndex::IndexRate), IBOR reads its fixing,
		// inflation reads the published CPI -- and the pricer already cuts the
		// flows at the curve date. Refusing here would make every par rate and
		// PV01 of a seasoned swap an error, although the portfolio PV of the
		// same swap (NxSwapLeg::Pv) prices it.
		return this->Pricer()->CalcPv(*this, &(*(pDiscountLoc)),  indexLoc, dt) ;
	}

	double NxSwapLeg::CalcPv(const DiscountLoc * discLoc, const IndexLoc * indexLoc,  const Date & dt)const
	{
		return this->Pricer()->CalcPv((*this), discLoc, indexLoc, dt);
	}

	double NxSwapLeg::CalcFixRate(const IndexGlob & indexGlob, double targetPv,  const Date & pvDt)const
	{
		std::shared_ptr<DiscountLoc> pDiscountLoc;
		pDiscountLoc = indexGlob.GetDiscountLoc(this->Ccy());

		const std::shared_ptr<IndexLoc> pIndexLoc = this->ResolveIndexLoc(indexGlob);
		const IndexLoc * indexLoc = pIndexLoc.get();

		return this->Pricer()->CalcFixRate(*this, &(*(pDiscountLoc)),  indexLoc, pvDt, targetPv) ;
	}

	double NxSwapLeg::CalcFixRate(const DiscountLoc * discLoc, const IndexLoc * indexLoc, double targetPv,  const Date & pvDt)const
	{
		return this->Pricer()->CalcFixRate((*this), discLoc, indexLoc, pvDt, targetPv);
	}

	NxSwapLeg::NxSwapLeg(const Date & startDate, const Date & endDate, const std::string & rollHolidays, char rollRule, char frequency, const std::string & basis, 
			  const std::string & ccy, double fixRate, std::string floatRate, bool notionalExchange, double notional)
	{
		this->Init(startDate, endDate, rollHolidays, rollRule, frequency, basis, ccy, fixRate, floatRate, notionalExchange, notional);
	}

	NxSwapLeg::NxSwapLeg(const Date & startDate, const std::string & matCode, const std::string & rollHolidays, char rollRule, char frequency, const std::string & basis,
			  const std::string & ccy, double fixRate, std::string floatRate, bool notionalExchange, double notional)
	{
		this->Init(startDate, matCode, rollHolidays, rollRule, frequency, basis, ccy, fixRate, floatRate, notionalExchange, notional);
	}

	NxSwapLeg::NxSwapLeg(const Date & tradeDate, std::string bizzDaysRule, const std::string & matCode, const std::string & rollHolidays, char rollRule, char frequency, const std::string & basis,
		const std::string & ccy, double fixRate, std::string floatRate, bool notionalExchange, double notional)
	{
		this->Init(tradeDate, bizzDaysRule, matCode, rollHolidays, rollRule, frequency, basis, ccy, fixRate, floatRate, notionalExchange, notional);
	}

	NxSwapLeg::NxSwapLeg(const Date & today, std::string bizzDaysRule, const std::string & startCode,  const std::string & matCode, const std::string & rollHolidays, char rollRule, char frequency, const std::string & basis,
		const std::string & ccy, double fixRate, std::string floatRate, bool notionalExchange, double notional)
	{
		this->Init(today, bizzDaysRule, startCode, matCode, rollHolidays, rollRule, frequency, basis, ccy, fixRate, floatRate, notionalExchange, notional);
	}
}