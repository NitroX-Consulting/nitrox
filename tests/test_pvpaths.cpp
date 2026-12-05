// A leg's PV can be reached by several paths. Do they agree?
//
// NxSwapLeg::Pv, NxSwapLeg::CalcPv, NxSwapLegPricer::CalcPv,
// NxSwapLegPricer::CalcCancellation and CalcSensi all sum over one flow
// generator, NxSwapLeg::Flows; what differs is only the cut-off date each
// passes it (the pricer and CalcSensi cut at the curve date, Pv and the
// cancellation at the date they are given), and
// CurveStartApartFromPricingDate pins that.
//
// The curves are flat analytic stubs, as in test_swapleg.cpp, so every expected
// value is closed-form and none of this depends on the bootstrapper.
#include "nx_test.h"
#include "NX_Error.h"

#include "NX_Date.h"
#include "NX_SwapLeg_NxSwapLeg.h"
#include "NX_SwapLegPricer_NxSwapLegPricer.h"
#include "NX_DiscountLoc_Abstract.h"
#include "NX_IndexLoc_Abstract.h"
#include "NX_IndexGlob_Abstract.h"

#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace NitroX;
using namespace nxtest;

namespace
{
	// Flat continuously-compounded curve on ACT/365.25, the library's own time
	// convention. Mirrors the stub in test_swapleg.cpp deliberately: two tests
	// disagreeing because their stubs disagree would be worthless.
	class FlatDiscount : public DiscountLoc
	{
	public:
		double mRate;
		std::string mCcy;

		// The start date MUST be set. NxSwapLegPricer::CalcPv cuts its flow loop
		// off at discLoc->StartDate() rather than at the pricing date it is
		// handed, so a curve whose start date was never set would turn a
		// missing call into a plausible number rather than an error. That the
		// cut-off comes from the curve and not from dt is the one remaining
		// difference between the PV paths.
		FlatDiscount(double rate, const Date & start, const std::string & ccy = "EUR")
			: mRate(rate), mCcy(ccy) { this->Init(start); }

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

	class FlatIndex : public IndexLoc
	{
	public:
		double mRate;
		std::string mName;
		std::string mCcy;
		explicit FlatIndex(double rate, const std::string & name = "TEST6M")
			: mRate(rate), mName(name), mCcy("EUR") {}

		const std::string & IndexName()const override { return mName; }
		double IndexRate(const Date &, const Date &, const std::string &)const override { return mRate; }
		std::shared_ptr<IndexLoc> MakeCopy()const override { return std::shared_ptr<IndexLoc>(); }
		void ChangeShape(std::shared_ptr<NxShape>, std::shared_ptr<NxShape>) override {}

		double DiscountFactor(const Date &)const override { return 1.0; }
		double DiscountFactor(const Date &, const Date &)const override { return 1.0; }
		const std::string & Ccy()const override { return mCcy; }
		std::shared_ptr<NxShape> GetShape() override { return std::shared_ptr<NxShape>(); }
	};

	// A curve set holding one discount curve and indices by exact name, and
	// throwing as the real one does (a std::string) for a name it lacks.
	class StubGlob : public IndexGlob
	{
	public:
		std::shared_ptr<DiscountLoc> mDisc;
		std::map<std::string, std::shared_ptr<IndexLoc> > mIndices;

		std::shared_ptr<IndexLoc> GetIndexLoc(const std::string &, const std::string & name)const override
		{
			std::map<std::string, std::shared_ptr<IndexLoc> >::const_iterator it = mIndices.find(name);
			if(it == mIndices.end())throw NitroX::Error("no index " + name);
			return it->second;
		}
		std::shared_ptr<DiscountLoc> GetDiscountLoc(const std::string &)const override { return mDisc; }

