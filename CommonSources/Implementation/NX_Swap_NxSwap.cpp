#include "NX_Swap_NxSwap.h"
#include "NX_Error.h"

#include <cmath>
#include <iomanip>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "NX_SwapLeg_NxSwapLeg.h"



namespace NitroX
{
	NxSwap::NxSwap()
	{
		this->Init();
	}

	NxSwap::NxSwap(const NxSwap & that)
		: pPricer(that.pPricer), vCoefs(that.vCoefs)
	{
		// Reason: clone each leg so the copy owns its own schedule,
		// notionals and fixed rate (see the header).
		this->vLegs.reserve(that.vLegs.size());
		for(size_t i=0;i<that.vLegs.size();++i)
			this->vLegs.push_back(that.vLegs[i] ? std::make_shared<NxSwapLeg>(*that.vLegs[i]) : std::shared_ptr<NxSwapLeg>());
	}

	NxSwap & NxSwap::operator=(const NxSwap & that)
	{
		// Copy-and-swap: a leg copy that throws leaves *this untouched.
		if(this != &that)
		{
			NxSwap tmp(that);
			this->pPricer.swap(tmp.pPricer);
			this->vLegs.swap(tmp.vLegs);
			this->vCoefs.swap(tmp.vCoefs);
		}
		return *this;
	}

	bool NxSwap::operator==(const NxSwap& that)const
	{
		int nbLegs = this->NbLegs();
		if(nbLegs != that.NbLegs())return false;
		int i;
		for(i=0;i<nbLegs;++i)
		{
			if(*(this->Leg(i)) != *(that.Leg(i)))return false;
		}
		return true;
	}

	bool NxSwap::operator!=(const NxSwap& that)const
	{
		return(!(*this==that));
	}
	bool NxSwap::operator<(const NxSwap& that)const
	{
		// Reason: std::map and std::set need a strict weak ordering in which two
		// different swaps with the same leg count are not equivalent.
		// Lexicographic: leg count first, then the first leg that differs
		// decides, using NxSwapLeg::operator<.
		const int nbLegs = this->NbLegs();
		const int thatNbLegs = that.NbLegs();
		if(nbLegs != thatNbLegs)return nbLegs < thatNbLegs;
		for(int i=0;i<nbLegs;++i)
		{
			const NxSwapLeg & a = *(this->Leg(i));
			const NxSwapLeg & b = *(that.Leg(i));
			if(a < b)return true;
			if(b < a)return false;
		}
		return false;
	}


	// mandatory implementation of pure virtual functions inherited from Instrument
	std::string NxSwap::InstrumentType()const
	{
		return "Swap";
	}

	void NxSwap::SetPricer(std::shared_ptr<InstrumentPricer> pricer)
	{
		// Reason: test the cast result, not the pPricer member (never null,
		// since Init() installs a default), or a pricer of the wrong type would
		// be accepted and the next PV would crash. A null argument is refused
		// before PricerType() dereferences it.
		if(!pricer)
			throw NitroX::Error("Error : no pricer given for a NxSwap instrument.");
		std::shared_ptr<NxSwapPricer> tmpPricer = std::dynamic_pointer_cast<NxSwapPricer>(pricer);
		if(!tmpPricer)
			throw NitroX::Error("Error : " + pricer->PricerType() + " cannot price NxSwap instrument.");

		this->pPricer = tmpPricer;	
	}

	NxWallet NxSwap::Pv(const IndexGlob & indexGlob,  const Date & pvDt)const
	{
		NxWallet res;

		int nbLegs = this->NbLegs();
		
		int i;
		for(i=0;i<nbLegs;++i)
		{
			std::shared_ptr<DiscountLoc> pDiscountLoc;
			pDiscountLoc = indexGlob.GetDiscountLoc(this->Leg(i)->Ccy());
			
			const std::shared_ptr<IndexLoc> pIndexLoc = this->Leg(i)->ResolveIndexLoc(indexGlob);
			const IndexLoc * indexLoc = pIndexLoc.get();
			// Reason: a floating leg is discounted on its index's own funding
			// curve, where the leg's par rate, PV01 and cancellation use the
			// currency's discount curve. The two are one curve whenever a
			// currency has a single funding curve.
			if(indexLoc != NULL)pDiscountLoc = indexLoc->GetFundingPtr();
			res.Add(this->Leg(i)->Pv(&(*pDiscountLoc), indexLoc, pvDt), this->Coef(i));
		}
		return res;
	}


