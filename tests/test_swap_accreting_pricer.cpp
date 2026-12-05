// Two swap-layer behaviours: pricer type checks and accreting notionals.
//
// SetPricer: NxSwapLeg::SetPricer and NxSwap::SetPricer must check the result
// of the cast, not the existing pricer member. Every leg and swap is built
// with a default pricer, so checking the member would never refuse a pricer of
// the wrong type: the failed dynamic_pointer_cast would store a null, and the
// next PV would dereference it.
//
// SetAccreting: a leg's notional vector carries one entry per flow date, the
// entry at i being the notional of the period that STARTS at FlowDate(i). The
// last entry is therefore the notional after maturity, 0 by construction, and
// the step down to it is the final redemption. SetAccreting(rate) must not
// overwrite it, or an accreting leg with notional exchange loses its
// redemption; the schedule-copying overload must check its input sizes.
//
// The curve is a flat analytic stub, so every expected PV is written out by hand.
#include "nx_test.h"
#include "NX_Date.h"
#include "NX_SwapLeg_NxSwapLeg.h"
#include "NX_SwapLegPricer_NxSwapLegPricer.h"
#include "NX_Swap_NxSwap.h"
#include "NX_SwapPricer_NxSwapPricer.h"
#include "NX_DiscountLoc_Abstract.h"
#include <cmath>
#include <memory>
#include <vector>

using namespace NitroX;
using nxtest::Check;
using nxtest::CheckClose;
using nxtest::CheckNoThrow;
using nxtest::CheckThrows;

namespace
{
	/// A flat continuously-compounded curve on ACT/365.25.
	class FlatDiscount : public DiscountLoc
	{
	public:
		double mRate;
		std::string mCcy;
		explicit FlatDiscount(double rate) : mRate(rate), mCcy("USD") {}

		double Df(const Date & from, const Date & to)const
		{
			return std::exp(-mRate * ((double)(to - from)) / 365.25);
		}
		double DiscountFactor(const Date & to)const override { return Df(mStartDate, to); }
		double DiscountFactor(const Date & from, const Date & to)const override { return Df(from, to); }
		std::shared_ptr<DiscountLoc> MakeDuplicate()const override { return std::shared_ptr<DiscountLoc>(); }
		void ChangeShape(std::shared_ptr<NxShape>, std::shared_ptr<NxShape>) override {}
		const std::string & Ccy()const override { return mCcy; }
		std::shared_ptr<NxShape> GetShape() override { return std::shared_ptr<NxShape>(); }
	};

	const double kNotional = 1000000.0;
	const Date kStart(15, 1, 2026);
	const Date kEnd(15, 1, 2031);

	void LegRefusesForeignPricer()
	{
		nxtest::Section("NxSwapLeg::SetPricer refuses a pricer of another type");

		NxSwapLeg leg(kStart, kEnd, "", 'f', 'A', "MM", "USD", 0.02, "", false, kNotional);
		Check(leg.Pricer() != nullptr, "a leg starts with its default pricer");

		CheckThrows([&] { leg.SetPricer(std::make_shared<NxSwapPricer>()); },
					"cannot price NxSwapLeg", "a swap pricer is refused for a leg");
		Check(leg.Pricer() != nullptr, "and the refusal leaves the old pricer in place, not a null");

		CheckThrows([&] { leg.SetPricer(std::shared_ptr<InstrumentPricer>()); },
					"no pricer", "a null pricer is refused rather than dereferenced");

		const auto good = std::make_shared<NxSwapLegPricer>();
		CheckNoThrow([&] { leg.SetPricer(good); }, "a leg pricer is accepted");
		Check(leg.Pricer() == good, "and is the one stored");

		FlatDiscount disc(0.03);
		CheckNoThrow([&] { leg.Pv(&disc, NULL, kStart); }, "the leg still prices");
	}

	void SwapRefusesForeignPricer()
	{
		nxtest::Section("NxSwap::SetPricer refuses a pricer of another type");

		NxSwap swap("USD", kStart, kEnd, "", 'f', 0.02, 'A', "MM", "", 'A', "MM", false, kNotional);
		CheckThrows([&] { swap.SetPricer(std::make_shared<NxSwapLegPricer>()); },
					"cannot price NxSwap", "a leg pricer is refused for a swap");
		CheckThrows([&] { swap.SetPricer(std::shared_ptr<InstrumentPricer>()); },
					"no pricer", "a null pricer is refused rather than dereferenced");
		CheckNoThrow([&] { swap.SetPricer(std::make_shared<NxSwapPricer>()); },
					 "a swap pricer is accepted");
	}