		std::string InputType()const override { return "StubGlob"; }
		std::shared_ptr<IndexGlob> MakeCopy()const override { return std::shared_ptr<IndexGlob>(); }
		void ChangeShape(std::shared_ptr<NxShape>, std::shared_ptr<NxShape>) override {}
		void AddCcyIndexes(std::shared_ptr<CcyIndexes>) override {}
		std::shared_ptr<CcyIndexes> GetCcyIndexes(const std::string &)const override { return std::shared_ptr<CcyIndexes>(); }
		double IndexRate(const Date &, const Date &, const std::string &, const std::string &, const std::string &)const override { return 0.0; }
		double DiscountFactor(const Date &, const std::string &)const override { return 1.0; }
		double DiscountFactor(const Date &, const Date &, const std::string &)const override { return 1.0; }
	};

	const double kNotional = 10000000.0;	// 10mm, so a 1e-9 relative gap is a cent

	// One leg description, priced four ways.
	struct Paths
	{
		double legPv;			// NxSwapLeg::Pv      -> NxWallet
		double legCalcPv;		// NxSwapLeg::CalcPv
		double pricerCalcPv;	// NxSwapLegPricer::CalcPv
		double cancelTotPv;		// NxSwapLegPricer::CalcCancellation -> totPv
		double cancelFlowSum;	// ... and the sum of its own per-flow pv column
	};

	Paths PriceEveryWay(const NxSwapLeg & leg, const DiscountLoc * disc,
	                    const IndexLoc * idx, const Date & pvDt)
	{
		Paths p;
		NxWallet w = leg.Pv(disc, idx, pvDt);
		p.legPv = w.Amount(leg.Ccy());
		p.legCalcPv = leg.CalcPv(disc, idx, pvDt);

		NxSwapLegPricer pricer;
		p.pricerCalcPv = pricer.CalcPv(leg, disc, idx, pvDt);

		NxSwapLegCancelRes c = NxSwapLegPricer::CalcCancellation(leg, disc, idx, pvDt);
		p.cancelTotPv = c.totPv;
		p.cancelFlowSum = 0.0;
		for(size_t i = 0; i < c.pv.size(); ++i) p.cancelFlowSum += c.pv[i];
		return p;
	}

	// Compare the four, reporting the spread in cash rather than as a ratio: a
	// relative tolerance on a PV that happens to be near zero says nothing.
	void ExpectAgreement(const Paths & p, const char* label, double tolCash)
	{
		std::printf("     %-34s Pv %+.6f  CalcPv %+.6f  pricer %+.6f  cancel %+.6f\n",
					label, p.legPv, p.legCalcPv, p.pricerCalcPv, p.cancelTotPv);

		char buf[240];
		std::snprintf(buf, sizeof buf, "%s: CalcPv agrees with Pv (%.6f)", label, p.legCalcPv - p.legPv);
		Check(std::fabs(p.legCalcPv - p.legPv) <= tolCash, buf);

		std::snprintf(buf, sizeof buf, "%s: the pricer agrees with the leg (%.6f)", label, p.pricerCalcPv - p.legPv);
		Check(std::fabs(p.pricerCalcPv - p.legPv) <= tolCash, buf);

		std::snprintf(buf, sizeof buf, "%s: the cancellation table totals to the same PV (%.6f)",
					  label, p.cancelTotPv - p.legPv);
		Check(std::fabs(p.cancelTotPv - p.legPv) <= tolCash, buf);

		// Internal consistency of the table itself: its total must be the sum
		// of the column it prints. A user reads both.
		std::snprintf(buf, sizeof buf, "%s: the table's total equals the sum of its own rows (%.6f)",
					  label, p.cancelFlowSum - p.cancelTotPv);
		Check(std::fabs(p.cancelFlowSum - p.cancelTotPv) <= tolCash, buf);
	}

	const double kTolCash = 1e-6 * kNotional * 1e-3;	// 1e-9 relative on 10mm = 0.01

	// ---------------------------------------------------------------------
	void VanillaFixedLeg()
	{
		Section("A plain fixed leg prices the same four ways");

		Date start(15, 1, 2026), end(15, 1, 2036);
		NxSwapLeg leg(start, end, "EUR", 'm', 'A', "BB", "EUR",
		              0.03, "", false, kNotional);
		FlatDiscount disc(0.025, start);
		ExpectAgreement(PriceEveryWay(leg, &disc, NULL, start), "fixed 10y", kTolCash);
	}