	// mandatory implementation of pure virtual functions inherited from Swap
	void NxSwap::AddLeg(std::shared_ptr<NxSwapLeg> leg, double coef)
	{
		this->vLegs.push_back(leg);
		this->vCoefs.push_back(coef);
	}

	void NxSwap::SetAccreting(const double & accretingRate, const int & leg)
	{
		// Reason: the other legs follow this leg's accretion in
		// proportion to their own notional, not in its amounts: on a
		// cross-currency swap the legs carry different notionals in different
		// currencies. Each ratio is read before any leg is rewritten; it is
		// exactly 1 on a single-notional swap, where nothing changes.
		const double sourceNotional = this->Leg(leg)->Notional(0);
		if(sourceNotional == 0.0)
			throw NitroX::Error("Error : cannot accrete a swap leg whose notional is zero.");
		std::vector<double> ratios(this->NbLegs(), 1.0);
		int i;
		for(i=0;i<this->NbLegs();++i)
			ratios[i] = this->vLegs[i]->Notional(0) / sourceNotional;

		std::vector<double> newNotionals =	this->vLegs[leg]->SetAccreting(accretingRate);
		for(i=0;i<this->NbLegs();++i)
		{
			if(i!=leg)
			{
				std::vector<double> scaled(newNotionals);
				for(size_t k=0;k<scaled.size();++k)
					scaled[k] *= ratios[i];
				this->vLegs[i]->SetAccreting(this->vLegs[leg]->FlowDates(), scaled);
			}
		}
	}

	double NxSwap::GetNotional(const Date & dt,int leg)const
	{
		// Reason: Notional(i) is the notional of the period that STARTS at
		// FlowDate(i) (NxLegFlow: interest paid at FlowDate(i) is on
		// Notional(i-1)). Returning Notional(i) for the first flow date on or
		// after dt would give the NEXT period's notional inside a period (wrong
		// on an amortising swap). So: the notional of the period running on
		// dt -- on a flow date, the period starting there; before the first
		// flow date, Notional(0); on or after the last one, 0.
		const std::shared_ptr<const NxSwapLeg> pLeg = this->Leg(leg);	// validates leg
		const int nbDates = pLeg->NbFlowDates();
		if(nbDates == 0)return 0.0;
		if(dt < pLeg->FlowDate(0))return pLeg->Notional(0);
		int i = nbDates - 1;
		while(dt < pLeg->FlowDate(i))--i;	// stops at 0 at the latest: FlowDate(0) <= dt
		return pLeg->Notional(i);
	}

	int NxSwap::NbLegs()const
	{
		return this->vLegs.size();
	}

	namespace
	{
		// A notional as an error message shows it: 15 significant digits, not
		// StringTool::doubleToString's 30 fixed decimals.
		std::string NotionalText(double x)
		{
			std::ostringstream oss;
			oss << std::setprecision(15) << x;
			return oss.str();
		}

		// One bounds check for both Leg(i) overloads, so neither has to call the
		// other through a const_cast.
		void CheckLegIndex(int i, int nbLegs)
		{
			if(i<0)
			{
				std::string errMsg = "Error : Leg number " + StringTool::intToString(i) + "cannot be negative";
				throw NitroX::Error(errMsg);
			}
			if(i>= nbLegs)
			{
				std::string errMsg = "Error : Leg number " + StringTool::intToString(i) + "has to be < " + StringTool::intToString(nbLegs);
				throw NitroX::Error(errMsg);
			}
		}
	}

	// A notional is refused unless positive and finite; the receive/pay
	// direction is in the coefs, not in the sign of the notional.
	void NxSwap::CheckNotional(double notional, const std::string & which)
	{
		if(!(notional > 0.0) || !std::isfinite(notional))
			throw NitroX::Error("Error : the " + which + " must be positive, got " + NotionalText(notional) + ".");
	}

	// A cross-currency swap has two different currencies and one
	// notional each. Reason: the currencies are compared upper-cased because
	// nxSwap.CrossCcyInit passes them as typed.
	void NxSwap::CheckCrossCcy(const std::string & recCcy, double recNotional,
							   const std::string & payCcy, double payNotional)
	{
		if(StringTool::upperCase(recCcy) == StringTool::upperCase(payCcy))
			throw NitroX::Error("Error : a cross-currency swap needs two different currencies, got " + recCcy + " on both legs."
				" Build a single-currency swap with NxSwap::Swap (nxSwap.SwapInit in Excel).");
		CheckNotional(recNotional, "receive leg notional");
		CheckNotional(payNotional, "pay leg notional");
	}

