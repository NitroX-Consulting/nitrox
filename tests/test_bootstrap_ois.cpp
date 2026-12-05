// Does a stripped OIS shape reprice the instruments it was stripped from?
//
// test_bootstrap.cpp asks this of the IBOR shape; this file asks it of
// NxOisShape, the SOFR/ESTR curve, which bootstraps the same way and has one
// more stage: FOMC steps, split out after the instruments are solved.
//
// A single pass would leave a Hagan-West OIS shape 0.031 bp off its quotes,
// and the step stage would leave any OIS shape with steps 0.016 bp (linear)
// to 0.038 bp (Hagan-West) off, because it re-splits the curve between
// pillars after they are solved. The bootstrap therefore re-sweeps before the
// step stage and again after it (NX_DiscountLoc_BootstrapSweeps.h).
// What the second sweep must not do is undo the steps: the overnight forward
// between two FOMC dates has to stay flat.
#include "nx_test.h"

#include "NX_Date.h"
#include "NX_Params_NxIndexParam.h"
#include "NX_Datas_NxOisData.h"
#include "NX_DiscountLoc_NxOisShape.h"
#include "NX_DiscountLoc_NxCalibBond.h"

#include <cmath>
#include <memory>
#include <string>
#include <vector>

using namespace NitroX;
using namespace nxtest;

namespace
{
	const Date kToday(15, 1, 2026);
	const double kTolBp = 0.001;	// solver accuracy is 1e-9 in rate = 1e-5 bp

	std::shared_ptr<NxIndexParam> SofrParam()
	{
		return std::make_shared<NxIndexParam>("USD", "SOFR", "USD", "2USD", 'm', "MM", 370,
		                                      "MM", 'A', 'A', "MM", 'A', 'A');
	}

	// The FOMC effective dates of 2026 (illustrative), the day after each meeting.
	std::vector<Date> Fomc()
	{
		return { Date(29,1,2026), Date(19,3,2026), Date(30,4,2026), Date(18,6,2026),
		         Date(30,7,2026), Date(17,9,2026), Date(29,10,2026), Date(10,12,2026) };
	}

	struct Curve
	{
		std::vector<std::string> tenors;
		std::vector<double> quotes;
		std::shared_ptr<NxOisData> data;
		std::shared_ptr<NxOisShape> shape;
	};

	// A SOFR-like curve: inverted at the front, a year-end turn as a Dirac.
	Curve Strip(char interp, bool steps,
	            std::vector<std::string> tenors = { "1W","1M","3M","6M","9M","1Y","18M","2Y","3Y",
	                                                 "4Y","5Y","7Y","10Y","15Y","20Y","30Y" },
	            std::vector<double> quotes = { 0.0363,0.0361,0.0352,0.0340,0.0330,0.0322,0.0310,0.0303,
	                                            0.0298,0.0300,0.0305,0.0315,0.0328,0.0340,0.0343,0.0335 })
	{
		Curve c;
		c.tenors = tenors;
		c.quotes = quotes;
		std::vector<std::string> noFra; std::vector<double> noFraQ;
		std::vector<Date> noDates; std::vector<double> noRates;
		std::vector<Date> diracDates = { Date(31,12,2026) };
		std::vector<double> diracRates = { 0.0025 };
		std::vector<Date> stepDates;
		if(steps) stepDates = Fomc();
		c.data = std::make_shared<NxOisData>(SofrParam(), 0.0363, tenors, quotes, noFra, noFraQ,
		                                     noDates, noDates, noRates, diracDates, diracRates, "MM",
		                                     stepDates, noDates, noRates, false);
		c.shape = std::make_shared<NxOisShape>(kToday, c.data, interp);
		return c;
	}

	// Rebuild each swap's calibration instrument exactly as NxOisShape::Calibrate
	// does and return the worst |par rate - quote| on the finished curve, in bp.
	double WorstResidualBp(const Curve & c, const char * label)
	{
		Date valueDate = kToday;
		valueDate.ValueDate(c.data->BizzDayRule());
		double worst = 0.0;
		for(size_t i = 0; i < c.tenors.size(); ++i)
		{
			Date mat = Date::GetFwdDate(valueDate, c.tenors[i], c.data->HolidayCurrencies());
			long days = mat - valueDate;
			NxCalibBond b;
			b.Init(kToday, c.data->BizzDayRule(), "", c.tenors[i], c.data->HolidayCurrencies(),
			       c.data->RollRule(), c.data->FixFreq(days), c.data->FixBasis(days));
			b.SetTargetRate(c.quotes[i]);
			const double bp = (b.CalcFixRate(c.shape.get()) - c.quotes[i]) * 1e4;
			if(std::fabs(bp) > std::fabs(worst)) worst = bp;
		}
		std::printf("     %-26s worst residual %+.6f bp\n", label, worst);
		Check(std::fabs(worst) < kTolBp, std::string(label) + ": every swap reprices to solver accuracy");
		return worst;
	}