	void FloatingLegWithExchange()
	{
		Section("A floating leg with notional exchange (principal flows discounted)");

		Date start(15, 1, 2026), end(15, 1, 2036);
		NxSwapLeg leg(start, end, "EUR", 'm', 'S', "MM", "EUR",
		              0.0, "TEST6M", true, kNotional);
		FlatDiscount disc(0.025, start);
		FlatIndex idx(0.022);
		ExpectAgreement(PriceEveryWay(leg, &disc, &idx, start), "float 10y + exchange", kTolCash);
	}

	void SeasonedLeg()
	{
		Section("A seasoned leg -- priced inside a coupon period");

		// The cut-off date is where the paths can differ, and it only bites
		// when the pricing date sits strictly inside a period rather than on a
		// flow date.
		Date start(15, 1, 2024), end(15, 1, 2034);
		Date pvDt(20, 4, 2026);		// mid-period, two years in

		NxSwapLeg leg(start, end, "EUR", 'm', 'S', "MM", "EUR",
		              0.03, "TEST6M", false, kNotional);
		FlatDiscount disc(0.025, pvDt);
		FlatIndex idx(0.022);
		ExpectAgreement(PriceEveryWay(leg, &disc, &idx, pvDt), "seasoned mid-period", kTolCash);
	}

	void AmortisingSeasonedWithExchange()
	{
		Section("The hardest case: seasoned, amortising, with notional exchange");

		// Every way the paths could diverge at once -- cut-off date, principal discounting,
		// seasoned handling and the discount curve. If the four paths agree
		// anywhere they should agree here, and if they do not, this is the case
		// that says so.
		Date start(15, 1, 2024), end(15, 1, 2034);
		Date pvDt(20, 4, 2026);

		NxSwapLeg leg(start, end, "EUR", 'm', 'S', "MM", "EUR",
		              0.03, "TEST6M", true, kNotional);

		// Amortise linearly down to zero across the remaining flows.
		const int n = leg.NbFlowDates();
		std::vector<Date> dates;
		std::vector<double> notionals;
		for(int i = 0; i < n; ++i)
		{
			dates.push_back(leg.FlowDate(i));
			notionals.push_back(kNotional * (double)(n - i) / (double)n);
		}
		leg.SetAccreting(dates, notionals);

		FlatDiscount disc(0.025, pvDt);
		FlatIndex idx(0.022);
		ExpectAgreement(PriceEveryWay(leg, &disc, &idx, pvDt), "seasoned amortising + exchange", kTolCash);
	}

	void NegativeRatesDoNotSplitThePaths()
	{
		Section("Negative rates do not split the four paths");

		Date start(15, 1, 2026), end(15, 1, 2036);
		NxSwapLeg leg(start, end, "EUR", 'm', 'S', "MM", "EUR",
		              -0.004, "TEST6M", true, kNotional);
		FlatDiscount disc(-0.005, start);
		FlatIndex idx(-0.0045);
		ExpectAgreement(PriceEveryWay(leg, &disc, &idx, start), "negative rates", kTolCash);
	}