	std::shared_ptr<const NxSwapLeg> NxSwap::Leg(const int & i)const
	{
		CheckLegIndex(i, (int)this->vLegs.size());
		return this->vLegs[i];
	}

	std::shared_ptr<NxSwapLeg> NxSwap::Leg(const int & i)
	{
		CheckLegIndex(i, (int)this->vLegs.size());
		return this->vLegs[i];
	}

	char NxSwap::Frequency(const int & leg)const				// frequency of the swap leg coupons.
	{
		return this->Leg(leg)->Frequency();
	}

	const std::string & NxSwap::Basis(const int & leg)const	// basis of the swap leg rate.
	{
		return this->Leg(leg)->Basis();
	}

	const std::string & NxSwap::IndexName(const int & leg)const	// basis of the swap leg rate.
	{
		return this->Leg(leg)->IndexName();
	}

	const Date& NxSwap::StartDate(const int & leg)const
	{
		return this->Leg(leg)->StartDate();
	}

	const Date& NxSwap::EndDate(const int & leg)const
	{
		return this->Leg(leg)->EndDate();
	}


	const double & NxSwap::Coef(const int & i)const
	{
		return this->vCoefs[i];
	}

	double NxSwap::CalcFixRate(const IndexGlob & indexGlob, const int & legIndex, const Date & pvDt, double targetPv)const
	{
		return this->pPricer->CalcFixRate(*this, legIndex, indexGlob, pvDt, targetPv) ;
	}

	double  NxSwap::CalcPv(const IndexGlob & indexGlob,  const Date & dt)const
	{
		int i;
		double res = 0.0;
		for(i=0; i<this->NbLegs(); ++i)
		{
			res += this->vCoefs[i] * this->vLegs[i]->CalcPv(indexGlob, dt);
		}
		return res;
	}


	void NxSwap::Init()
	{
		std::shared_ptr<NxSwapPricer> defaultPricer = std::shared_ptr<NxSwapPricer>(new NxSwapPricer);
		this->pPricer = defaultPricer;
		this->vLegs.resize(0);
		this->vCoefs.resize(0);
	}

	void NxSwap::Init(const std::string & ccy, const Date & startDate, const Date & endDate, const std::string & rollHolidays, char rollRule, 
		  double fixRate, char fixFreq, const std::string & fixBasis, 
		  const std::string & floatIndex, char floatFreq, const std::string & floatBasis,
		  bool notionalExchange, double notional)
	{
		this->Init();
		std::shared_ptr<NxSwapLeg> fixLeg = 
			std::shared_ptr<NxSwapLeg>
			(
			new NitroX::NxSwapLeg(startDate, endDate, rollHolidays, rollRule, fixFreq, fixBasis, ccy, fixRate, "", notionalExchange, notional)
			);
		this->AddLeg(fixLeg, 1.0);

		std::shared_ptr<NxSwapLeg> floatLeg = 
			std::shared_ptr<NxSwapLeg>
			(
			new NitroX::NxSwapLeg(startDate, endDate, rollHolidays, rollRule, floatFreq, floatBasis, ccy, 0.0, floatIndex, notionalExchange, notional)
			);
		this->AddLeg(floatLeg, -1.0);
	}

	NxSwap::NxSwap(const std::string & ccy, const Date & startDate, const Date & endDate, const std::string & rollHolidays, char rollRule, 
		  double fixRate, char fixFreq, const std::string & fixBasis, 
		  const std::string & floatIndex, char floatFreq, const std::string & floatBasis,
		  bool notionalExchange, double notional)
	{
		this->Init(
				  ccy, startDate, endDate, rollHolidays, rollRule, 
				  fixRate, fixFreq, fixBasis, 
				  floatIndex, floatFreq, floatBasis,
				  notionalExchange, notional
				  );
	}


