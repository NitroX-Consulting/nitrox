#ifndef __NX_SWAP_NXSWAP_H__
#define __NX_SWAP_NXSWAP_H__

#include <string>
#include <memory>
#include <vector>

#include "NX_SwapPricer_NxSwapPricer.h"	//so it can be initialised with a default pricer

#include "NX_SwapLeg_NxSwapLeg.h"

namespace NitroX
{
	class NxSwapPricer;
	class NxSwap: public Instrument
	{
	private:
		std::shared_ptr<NxSwapPricer> pPricer;

		std::vector<std::shared_ptr<NxSwapLeg>> vLegs;
		std::vector<double> vCoefs;

		// Input checks, shared by the constructors and the factories:
		// a notional must be positive and finite; a
		// cross-currency swap needs two different currencies.
		static void CheckNotional(double notional, const std::string & which);
		static void CheckCrossCcy(const std::string & recCcy, double recNotional,
								  const std::string & payCcy, double payNotional);

		
	public:
		NxSwap();

		// Reason: a swap owns its legs. A shallow copy would share them, so
		// SetAccreting / SetFixRate on a copy would rewrite the original (and
		// any option or portfolio holding it). Copies clone every leg; the
		// pricer, which is stateless, is shared.
		NxSwap(const NxSwap & that);
		NxSwap & operator=(const NxSwap & that);
		NxSwap(NxSwap && that) = default;
		NxSwap & operator=(NxSwap && that) = default;

		// Comparison operators:

		bool operator==(const NxSwap& that)const;
		bool operator!=(const NxSwap& that)const;
		bool operator<(const NxSwap& that)const;

		// mandatory implementation of pure virtual functions inherited from Instrument
		std::string InstrumentType()const;
		void SetPricer(std::shared_ptr<InstrumentPricer>);

		// mandatory implementation of pure virtual functions inherited from Swap

		int NbLegs()const;
		// Read access through a const swap gives a const leg: it can no longer
		// be used to mutate a swap the caller only holds as const.
		std::shared_ptr<const NxSwapLeg> Leg(const int & i)const;
		std::shared_ptr<NxSwapLeg> Leg(const int & i);
		char Frequency(const int & leg=0)const;				// frequency of the swap leg coupons.
		const std::string & Basis(const int & leg=0)const;	// basis of the swap leg rate.
		const std::string & IndexName(const int & leg=0)const;	// basis of the swap leg rate.
		const Date& StartDate(const int & leg=0)const;
		const Date& EndDate(const int & leg=0)const;

		const double & Coef(const int & i)const;

		double CalcFixRate(const IndexGlob &, const int & legIndex, const Date & pvDt, double targetPv =0.0)const;
		double CalcPv(const IndexGlob &,  const Date & dt)const;
		NxWallet Pv(const IndexGlob &,  const Date & pvDt)const;

		// functions specific to NxSwap implementation :

		// for initialisation with only one currency (vanilla swaps) :
		void AddLeg(std::shared_ptr<NxSwapLeg> leg, double coef);
		void SetAccreting(const double & accretingRate, const int & leg=0);
		double GetNotional(const Date & dt, int leg=0)const;	// notional of the period running on dt; on a flow date, the period starting there; 0 after maturity

		void Init();

		void Init(const std::string & ccy, const Date & startDate, const Date & endDate, const std::string & rollHolidays, char rollRule, 
				  double fixRate, char fixFreq, const std::string & fixBasis, 
				  const std::string & floatIndex, char floatFreq, const std::string & floatBasis,
				  bool notionalExchange=false, double notional=1.0);

		NxSwap(const std::string & ccy, const Date & startDate, const Date & endDate, const std::string & rollHolidays, char rollRule, 
				  double fixRate, char fixFreq, const std::string & fixBasis, 
				  const std::string & floatIndex, char floatFreq, const std::string & floatBasis,
				  bool notionalExchange=false, double notional=1.0);

		void Init(const std::string & ccy, const Date & startDate, const std::string & matCode, const std::string & rollHolidays, char rollRule, 
				  double fixRate, char fixFreq, const std::string & fixBasis, 
				  const std::string & floatIndex, char floatFreq, const std::string & floatBasis,
				  bool notionalExchange=false, double notional=1.0);

		NxSwap(const std::string & ccy, const Date & startDate, const std::string & matCode, const std::string & rollHolidays, char rollRule, 
				  double fixRate, char fixFreq, const std::string & fixBasis, 
				  const std::string & floatIndex, char floatFreq, const std::string & floatBasis,
				  bool notionalExchange=false, double notional=1.0);

		void Init(const std::string & ccy, const Date & today, std::string bizzDaysRule, const std::string & startCode, const std::string & matCode, const std::string & rollHolidays, char rollRule, 
				  double fixRate, char fixFreq, const std::string & fixBasis, 
				  const std::string & floatIndex, char floatFreq, const std::string & floatBasis,
				  bool notionalExchange=false, double notional=1.0);