	// The cut-off divergence, pinned. The pricer (and so par rate and PV01)
	// cuts its flows at the curve's start date; NxSwapLeg::Pv and the
	// cancellation cut at the pricing date they are handed. Every case above
	// has the two equal, where this cannot show. Here a coupon date (15 Jul)
	// falls strictly between them: Pv treats that flow as paid, the pricer
	// still values it, and the gap must be exactly that one flow, discounted.
	void CurveStartApartFromPricingDate()
	{
		Section("Curve start date != pricing date (the cut-off divergence)");

		Date start(15, 1, 2024), end(15, 1, 2034);
		Date curveStart(20,  4, 2026);	// where the curve begins
		Date pvDt      (20,  8, 2026);	// past the 15 Jul 2026 coupon

		NxSwapLeg leg(start, end, "EUR", 'm', 'S', "MM", "EUR",
		              0.03, "TEST6M", true, kNotional);
		FlatDiscount disc(0.025, curveStart);
		FlatIndex idx(0.022);

		Paths p = PriceEveryWay(leg, &disc, &idx, pvDt);
		std::printf("     %-34s Pv %+.6f  CalcPv %+.6f  pricer %+.6f  cancel %+.6f\n",
					"curve start != pv date", p.legPv, p.legCalcPv, p.pricerCalcPv, p.cancelTotPv);

		// The flows the two cut-offs disagree on: paying in [curveStart, pvDt).
		const std::vector<NxLegFlow> fromCurve = leg.Flows(curveStart, &idx, leg.CouponFixRate());
		const std::vector<NxLegFlow> fromPv    = leg.Flows(pvDt, &idx, leg.CouponFixRate());
		Check(fromCurve.size() == fromPv.size() + 1, "exactly one flow falls between the curve start and the pv date");
		const NxLegFlow & between = fromCurve.front();
		Check(between.date == Date(15, 7, 2026), "it is the 15 Jul 2026 coupon");
		const double gap = disc.Df(pvDt, between.date) * (between.interest + between.principal);

		CheckClose(p.pricerCalcPv - p.legPv, gap, kTolCash,
				   "the pricer minus Pv is exactly the flow paid between the curve date and the pv date");
		CheckClose(p.legCalcPv, p.pricerCalcPv, kTolCash, "NxSwapLeg::CalcPv is the pricer");
		CheckClose(p.cancelTotPv, p.legPv, kTolCash, "the cancellation cuts where Pv does");
	}

	void ForwardStartingLegWithExchange()
	{
		Section("A leg that has not started: the initial exchange row");

		// The one path none of the cases above reaches: the pricing date before
		// the leg's start, so the initial exchange (row 0) is still to come.
		Date start(15, 1, 2026), end(15, 1, 2036);
		Date pvDt(2, 1, 2026);
		NxSwapLeg leg(start, end, "EUR", 'm', 'Q', "MM", "EUR",
		              0.031, "TEST6M", true, kNotional);
		FlatDiscount disc(0.025, pvDt);
		FlatIndex idx(0.022);
		ExpectAgreement(PriceEveryWay(leg, &disc, &idx, pvDt), "forward start + exchange", kTolCash);

		NxSwapLegCancelRes c = NxSwapLegPricer::CalcCancellation(leg, &disc, &idx, pvDt);
		Check(!c.pv.empty() && c.flowDates[0] == start, "the table opens on the initial exchange");
		CheckClose(c.expPrincipal[0], -kNotional, 1e-9, "the exchange row pays the notional away");
		// It used to print a zero discount factor beside a discounted pv.
		CheckClose(c.df[0], disc.Df(pvDt, start), 1e-15, "the exchange row shows the discount factor its pv uses");
		CheckClose(c.pv[0], c.df[0] * c.expPrincipal[0], kTolCash, "row 0: pv = principal * df");
	}

	void FlowsGenerator()
	{
		Section("NxSwapLeg::Flows, the one generator");

		Date start(15, 1, 2024), end(15, 1, 2034);
		NxSwapLeg leg(start, end, "EUR", 'm', 'S', "MM", "EUR",
		              0.03, "TEST6M", true, kNotional);
		FlatIndex idx(0.022);
		const int n = leg.NbFlowDates();

		// Expected use: mid-period, the running period comes first at full coverage.
		std::vector<NxLegFlow> f = leg.Flows(Date(20, 4, 2026), &idx, 0.03);
		Check(!f.empty() && f.front().period > 0, "a seasoned leg has no exchange row");
		Check(f.front().date == Date(15, 7, 2026), "the running period is the first flow");
		Check((int)f.size() == n - f.front().period, "every later period follows it");
		CheckClose(f.front().interest, f.front().coverage * (0.03 + 0.022) * kNotional, 1e-6,
				   "interest = coverage * (coupon + float) * notional");
		CheckClose(f.back().principal, kNotional, 1e-6, "the last flow returns the notional");

		// Edge: on the start date the exchange row leads and every period follows.
		f = leg.Flows(start, NULL, 0.0);
		Check((int)f.size() == n && f.front().period == 0, "on the start date: the exchange row, then every period");
		Check(f[1].floatRate == 0.0, "no index, no float rate");

		// Edge: after the last payment there is nothing left. (15 Jan 2034 is a
		// Sunday, so the last payment rolls to Monday 16 Jan: test past that.)
		Check(leg.Flows(Date(1, 2, 2034), &idx, 0.03).empty(), "after maturity: no flows");
		Check(leg.Flows(leg.FlowDate(n - 1), &idx, 0.03).size() == 1, "on the last payment date: that payment alone");

		// Failure case: a leg with no schedule generates nothing rather than reading past it.
		NxSwapLeg empty;
		Check(empty.NbFlowDates() == 0 && empty.Flows(start, &idx, 0.03).empty(), "an empty leg: no flows");
	}