	void AccretingKeepsRedemption()
	{
		nxtest::Section("SetAccreting keeps the final redemption");

		const double accr = 0.04;
		NxSwapLeg leg(kStart, kEnd, "", 'f', 'A', "MM", "USD", 0.0, "", true, kNotional);
		leg.SetAccreting(accr);

		const int n = leg.NbFlowDates();
		Check(n == 6, "a 5Y annual leg has six flow dates");
		CheckClose(leg.Notional(n - 1), 0.0, 1e-12, "the notional after maturity is still zero");
		for(int i = 1; i < n - 1; ++i)
			CheckClose(leg.Notional(i), leg.Notional(i - 1) * (1 + leg.Coverage(i) * accr),
					   1e-6, "period " + std::to_string(i) + " accretes from the one before");
		Check(leg.Notional(n - 2) > kNotional * 1.15, "the last period carries the accreted notional (about 1.17x)");

		// Zero coupon, exchange on: the flows are the initial payment, the
		// accretion steps (negative principal) and the redemption of the accreted
		// notional at maturity. Discounted, they are not zero.
		// Reason: the expected schedule is rebuilt from the accretion rule alone,
		// not read back from the leg -- the leg's own vector is what is under
		// test, so an expectation built from it would agree with any bug.
		FlatDiscount disc(0.03);
		std::vector<double> sched(n, 0.0);
		sched[0] = kNotional;
		for(int i = 1; i < n - 1; ++i)
			sched[i] = sched[i - 1] * (1 + leg.Coverage(i) * accr);
		double expected = -sched[0] * disc.Df(kStart, leg.FlowDate(0));
		for(int i = 1; i < n; ++i)
			expected += (sched[i - 1] - sched[i]) * disc.Df(kStart, leg.FlowDate(i));
		const double pv = leg.Pv(&disc, NULL, kStart).Amount("USD");
		CheckClose(pv, expected, 1e-6 * kNotional,
				   "PV redeems the full accreted notional at maturity");

		// The old code accreted the last entry too, so the maturity flow was
		// N(n-2) - N(n-2)(1 + c r): the redemption, about 0.84 x N at DF(5y),
		// went missing from the PV.
		Check(sched[n - 2] * disc.Df(kStart, leg.FlowDate(n - 1)) > 0.8 * kNotional,
			  "the redemption is worth most of the notional, so its loss is not a rounding matter");
	}

	void AccretingWithoutExchangeUnchanged()
	{
		nxtest::Section("Without exchange the redemption entry moves no number");

		// Interest at FlowDate(i) is on Notional(i-1), so the after-maturity
		// entry never reached a PV without exchange: this is the Bermudan's case.
		const double accr = 0.03, coupon = 0.025;
		NxSwapLeg leg(kStart, kEnd, "", 'f', 'A', "MM", "USD", coupon, "", false, kNotional);
		leg.SetAccreting(accr);
		FlatDiscount disc(0.03);
		double expected = 0.0;
		for(int i = 1; i < leg.NbFlowDates(); ++i)
			expected += leg.Coverage(i) * coupon * leg.Notional(i - 1) * disc.Df(kStart, leg.FlowDate(i));
		CheckClose(leg.Pv(&disc, NULL, kStart).Amount("USD"), expected, 1e-6 * kNotional,
				   "accreting coupons price as hand-summed");
	}

	void SwapAccretingCopiesSchedule()
	{
		nxtest::Section("NxSwap::SetAccreting maps the schedule onto the other leg");

		// Annual fixed leg, quarterly float leg: the float leg takes the fixed
		// leg's notional of the period it falls in, and ends at zero too.
		NxSwap swap("USD", kStart, kEnd, "", 'f', 0.02, 'A', "MM", "", 'Q', "MM", true, kNotional);
		swap.SetAccreting(0.04, 0);
		const auto fixed = swap.Leg(0);
		const auto flt = swap.Leg(1);
		const int nf = flt->NbFlowDates();
		Check(nf == 21, "the 5Y quarterly leg has 21 flow dates");
		CheckClose(flt->Notional(nf - 1), 0.0, 1e-12, "the other leg also ends at zero");
		CheckClose(flt->Notional(0), fixed->Notional(0), 1e-9, "it starts at the fixed leg's notional");
		CheckClose(flt->Notional(nf - 2), fixed->Notional(fixed->NbFlowDates() - 2), 1e-6,
				   "its last period carries the fixed leg's last notional");
	}

	void ScheduleCopyValidates()
	{
		nxtest::Section("SetAccreting(dates, notionals) checks its inputs");

		NxSwapLeg leg(kStart, kEnd, "", 'f', 'A', "MM", "USD", 0.02, "", true, kNotional);
		const std::vector<Date> dates = {kStart, Date(15, 1, 2028)};

		CheckThrows([&] { leg.SetAccreting(std::vector<Date>(), std::vector<double>()); },
					"empty", "an empty source schedule is refused");
		CheckThrows([&] { leg.SetAccreting(dates, std::vector<double>{kNotional}); },
					"2 dates", "two dates with one notional is refused");
		CheckNoThrow([&] { leg.SetAccreting(dates, std::vector<double>{kNotional, 2 * kNotional}); },
					 "a consistent schedule is accepted");
		CheckClose(leg.Notional(0), kNotional, 1e-9, "the first period takes the first notional");
		CheckClose(leg.Notional(3), 2 * kNotional, 1e-9, "a period after the step takes the second");
		CheckClose(leg.Notional(leg.NbFlowDates() - 1), 0.0, 1e-12, "and the leg still ends at zero");
	}
}

int main()
{
	nxtest::Run("LegRefusesForeignPricer", LegRefusesForeignPricer);
	nxtest::Run("SwapRefusesForeignPricer", SwapRefusesForeignPricer);
	nxtest::Run("AccretingKeepsRedemption", AccretingKeepsRedemption);
	nxtest::Run("AccretingWithoutExchangeUnchanged", AccretingWithoutExchangeUnchanged);
	nxtest::Run("SwapAccretingCopiesSchedule", SwapAccretingCopiesSchedule);
	nxtest::Run("ScheduleCopyValidates", ScheduleCopyValidates);
	return nxtest::Report("test_swap_accreting_pricer");
}
