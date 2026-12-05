#ifndef __NX_SWAPLEG_NXSWAPLEG_H__
#define __NX_SWAPLEG_NXSWAPLEG_H__

#include <string>
#include <memory>
#include <vector>

#include "NX_Instrument_Abstract.h"

#include "NX_SwapLegPricer_NxSwapLegPricer.h"	//so it can be initialised with a default pricer

#include "NX_Schedule.h"

namespace NitroX
{
	class NxSwapLegPricer;

	// One cash flow of a leg that is still to be paid, as NxSwapLeg::Flows
	// generates it. Every leg valuation (Pv, NxSwapLegPricer::CalcPv,
	// CalcCancellation, CalcSensi) is a sum over these rows, so they all agree.
	struct NxLegFlow
	{
		Date date;			// payment date, FlowDate(period)
		int period;			// 0: the initial notional exchange; i >= 1: the period FlowDate(i-1) -> FlowDate(i)
		double notional;	// notional the interest accrues on: Notional(i-1); 0 for period 0
		double coverage;	// Coverage(period)
		double floatRate;	// index rate over the period; 0 for period 0 or a leg with no index
		double interest;	// coverage * (coupon rate + float rate) * notional; 0 for period 0
		double principal;	// notional exchanged on the date: -Notional(0) at period 0,
							// Notional(i-1) - Notional(i) after; 0 without notional exchange
	};

	class NxSwapLeg: public Instrument, public Schedule
	{
	private:
		std::shared_ptr<NxSwapLegPricer> pPricer;

		std::string mCcy;
		
		double mFixRate;
		std::string mFloatRate;
		bool mNotionalExchange;

		std::vector<double> vNotional;	//a notional per date, so amortising swaps are possible
		
	public:
		NxSwapLeg();
		
		// Comparison operators:

		bool operator==(const NxSwapLeg& that)const;
		bool operator!=(const NxSwapLeg& that)const;
		bool operator<(const NxSwapLeg& that)const;

		// mandatory implementation of pure virtual functions inherited from Instrument
		std::string InstrumentType()const;
		void SetPricer(std::shared_ptr<InstrumentPricer>);
		NxWallet Pv(const DiscountLoc * discLoc, const IndexLoc * indexLoc,  const Date & pvDt)const;

		// mandatory implementation of pure virtual functions inherited from SwapLeg

		const std::string & Ccy()const;	// currency of the swap leg coupon payments.
		char Frequency()const;			// frequency of the swap leg coupons.
		const std::string & Basis()const;	// basis of the swap leg rate.
		const double & FixRate()const;
		double CouponFixRate()const;	// FixRate() as the simple rate a coupon multiplies by Coverage(i); differs only for a zero-coupon ("Z") leg.
		const std::string & IndexName()const;
		const Date & StartDate()const;
		const Date & EndDate()const;
		bool NotionalExchange()const;	// typicaly true in the case of a swap leg of a cross currency swap, false for a single currency vanilla swap.


		int NbFlowDates()const;
		const double & Notional(const int & i)const;
		const Date & FlowDate(const int & i)const;
		const double & Coverage(const int & i)const;
		
		std::shared_ptr<NxSwapLegPricer> Pricer()const;

		// The leg's flows still to be paid at cutOff: the initial-exchange row
		// if cutOff <= FlowDate(0), then every period paying on or after cutOff,
		// the running one at full coverage. couponRate is the simple rate the
		// coupons pay (CouponFixRate(), or 0 for the floating side alone);
		// indexLoc may be NULL for a leg with no index. The one flow generator
		// all leg valuations sum over.
		std::vector<NxLegFlow> Flows(const Date & cutOff, const IndexLoc * indexLoc, double couponRate)const;

		// The leg's projection curve in indexGlob: the index by its name, or else
		// by its name plus the fixing tenor of the leg's frequency ("EURIBOR" ->
		// "EURIBOR6"). Null for a leg with no index (a fixed leg). Throws if
		// neither name is in indexGlob.
		std::shared_ptr<IndexLoc> ResolveIndexLoc(const IndexGlob & indexGlob)const;

		double CalcSensi(const IndexGlob &,  const Date & dt)const;
		double CalcSensi(const DiscountLoc * discLoc,  const Date & dt, const double inflaRate = -100.0)const;
		
		double CalcSensiIrr(const double & irr, const std::string & irrBasis)const;

		double CalcPv(const IndexGlob &,  const Date & dt)const;
		double CalcPv(const DiscountLoc * discLoc, const IndexLoc * indexLoc,  const Date & dt)const;

		double CalcFixRate(const IndexGlob &, double targetPv,  const Date & pvDt)const;
		double CalcFixRate(const DiscountLoc * discLoc, const IndexLoc * indexLoc, double targetPv,  const Date & pvDt)const;

		void SetFixRate(double fixRate);

		//
		void Init();
		void Init(const Date & startDate, const Date & endDate, const std::string & rollHolidays, char rollRule, char frequency, const std::string & basis, 
				  const std::string & ccy, double fixRate=0.0, std::string floatRate="", bool notionalExchange=false, double notional=1.0);
		
		NxSwapLeg(const Date & startDate, const Date & endDate, const std::string & rollHolidays, char rollRule, char frequency, const std::string & basis, 
				  const std::string & ccy, double fixRate=0.0, std::string floatRate="", bool notionalExchange=false, double notional=1.0);

		void Init(const Date & startDate, const std::string & matCode, const std::string & rollHolidays, char rollRule, char frequency, const std::string & basis,
				  const std::string & ccy, double fixRate=0.0, std::string floatRate="", bool notionalExchange=false, double notional=1.0);
		
		NxSwapLeg(const Date & startDate, const std::string & matCode, const std::string & rollHolidays, char rollRule, char frequency, const std::string & basis,
				  const std::string & ccy, double fixRate=0.0, std::string floatRate="", bool notionalExchange=false, double notional=1.0);

		void Init(const Date & tradeDate, std::string bizzDaysRule, const std::string & matCode, const std::string & rollHolidays, char rollRule, char frequency, const std::string & basis,
			const std::string & ccy, double fixRate=0.0, std::string floatRate="", bool notionalExchange=false, double notional=1.0);

		NxSwapLeg(const Date & tradeDate, std::string bizzDaysRule, const std::string & matCode, const std::string & rollHolidays, char rollRule, char frequency, const std::string & basis,
			const std::string & ccy, double fixRate=0.0, std::string floatRate="", bool notionalExchange=false, double notional=1.0);

		void Init(const Date & today, std::string bizzDaysRule, const std::string & startCode,  const std::string & matCode, const std::string & rollHolidays, char rollRule, char frequency, const std::string & basis,
			const std::string & ccy, double fixRate=0.0, std::string floatRate="", bool notionalExchange=false, double notional=1.0);

		NxSwapLeg(const Date & today, std::string bizzDaysRule, const std::string & startCode,  const std::string & matCode, const std::string & rollHolidays, char rollRule, char frequency, const std::string & basis,
			const std::string & ccy, double fixRate=0.0, std::string floatRate="", bool notionalExchange=false, double notional=1.0);
		
		const std::vector<double> & SetAccreting(const double & accretingRate);
		void SetAccreting(const std::vector<Date> & sourceFlowDates, const std::vector<double> & sourceNotionals);
	};
}


#endif /* __NX_SWAPLEG_NXSWAPLEG_H__ */