	// CalcSensi's annuity must cover the same periods as the PV. If it
	// excluded the running period while the PV includes it, a seasoned PV01
	// would be understated and the par rate biased. That is checkable -- build
	// the annuity both ways and see which one CalcSensi matches.
	void SeasonedAnnuityIncludesOrExcludesTheRunningPeriod()
	{
		Section("Does the annuity include the period we are inside?");

		Date start(15, 1, 2024), end(15, 1, 2034);
		Date pvDt(20, 4, 2026);			// strictly inside a semi-annual period

		NxSwapLeg leg(start, end, "EUR", 'm', 'S', "MM", "EUR",
		              0.03, "", false, kNotional);
		FlatDiscount disc(0.025, pvDt);

		const double sensi = leg.CalcSensi(&disc, pvDt);

		// Hand-build the annuity from the leg's own schedule, both ways.
		double withRunning = 0.0, withoutRunning = 0.0;
		int runningIdx = -1;
		for(int i = 1; i < leg.NbFlowDates(); ++i)
		{
			// Notional(i-1): a period carries the notional at its start (vNotional
			// is zero at the last date). Notional(i) would drop the final coupon
			// from both hand-built annuities and make the comparison misleading.
			const double term = leg.Coverage(i) * leg.Notional(i-1) * disc.Df(pvDt, leg.FlowDate(i));
			const bool periodStarted = (leg.FlowDate(i-1) < pvDt);
			const bool periodRunning = periodStarted && (pvDt < leg.FlowDate(i));
			if(periodRunning) runningIdx = i;
			if(!periodStarted || periodRunning) withRunning += term;
			if(!periodStarted)                  withoutRunning += term;
		}

		Check(runningIdx > 0, "the pricing date really is inside a coupon period");
		std::printf("     CalcSensi %.6f | with running period %.6f | without %.6f\n",
					sensi, withRunning, withoutRunning);

		const double dWith    = std::fabs(sensi - withRunning);
		const double dWithout = std::fabs(sensi - withoutRunning);
		if(dWith <= dWithout)
			std::printf("     the annuity INCLUDES the running period "
						"(gap %.6f, vs %.6f excluding)\n", dWith, dWithout);
		else
			std::printf("     the annuity EXCLUDES the running period "
						"(gap %.6f, vs %.6f including)\n",
						dWithout, dWith);

		// The specification: the annuity is every
		// period that still pays, the running one included at full coverage --
		// the same flows CalcPv values, so a seasoned par rate zeroes the PV.
		Check(sensi > 0.0, "a positive-notional annuity is positive");
		CheckClose(sensi, withRunning, 1e-6 * withRunning,
			  "the annuity includes the running period, like the PV");
		Check(std::fabs(withRunning - withoutRunning) > 1.0,
			  "the two conventions really do differ on this leg, so the check has teeth");
	}