	void NxSwap::Init(const std::string & ccy, const Date & startDate, const std::string & matCode, const std::string & rollHolidays, char rollRule, 
		  double fixRate, char fixFreq, const std::string & fixBasis, 
		  const std::string & floatIndex, char floatFreq, const std::string & floatBasis,
		  bool notionalExchange, double notional)
	{
		this->Init();
		std::shared_ptr<NxSwapLeg> fixLeg = 
			std::shared_ptr<NxSwapLeg>
			(
			new NitroX::NxSwapLeg(startDate, matCode, rollHolidays, rollRule, fixFreq, fixBasis, ccy, fixRate, "", notionalExchange, notional)
			);
		this->AddLeg(fixLeg, 1.0);

		std::shared_ptr<NxSwapLeg> floatLeg = 
			std::shared_ptr<NxSwapLeg>
			(
			new NitroX::NxSwapLeg(startDate,matCode, rollHolidays, rollRule, floatFreq, floatBasis, ccy, 0.0, floatIndex, notionalExchange, notional)
			);
		this->AddLeg(floatLeg, -1.0);
	}

	NxSwap::NxSwap(const std::string & ccy, const Date & startDate, const std::string & matCode, const std::string & rollHolidays, char rollRule, 
		  double fixRate, char fixFreq, const std::string & fixBasis, 
		  const std::string & floatIndex, char floatFreq, const std::string & floatBasis,
		  bool notionalExchange, double notional)
	{
		this->Init(
				  ccy, startDate, matCode, rollHolidays, rollRule, 
				  fixRate, fixFreq, fixBasis, 
				  floatIndex, floatFreq, floatBasis,
				  notionalExchange, notional
				  );
	}

	void NxSwap::Init(const std::string & ccy, const Date & today, std::string bizzDaysRule, const std::string & startCode, const std::string & matCode, const std::string & rollHolidays, char rollRule, 
		  double fixRate, char fixFreq, const std::string & fixBasis, 
		  const std::string & floatIndex, char floatFreq, const std::string & floatBasis,
		  bool notionalExchange, double notional)
	{
		this->Init();
		std::shared_ptr<NxSwapLeg> fixLeg = 
			std::shared_ptr<NxSwapLeg>
			(
			new NitroX::NxSwapLeg(today, bizzDaysRule, startCode,  matCode, rollHolidays, rollRule, fixFreq, fixBasis, ccy, fixRate, "", notionalExchange, notional)
			);
		this->AddLeg(fixLeg, 1.0);

		std::shared_ptr<NxSwapLeg> floatLeg = 
			std::shared_ptr<NxSwapLeg>
			(
			new NitroX::NxSwapLeg(today, bizzDaysRule, startCode, matCode, rollHolidays, rollRule, floatFreq, floatBasis, ccy, 0.0, floatIndex, notionalExchange, notional)
			);
		this->AddLeg(floatLeg, -1.0);
	}

	NxSwap::NxSwap(const std::string & ccy,  const Date & today, std::string bizzDaysRule, const std::string & startCode, const std::string & matCode, const std::string & rollHolidays, char rollRule, 
		  double fixRate, char fixFreq, const std::string & fixBasis, 
		  const std::string & floatIndex, char floatFreq, const std::string & floatBasis,
		  bool notionalExchange, double notional)
	{
		this->Init(
				  ccy, today, bizzDaysRule, startCode, matCode, rollHolidays, rollRule, 
				  fixRate, fixFreq, fixBasis, 
				  floatIndex, floatFreq, floatBasis,
				  notionalExchange, notional
				  );
	}

	// for initialisations with 2 currencies :

	void NxSwap::Init(const Date & startDate, const Date & endDate, const std::string & rollHolidays, char rollRule, 
				  const std::string & recCcy, double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis, 
				  const std::string & payCcy, double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis, 
				  bool notionalExchange, double recNotional, double payNotional)
	{
		CheckNotional(recNotional, "receive leg notional");
		CheckNotional(payNotional, "pay leg notional");
		this->Init();
		std::shared_ptr<NxSwapLeg> fixLeg = 
			std::shared_ptr<NxSwapLeg>
			(
			new NitroX::NxSwapLeg(startDate, endDate, rollHolidays, rollRule, recFreq, recBasis, recCcy, recRate, recIndex, notionalExchange, recNotional)
			);
		this->AddLeg(fixLeg, 1.0);

		std::shared_ptr<NxSwapLeg> floatLeg = 
			std::shared_ptr<NxSwapLeg>
			(
			new NitroX::NxSwapLeg(startDate, endDate, rollHolidays, rollRule, payFreq, payBasis, payCcy, payRate, payIndex, notionalExchange, payNotional)
			);
		this->AddLeg(floatLeg, -1.0);
	}

