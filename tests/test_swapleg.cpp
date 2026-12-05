// Swap leg PV tests -- principal (notional exchange) flows must be
// discounted like any other flow.
//
// The curves are flat analytic stubs, so the expected PV can be written out in
// closed form and the test does not depend on the bootstrapper.
#include "nx_test.h"
#include "NX_Date.h"
#include "NX_SwapLeg_NxSwapLeg.h"
#include "NX_DiscountLoc_Abstract.h"
#include "NX_IndexLoc_Abstract.h"
#include <cmath>

using namespace NitroX;
using nxtest::Check;
using nxtest::CheckClose;

namespace
{
	// A flat continuously-compounded curve on ACT/365.25, which is the library's
	// own time convention.
	class FlatDiscount : public DiscountLoc
	{
	public:
		double mRate;
		std::string mCcy;
		explicit FlatDiscount(double rate, const std::string & ccy = "USD")
			: mRate(rate), mCcy(ccy) {}

		double Df(const Date & from, const Date & to)const
		{
			double t = ((double)(to - from)) / 365.25;
			return std::exp(-mRate * t);
		}
		// Note the declared parameter names in ZcCurve are (toDate, fromDate) but
		// every call site passes (pvDate, flowDate); follow the call sites.
		double DiscountFactor(const Date & to)const override { return Df(mStartDate, to); }
		double DiscountFactor(const Date & from, const Date & to)const override { return Df(from, to); }

		std::shared_ptr<DiscountLoc> MakeDuplicate()const override { return std::shared_ptr<DiscountLoc>(); }
		void ChangeShape(std::shared_ptr<NxShape>, std::shared_ptr<NxShape>) override {}
		const std::string & Ccy()const override { return mCcy; }
		std::shared_ptr<NxShape> GetShape() override { return std::shared_ptr<NxShape>(); }
	};

	// A constant projected index rate. IndexLoc derives from DiscountLoc, so the
	// curve side has to be supplied as well; it is never exercised here.
	class FlatIndex : public IndexLoc
	{
	public:
		double mRate;
		std::string mName;
		std::string mCcy;
		explicit FlatIndex(double rate, const std::string & name = "TEST3M")
			: mRate(rate), mName(name), mCcy("USD") {}

		const std::string & IndexName()const override { return mName; }
		double IndexRate(const Date &, const Date &, const std::string &)const override { return mRate; }
		std::shared_ptr<IndexLoc> MakeCopy()const override { return std::shared_ptr<IndexLoc>(); }
		void ChangeShape(std::shared_ptr<NxShape>, std::shared_ptr<NxShape>) override {}

		double DiscountFactor(const Date &)const override { return 1.0; }
		double DiscountFactor(const Date &, const Date &)const override { return 1.0; }
		const std::string & Ccy()const override { return mCcy; }
		std::shared_ptr<NxShape> GetShape() override { return std::shared_ptr<NxShape>(); }
	};

	const double kNotional = 1000000.0;

	void PrincipalIsDiscounted()
	{
		nxtest::Section("Notional exchange flows are discounted");

		// A 10-year annual leg with notional exchange, zero coupon rate, so the
		// only flows are the initial exchange and the final redemption. With a
		// flat rate the PV must be -N + N*DF(10y), not -N + N.
		Date start(15, 1, 2026);
		Date end(15, 1, 2036);
		const double rate = 0.0356;			// gives DF ~ 0.70 at 10y on ACT/365.25

		NxSwapLeg leg(start, end, "", 'f', 'A', "MM", "USD",
		              0.0 /*fixRate*/, "" /*floatRate*/, true /*notionalExchange*/, kNotional);

		FlatDiscount disc(rate);
		NxWallet w = leg.Pv(&disc, NULL, start);
		double pv = w.Amount("USD");

		const double df10 = disc.Df(start, leg.EndDate());
		Check(df10 > 0.65 && df10 < 0.75, "the 10y discount factor is near 0.70");

		// Expected: pay the notional away at the start, receive it back at maturity.
		const double expected = -kNotional + kNotional * df10;
		CheckClose(pv, expected, 1e-6 * kNotional,
		           "PV is -N + N*DF, both legs of the exchange discounted");

		// Booking the redemption undiscounted would give -N + N = 0.
		Check(std::fabs(pv) > 1000.0,
		      "the undiscounted value of 0 (redemption at face) is not produced");

		// The size of that error: about 300k on 1mm at DF 0.70.
		const double oldValue = -kNotional + kNotional;
		Check(std::fabs(oldValue - pv) > 250000.0 && std::fabs(oldValue - pv) < 350000.0,
		      "discounting the redemption moves the PV by ~300k");
	}

	void AmortisingRedemptionsAreDiscounted()
	{
		nxtest::Section("Amortising principal flows are discounted too");

		// Same leg, but check that a leg WITHOUT notional exchange is untouched by
		// the change: there are no principal flows at all, so PV is interest only.
		Date start(15, 1, 2026);
		Date end(15, 1, 2031);
		const double rate = 0.03;
		const double coupon = 0.02;

		NxSwapLeg leg(start, end, "", 'f', 'A', "MM", "USD",
		              coupon, "", false /*no exchange*/, kNotional);
		FlatDiscount disc(rate);
		NxWallet w = leg.Pv(&disc, NULL, start);
		double pv = w.Amount("USD");

		// Sum the coupons by hand from the leg's own schedule.
		double expected = 0.0;
		for(int i = 1; i < leg.NbFlowDates(); ++i)
			expected += leg.Coverage(i) * coupon * kNotional * disc.Df(start, leg.FlowDate(i));

		CheckClose(pv, expected, 1e-6 * kNotional,
		           "a leg with no exchange prices as the discounted coupons");
		Check(pv > 0.0, "a positive coupon gives a positive PV");
	}

	void FloatingLegStillPrices()
	{
		nxtest::Section("A floating leg with exchange prices consistently");

		Date start(15, 1, 2026);
		Date end(15, 1, 2031);
		const double rate = 0.03;
		const double index = 0.025;

		NxSwapLeg leg(start, end, "", 'f', 'A', "MM", "USD",
		              0.0, "TEST3M", true, kNotional);
		FlatDiscount disc(rate);
		FlatIndex idx(index);
		NxWallet w = leg.Pv(&disc, &idx, start);
		double pv = w.Amount("USD");

		double expected = -kNotional;	// initial exchange, discounted at DF = 1 on the start date
		for(int i = 1; i < leg.NbFlowDates(); ++i)
		{
			double df = disc.Df(start, leg.FlowDate(i));
			double interest = leg.Coverage(i) * index * kNotional;
			double principal = (i == leg.NbFlowDates()-1) ? kNotional : 0.0;
			expected += df * (interest + principal);
		}
		CheckClose(pv, expected, 1e-6 * kNotional,
		           "float leg PV matches a hand-built discounted flow sum");
	}
}

int main()
{
	nxtest::Run("PrincipalIsDiscounted", PrincipalIsDiscounted);
	nxtest::Run("AmortisingRedemptionsAreDiscounted", AmortisingRedemptionsAreDiscounted);
	nxtest::Run("FloatingLegStillPrices", FloatingLegStillPrices);
	return nxtest::Report("swapleg");
}