	void CancellationTableIsInternallySound()
	{
		Section("The cancellation table's own columns are consistent");

		Date start(15, 1, 2024), end(15, 1, 2034);
		Date pvDt(20, 4, 2026);
		NxSwapLeg leg(start, end, "EUR", 'm', 'S', "MM", "EUR",
		              0.03, "TEST6M", true, kNotional);
		FlatDiscount disc(0.025, pvDt);
		FlatIndex idx(0.022);

		NxSwapLegCancelRes c = NxSwapLegPricer::CalcCancellation(leg, &disc, &idx, pvDt);

		Check(c.pv.size() > 0, "the table has rows");
		Check(c.flowDates.size() == c.pv.size(), "one pv per flow date");
		Check(c.df.size() == c.pv.size(),        "one discount factor per flow date");

		// Every row must be (interest + principal) * df. This is what catches a
		// row that is right in total but printed wrong, which a user reading the
		// table would act on.
		int rowsChecked = 0;
		for(size_t i = 0; i < c.pv.size(); ++i)
		{
			const double expected = (c.expInterest[i] + c.expPrincipal[i]) * c.df[i];
			if(std::fabs(expected - c.pv[i]) > kTolCash)
			{
				char buf[240];
				std::snprintf(buf, sizeof buf,
							  "row %d: pv = (interest + principal) * df", (int)i);
				Check(false, buf);
			}
			++rowsChecked;
		}
		Check(rowsChecked > 0, "every row was checked");
		Check(true, std::string("checked ") + std::to_string(rowsChecked) + " rows");

		// Discount factors must be monotone in a positive flat curve.
		bool monotone = true;
		for(size_t i = 1; i < c.df.size(); ++i)
			if(c.df[i] > c.df[i-1] + 1e-15) monotone = false;
		Check(monotone, "discount factors fall with maturity on a positive flat curve");
	}
}

namespace
{
	void ResolveIndexLocFallback()
	{
		Section("NxSwapLeg::ResolveIndexLoc, the one index lookup");

		Date start(15, 1, 2026), end(15, 1, 2036);
		StubGlob glob;
		glob.mDisc = std::make_shared<FlatDiscount>(0.025, start);
		std::shared_ptr<IndexLoc> idx = std::make_shared<FlatIndex>(0.022, "TEST6");
		glob.mIndices["TEST6"] = idx;

		// Expected use: the leg names the index exactly.
		NxSwapLeg exact(start, end, "EUR", 'm', 'S', "MM", "EUR", 0.0, "TEST6", false, kNotional);
		Check(exact.ResolveIndexLoc(glob) == idx, "an exact index name is found");

		// The fallback: "TEST" on a semi-annual leg is looked up as "TEST6".
		NxSwapLeg family(start, end, "EUR", 'm', 'S', "MM", "EUR", 0.0, "TEST", false, kNotional);
		Check(family.ResolveIndexLoc(glob) == idx, "a family name falls back to name + the leg's fixing tenor");
		CheckClose(family.CalcPv(glob, start), family.CalcPv(glob.mDisc.get(), idx.get(), start), kTolCash,
				   "CalcPv through the curve set is CalcPv on the curves it resolves");

		// Edge: a fixed leg has no index to resolve.
		NxSwapLeg fixed(start, end, "EUR", 'm', 'S', "MM", "EUR", 0.03, "", false, kNotional);
		Check(!fixed.ResolveIndexLoc(glob), "a fixed leg resolves to no index");

		// Failure case: neither the name nor name + tenor is in the set.
		NxSwapLeg missing(start, end, "EUR", 'm', 'Q', "MM", "EUR", 0.0, "TEST", false, kNotional);
		bool threw = false;
		try { missing.ResolveIndexLoc(glob); }
		catch(const NitroX::Error &) { threw = true; }
		Check(threw, "an index missing under both names throws (TEST, TEST3)");
	}
}

int main()
{
	Run("VanillaFixedLeg",                   VanillaFixedLeg);
	Run("FloatingLegWithExchange",           FloatingLegWithExchange);
	Run("SeasonedLeg",                       SeasonedLeg);
	Run("AmortisingSeasonedWithExchange",    AmortisingSeasonedWithExchange);
	Run("NegativeRatesDoNotSplitThePaths",   NegativeRatesDoNotSplitThePaths);
	Run("CurveStartApartFromPricingDate",    CurveStartApartFromPricingDate);
	Run("ForwardStartingLegWithExchange",    ForwardStartingLegWithExchange);
	Run("FlowsGenerator",                    FlowsGenerator);
	Run("ResolveIndexLocFallback",           ResolveIndexLocFallback);
	Run("SeasonedAnnuityIncludesOrExcludesTheRunningPeriod",
	                                          SeasonedAnnuityIncludesOrExcludesTheRunningPeriod);
	Run("CancellationTableIsInternallySound", CancellationTableIsInternallySound);
	return Report("pvpaths");
}