	NxSwap::NxSwap(const Date & startDate, const Date & endDate, const std::string & rollHolidays, char rollRule, 
				  const std::string & recCcy, double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis, 
				  const std::string & payCcy, double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis, 
				  bool notionalExchange, double recNotional, double payNotional)
	{
		this->Init(startDate, endDate, rollHolidays, rollRule, 
				  recCcy, recRate, recIndex, recFreq, recBasis, 
				  payCcy, payRate, payIndex, payFreq, payBasis, 
				  notionalExchange, recNotional, payNotional
				  );
	}

	void NxSwap::Init(const Date & startDate, const std::string & matCode, const std::string & rollHolidays, char rollRule, 
				  const std::string & recCcy, double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis, 
				  const std::string & payCcy, double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis, 
				  bool notionalExchange, double recNotional, double payNotional)
	{
		CheckNotional(recNotional, "receive leg notional");
		CheckNotional(payNotional, "pay leg notional");
		this->Init();
		std::shared_ptr<NxSwapLeg> fixLeg = 
			std::shared_ptr<NxSwapLeg>
			(
			new NitroX::NxSwapLeg(startDate, matCode, rollHolidays, rollRule, recFreq, recBasis, recCcy, recRate, recIndex, notionalExchange, recNotional)
			);
		this->AddLeg(fixLeg, 1.0);

		std::shared_ptr<NxSwapLeg> floatLeg = 
			std::shared_ptr<NxSwapLeg>
			(
			new NitroX::NxSwapLeg(startDate, matCode, rollHolidays, rollRule, payFreq, payBasis, payCcy, payRate, payIndex, notionalExchange, payNotional)
			);
		this->AddLeg(floatLeg, -1.0);
	}

	NxSwap::NxSwap(const Date & startDate, const std::string & matCode, const std::string & rollHolidays, char rollRule, 
				  const std::string & recCcy, double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis, 
				  const std::string & payCcy, double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis, 
				  bool notionalExchange, double recNotional, double payNotional)
	{
		this->Init(startDate, matCode, rollHolidays, rollRule, 
				  recCcy, recRate, recIndex, recFreq, recBasis, 
				  payCcy, payRate, payIndex, payFreq, payBasis, 
				  notionalExchange, recNotional, payNotional
				  );
	}

	void NxSwap::Init(const Date & today, std::string bizzDaysRule, const std::string & startCode, const std::string & matCode, const std::string & rollHolidays, char rollRule, 
				  const std::string & recCcy, double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis, 
				  const std::string & payCcy, double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis, 
				  bool notionalExchange, double recNotional, double payNotional)
	{
		CheckNotional(recNotional, "receive leg notional");
		CheckNotional(payNotional, "pay leg notional");
		this->Init();
		std::shared_ptr<NxSwapLeg> fixLeg = 
			std::shared_ptr<NxSwapLeg>
			(
			new NitroX::NxSwapLeg(today, bizzDaysRule, startCode, matCode, rollHolidays, rollRule, recFreq, recBasis, recCcy, recRate, recIndex, notionalExchange, recNotional)
			);
		this->AddLeg(fixLeg, 1.0);

		std::shared_ptr<NxSwapLeg> floatLeg = 
			std::shared_ptr<NxSwapLeg>
			(
			new NitroX::NxSwapLeg(today, bizzDaysRule, startCode, matCode, rollHolidays, rollRule, payFreq, payBasis, payCcy, payRate, payIndex, notionalExchange, payNotional)
			);
		this->AddLeg(floatLeg, -1.0);
	}

	NxSwap::NxSwap(const Date & today, std::string bizzDaysRule, const std::string & startCode, const std::string & matCode, const std::string & rollHolidays, char rollRule, 
				  const std::string & recCcy, double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis, 
				  const std::string & payCcy, double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis, 
				  bool notionalExchange, double recNotional, double payNotional)
	{
		this->Init(today, bizzDaysRule, startCode, matCode, rollHolidays, rollRule, 
				  recCcy, recRate, recIndex, recFreq, recBasis, 
				  payCcy, payRate, payIndex, payFreq, payBasis, 
				  notionalExchange, recNotional, payNotional
				  );
	}

	namespace
	{
		// The two legs of a standard or cross-currency swap: receive +1, pay -1.
		NxSwap TwoLegs(const std::shared_ptr<NxSwapLeg> & rec, const std::shared_ptr<NxSwapLeg> & pay)
		{
			NxSwap swap;
			swap.AddLeg(rec, 1.0);
			swap.AddLeg(pay, -1.0);
			return swap;
		}
	}