		NxSwap(const std::string & ccy, const Date & today, std::string bizzDaysRule, const std::string & startCode, const std::string & matCode, const std::string & rollHolidays, char rollRule, 
				  double fixRate, char fixFreq, const std::string & fixBasis, 
				  const std::string & floatIndex, char floatFreq, const std::string & floatBasis,
				  bool notionalExchange=false, double notional=1.0);


		// Standard swaps: two legs in ONE currency, one notional.
		// Each leg is fixed (index "") at its rate, or floating on its index
		// with the rate as margin: fixed/float, float/float basis, fixed/fixed.
		// Receive leg = leg 0 (coef +1), pay leg = leg 1 (coef -1). The notional
		// must be positive and finite.
		static NxSwap Swap(const std::string & ccy, const Date & startDate, const Date & endDate, const std::string & rollHolidays, char rollRule,
				  double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis,
				  double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis,
				  bool notionalExchange=false, double notional=1.0);
		static NxSwap Swap(const std::string & ccy, const Date & startDate, const std::string & matCode, const std::string & rollHolidays, char rollRule,
				  double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis,
				  double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis,
				  bool notionalExchange=false, double notional=1.0);
		static NxSwap Swap(const std::string & ccy, const Date & today, std::string bizzDaysRule, const std::string & startCode, const std::string & matCode, const std::string & rollHolidays, char rollRule,
				  double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis,
				  double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis,
				  bool notionalExchange=false, double notional=1.0);

		// Cross-currency swaps: two DIFFERENT currencies, one notional
		// each, notional exchange on by default. A single currency is refused
		// (use Swap).
		static NxSwap CrossCcy(const Date & startDate, const Date & endDate, const std::string & rollHolidays, char rollRule,
				  const std::string & recCcy, double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis,
				  const std::string & payCcy, double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis,
				  bool notionalExchange=true, double recNotional=1.0, double payNotional=1.0);
		static NxSwap CrossCcy(const Date & startDate, const std::string & matCode, const std::string & rollHolidays, char rollRule,
				  const std::string & recCcy, double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis,
				  const std::string & payCcy, double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis,
				  bool notionalExchange=true, double recNotional=1.0, double payNotional=1.0);
		static NxSwap CrossCcy(const Date & today, std::string bizzDaysRule, const std::string & startCode, const std::string & matCode, const std::string & rollHolidays, char rollRule,
				  const std::string & recCcy, double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis,
				  const std::string & payCcy, double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis,
				  bool notionalExchange=true, double recNotional=1.0, double payNotional=1.0);

		// The general two-leg initialisation: any currencies, one notional per
		// currency -- recNotional in recCcy for the receive leg, payNotional in
		// payCcy for the pay leg, each positive and finite. Reason: code whose
		// currencies come from parameters builds through these (a swaption's
		// or capfloor's underlying, where a quanto has two currencies and a
		// vanilla one; the Bermudan calibration swaps). New code should use
		// NxSwap::Swap or NxSwap::CrossCcy.

		void Init(const Date & startDate, const Date & endDate, const std::string & rollHolidays, char rollRule, 
				  const std::string & recCcy, double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis, 
				  const std::string & payCcy, double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis, 
				  bool notionalExchange=false, double recNotional=1.0, double payNotional=1.0);

		NxSwap(const Date & startDate, const Date & endDate, const std::string & rollHolidays, char rollRule, 
				  const std::string & recCcy, double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis, 
				  const std::string & payCcy, double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis, 
				  bool notionalExchange=false, double recNotional=1.0, double payNotional=1.0);

		void Init(const Date & startDate, const std::string & matCode, const std::string & rollHolidays, char rollRule, 
				  const std::string & recCcy, double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis, 
				  const std::string & payCcy, double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis, 
				  bool notionalExchange=false, double recNotional=1.0, double payNotional=1.0);

		NxSwap(const Date & startDate, const std::string & matCode, const std::string & rollHolidays, char rollRule, 
				  const std::string & recCcy, double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis, 
				  const std::string & payCcy, double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis, 
				  bool notionalExchange=false, double recNotional=1.0, double payNotional=1.0);

		void Init(const Date & today, std::string bizzDaysRule, const std::string & startCode, const std::string & matCode, const std::string & rollHolidays, char rollRule, 
				  const std::string & recCcy, double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis, 
				  const std::string & payCcy, double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis, 
				  bool notionalExchange=false, double recNotional=1.0, double payNotional=1.0);

		NxSwap(const Date & today, std::string bizzDaysRule, const std::string & startCode, const std::string & matCode, const std::string & rollHolidays, char rollRule, 
				  const std::string & recCcy, double recRate, const std::string & recIndex, char recFreq, const std::string & recBasis, 
				  const std::string & payCcy, double payRate, const std::string & payIndex, char payFreq, const std::string & payBasis, 
				  bool notionalExchange=false, double recNotional=1.0, double payNotional=1.0);

	};
}

#endif /* __NX_SWAP_NXSWAP_H__ */