	// Largest (max - min) of the 1-day forward inside one FOMC interval, in bp,
	// over the intervals before the year-end turn.
	double WorstStepSpreadBp(const Curve & c)
	{
		const std::vector<Date> s = Fomc();
		double worst = 0.0;
		for(size_t k = 0; k + 1 < s.size(); ++k)
		{
			double lo = 1e9, hi = -1e9;
			for(Date d = s[k]; d < s[k+1]; d.AddDay(1))
			{
				Date next = d; next.AddDay(1);
				const double f = -std::log(c.shape->DiscountFactor(next) / c.shape->DiscountFactor(d)) * 365.25 * 1e4;
				if(f < lo) lo = f;
				if(f > hi) hi = f;
			}
			if(hi - lo > worst) worst = hi - lo;
		}
		return worst;
	}

	void CurveWithoutStepsReprices()
	{
		Section("An OIS shape without steps reprices its swaps");

		// Hagan-West is 0.031 bp off with one pass; linear is always exact.
		WorstResidualBp(Strip('m', false), "SOFR hagan-west");
		WorstResidualBp(Strip('l', false), "SOFR linear");
	}

	void CurveWithStepsRepricesAndStaysFlat()
	{
		Section("With FOMC steps: reprices, and the forward stays flat between meetings");

		// The step stage used to leave these off their quotes in either
		// interpolation; the second sweep after it brings them back.
		const Curve hw = Strip('m', true);
		const Curve lin = Strip('l', true);
		WorstResidualBp(hw, "SOFR steps hagan-west");
		WorstResidualBp(lin, "SOFR steps linear");

		// ... without undoing the steps. Linear: exactly flat between two FOMC
		// dates. Hagan-West: its smooth part keeps a small slope -- 0.016 bp
		// measured before and after the re-sweep -- far below a step.
		const double spreadLin = WorstStepSpreadBp(lin);
		const double spreadHw = WorstStepSpreadBp(hw);
		std::printf("     forward spread within an FOMC interval: linear %.6f bp, hagan-west %.6f bp\n",
		            spreadLin, spreadHw);
		Check(spreadLin < 1e-4, "linear: the forward is flat between two FOMC dates");
		Check(spreadHw < 0.05, "hagan-west: the forward stays within 0.05 bp between two FOMC dates");
	}

	void SingleTenorCurve()
	{
		Section("Edge: a one-swap curve");

		// One instrument besides the overnight: nothing for a later pillar to
		// disturb, so the sweep has nothing to do -- and must not break it.
		WorstResidualBp(Strip('m', false, { "1Y" }, { 0.0322 }), "SOFR 1Y only, hagan-west");
		WorstResidualBp(Strip('m', true, { "1Y" }, { 0.0322 }), "SOFR 1Y only, steps");
	}

	void DuplicateTenorIsStillRefused()
	{
		Section("Failure: an ambiguous input is still refused, not swept over");

		// Pillar rule 1: two quotes of the same kind on one date are refused.
		// The re-sweep runs after the pillar rules and must not hide the error.
		bool threw = false;
		try
		{
			Strip('m', false, { "1Y", "2Y", "2Y", "5Y" }, { 0.0322, 0.0303, 0.0310, 0.0305 });
		}
		catch(...)
		{
			threw = true;
		}
		Check(threw, "two 2Y quotes are refused");
	}
}

int main()
{
	Run("CurveWithoutStepsReprices", CurveWithoutStepsReprices);
	Run("CurveWithStepsRepricesAndStaysFlat", CurveWithStepsRepricesAndStaysFlat);
	Run("SingleTenorCurve", SingleTenorCurve);
	Run("DuplicateTenorIsStillRefused", DuplicateTenorIsStillRefused);
	return Report("bootstrap_ois");
}