	// Standard swaps: one currency, one notional.

	NxSwap NxSwap::Swap(const std::string & ccy, const Date & startDate, const Date & endDate, const std::string & rollHolidays, char rollRule,
				  double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis,
				  double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis,
				  bool notionalExchange, double notional)
	{
		CheckNotional(notional, "swap notional");
		return TwoLegs(
			std::make_shared<NxSwapLeg>(startDate, endDate, rollHolidays, rollRule, recFreq, recBasis, ccy, recRate, recIndex, notionalExchange, notional),
			std::make_shared<NxSwapLeg>(startDate, endDate, rollHolidays, rollRule, payFreq, payBasis, ccy, payRate, payIndex, notionalExchange, notional));
	}

	NxSwap NxSwap::Swap(const std::string & ccy, const Date & startDate, const std::string & matCode, const std::string & rollHolidays, char rollRule,
				  double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis,
				  double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis,
				  bool notionalExchange, double notional)
	{
		CheckNotional(notional, "swap notional");
		return TwoLegs(
			std::make_shared<NxSwapLeg>(startDate, matCode, rollHolidays, rollRule, recFreq, recBasis, ccy, recRate, recIndex, notionalExchange, notional),
			std::make_shared<NxSwapLeg>(startDate, matCode, rollHolidays, rollRule, payFreq, payBasis, ccy, payRate, payIndex, notionalExchange, notional));
	}

	NxSwap NxSwap::Swap(const std::string & ccy, const Date & today, std::string bizzDaysRule, const std::string & startCode, const std::string & matCode, const std::string & rollHolidays, char rollRule,
				  double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis,
				  double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis,
				  bool notionalExchange, double notional)
	{
		CheckNotional(notional, "swap notional");
		return TwoLegs(
			std::make_shared<NxSwapLeg>(today, bizzDaysRule, startCode, matCode, rollHolidays, rollRule, recFreq, recBasis, ccy, recRate, recIndex, notionalExchange, notional),
			std::make_shared<NxSwapLeg>(today, bizzDaysRule, startCode, matCode, rollHolidays, rollRule, payFreq, payBasis, ccy, payRate, payIndex, notionalExchange, notional));
	}

	// Cross-currency swaps: the two-currency constructors, checked
	// for two different currencies.

	NxSwap NxSwap::CrossCcy(const Date & startDate, const Date & endDate, const std::string & rollHolidays, char rollRule,
				  const std::string & recCcy, double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis,
				  const std::string & payCcy, double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis,
				  bool notionalExchange, double recNotional, double payNotional)
	{
		CheckCrossCcy(recCcy, recNotional, payCcy, payNotional);
		return NxSwap(startDate, endDate, rollHolidays, rollRule, recCcy, recRate, recIndex, recFreq, recBasis,
					  payCcy, payRate, payIndex, payFreq, payBasis, notionalExchange, recNotional, payNotional);
	}

	NxSwap NxSwap::CrossCcy(const Date & startDate, const std::string & matCode, const std::string & rollHolidays, char rollRule,
				  const std::string & recCcy, double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis,
				  const std::string & payCcy, double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis,
				  bool notionalExchange, double recNotional, double payNotional)
	{
		CheckCrossCcy(recCcy, recNotional, payCcy, payNotional);
		return NxSwap(startDate, matCode, rollHolidays, rollRule, recCcy, recRate, recIndex, recFreq, recBasis,
					  payCcy, payRate, payIndex, payFreq, payBasis, notionalExchange, recNotional, payNotional);
	}

	NxSwap NxSwap::CrossCcy(const Date & today, std::string bizzDaysRule, const std::string & startCode, const std::string & matCode, const std::string & rollHolidays, char rollRule,
				  const std::string & recCcy, double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis,
				  const std::string & payCcy, double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis,
				  bool notionalExchange, double recNotional, double payNotional)
	{
		CheckCrossCcy(recCcy, recNotional, payCcy, payNotional);
		return NxSwap(today, bizzDaysRule, startCode, matCode, rollHolidays, rollRule, recCcy, recRate, recIndex, recFreq, recBasis,
					  payCcy, payRate, payIndex, payFreq, payBasis, notionalExchange, recNotional, payNotional);
	}
}
