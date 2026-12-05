// Does a stripped curve reprice the instruments it was stripped from?
//
// That is the library's central claim. test_haganwest exercises
// NxMonotoneConvex::FiEstimates directly on hand-written vectors; this file
// runs the whole bootstrap through NxIborShape::Calibrate.
//
// The residual is measured with NxCalibBond::CalcFixRate against the FINISHED
// curve. That is not circular, and the distinction is the point: the bootstrap
// solves each pillar against a curve that only extends as far as that pillar, so
// repricing against the completed curve is a different calculation. Where the
// two can disagree when a later pillar moves an earlier one; the bootstrap
// therefore re-sweeps until every instrument reprices
// (NX_DiscountLoc_BootstrapSweeps.h), and these tests check that it does.
#include "nx_test.h"

#include "NX_Date.h"
#include "NX_Params_NxIndexParam.h"
#include "NX_Datas_NxIborData.h"
#include "NX_DiscountLoc_NxIborShape.h"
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

	// EURIBOR 6M conventions: 30/360 annual fixed against 6M floating, TARGET2,
	// modified following, 2-day spot. Long/short split at 1y, which is where the
	// fixed leg goes from a single bullet coupon to an annual schedule.
	std::shared_ptr<NxIndexParam> EuriborParam()
	{
		return std::make_shared<NxIndexParam>(
			"EUR", "EURIBOR", "EUR", "2EUR", 'm',
			"MM",			// float basis  ACT/360
			365,			// short limit, in days
			"MM", 'Z', 'S',		// short: ACT/360, zero-coupon fixed, semi float
			"BB", 'A', 'S');	// long:  30/360, annual fixed, semi float
	}

	// USD LIBOR-style 3M: 30/360 semi-annual fixed against 3M floating.
	std::shared_ptr<NxIndexParam> UsdParam()
	{
		return std::make_shared<NxIndexParam>(
			"USD", "USDIDX", "USD", "2USD", 'm',
			"MM",
			365,
			"MM", 'Z', 'Q',
			"BB", 'S', 'Q');
	}

	struct QuoteSet
	{
		std::vector<std::string> swapTenors;
		std::vector<double>      swapQuotes;
		std::vector<std::string> fraTenors;
		std::vector<double>      fraQuotes;
		double                   lastFixing;
		int                      fixingMat;	// months
	};

	// An ordinary upward-sloping curve.
	QuoteSet NormalQuotes()
	{
		QuoteSet q;
		q.fixingMat  = 6;
		q.lastFixing = 0.0250;
		const char* t[] = { "1Y","2Y","3Y","4Y","5Y","7Y","10Y","15Y","20Y","30Y" };
		const double r[] = { 0.0255,0.0262,0.0270,0.0278,0.0285,0.0297,0.0310,0.0322,0.0328,0.0330 };
		for(int i = 0; i < 10; ++i) { q.swapTenors.push_back(t[i]); q.swapQuotes.push_back(r[i]); }
		return q;
	}

	// The regime EUR curves have actually been in, and the one where clipping
	// node forwards at zero would break the curve: negative at the front,
	// crossing zero, positive at the back.
	QuoteSet NegativeQuotes()
	{
		QuoteSet q;
		q.fixingMat  = 6;
		q.lastFixing = -0.0055;
		const char* t[] = { "1Y","2Y","3Y","4Y","5Y","7Y","10Y","15Y","20Y","30Y" };
		const double r[] = { -0.0052,-0.0048,-0.0040,-0.0030,-0.0018,0.0005,0.0035,0.0062,0.0075,0.0080 };
		for(int i = 0; i < 10; ++i) { q.swapTenors.push_back(t[i]); q.swapQuotes.push_back(r[i]); }
		return q;
	}

	// A deliberately steep set. A single-pass bootstrap is off by ~0.01 bp on a
	// smooth curve but by much more on a steep one; this is the input that
	// shows the difference.
	QuoteSet SteepQuotes()
	{
		QuoteSet q;
		q.fixingMat  = 6;
		q.lastFixing = 0.0010;
		const char* t[] = { "1Y","2Y","3Y","4Y","5Y","7Y","10Y","15Y","20Y","30Y" };
		const double r[] = { 0.0015,0.0070,0.0150,0.0240,0.0330,0.0480,0.0620,0.0700,0.0730,0.0740 };
		for(int i = 0; i < 10; ++i) { q.swapTenors.push_back(t[i]); q.swapQuotes.push_back(r[i]); }
		return q;
	}

	std::shared_ptr<NxIborData> MakeData(std::shared_ptr<NxIndexParam> param, const QuoteSet & q)
	{
		std::shared_ptr<NxIborPastFixings> noFixings;	// null: no history needed here
		return std::make_shared<NxIborData>(
			param, q.fixingMat, 'A', q.lastFixing,
			q.fraTenors, q.fraQuotes, q.swapTenors, q.swapQuotes,
			noFixings, false /*rejectZeroRates -- negative curves must be allowed*/);
	}

	std::shared_ptr<NxIborShape> Strip(std::shared_ptr<NxIborData> data, char interp)
	{
		std::vector<std::string> cashTenors;
		std::vector<double>      cashQuotes;
		std::vector<Date>        diracDates;
		std::vector<double>      diracRates;
		return std::make_shared<NxIborShape>(
			kToday, data, cashTenors, cashQuotes, diracDates, diracRates, "", interp);
	}

	// Rebuild the calibration instrument for one swap pillar exactly as
	// NxIborShape::Calibrate does, and ask the finished curve what rate prices
	// it at par. The difference from the quote is the residual, in basis points.
	double ResidualBp(const NxIborShape & shape, std::shared_ptr<NxIborData> data,
	                  const std::string & tenor, double quote)
	{
		Date valueDate = kToday;
		valueDate.ValueDate(data->BizzDayRule());
		const std::string hol = data->HolidayCurrencies();

		Date mat = Date::GetFwdDate(valueDate, tenor, hol);
		const long matDays = mat - valueDate;

		NxCalibBond bond;
		bond.Init(valueDate, tenor, hol, data->RollRule(),
		          data->FixFreq(matDays), data->FixBasis(matDays));
		return 1e4 * (bond.CalcFixRate(&shape) - quote);
	}

	// The whole point, applied to one quote set and one interpolation mode.
	double WorstResidualBp(const QuoteSet & q, std::shared_ptr<NxIndexParam> param,
	                       char interp, const char* label, double tolBp)
	{
		std::shared_ptr<NxIborData> data = MakeData(param, q);
		std::shared_ptr<NxIborShape> shape = Strip(data, interp);

		double worst = 0.0;
		std::string worstAt;
		for(size_t i = 0; i < q.swapTenors.size(); ++i)
		{
			const double bp = ResidualBp(*shape, data, q.swapTenors[i], q.swapQuotes[i]);
			if(std::fabs(bp) > std::fabs(worst)) { worst = bp; worstAt = q.swapTenors[i]; }

			char buf[200];
			std::snprintf(buf, sizeof buf, "%s: %s reprices to its quote (%.4f bp)",
						  label, q.swapTenors[i].c_str(), bp);
			Check(std::fabs(bp) <= tolBp, buf);
		}
		std::printf("     %-28s worst residual %+.4f bp at %s\n",
					label, worst, worstAt.empty() ? "-" : worstAt.c_str());
		return worst;
	}

	// ---------------------------------------------------------------------
	// Tolerances, measured rather than guessed.
	//
	// Linear reprices its inputs exactly: each pillar is solved against a curve
	// whose last segment is the one being solved, and adding a later pillar
	// appends a segment instead of reshaping the earlier ones.
	//
	// Hagan-West's interpolant is global -- a new pillar moves the node
	// forwards on both sides of it -- so a single pass would leave the earlier
	// instruments off their quotes (about +0.02 bp EUR, +0.035 bp USD, at the
	// first swap pillar). The bootstrap re-sweeps until every instrument
	// reprices (NX_DiscountLoc_BootstrapSweeps.h), so it is held to the same
	// tolerance as linear: the solver's own accuracy, 1e-9 in rate, is 1e-5 bp.
	const double kLinearTolBp = 0.001;	// exact to solver accuracy
	const double kHaganTolBp  = 0.001;	// re-swept: measured <= 1e-5 bp

	void OrdinaryCurveRepricesItsInputs()
	{
		Section("A stripped curve reprices its own swaps");

		// Linear and Hagan-West ('m') are both reachable from Excel; 'm' is the
		// default.
		WorstResidualBp(NormalQuotes(), EuriborParam(), 'l', "EUR linear",      kLinearTolBp);
		WorstResidualBp(NormalQuotes(), EuriborParam(), 'm', "EUR hagan-west",  kHaganTolBp);
		WorstResidualBp(NormalQuotes(), UsdParam(),     'm', "USD hagan-west",  kHaganTolBp);
	}

	void NegativeCurveRepricesItsInputs()
	{
		Section("A negative-rate curve strips and reprices, end to end");

		// test_haganwest checks negative forwards on the interpolator alone.
		// This is the same property seen from where a user meets it: if node
		// forwards were clipped to zero, a curve with negative quotes could not
		// reprice them at all.
		WorstResidualBp(NegativeQuotes(), EuriborParam(), 'm', "EUR negative HW",  kHaganTolBp);
		WorstResidualBp(NegativeQuotes(), EuriborParam(), 'l', "EUR negative lin", kLinearTolBp);

		// And the curve really is negative where it was quoted, rather than
		// floored at zero.
		std::shared_ptr<NxIborData> data = MakeData(EuriborParam(), NegativeQuotes());
		std::shared_ptr<NxIborShape> shape = Strip(data, 'm');
		Date in3y = Date::GetFwdDate(kToday, "3Y", "EUR");
		Check(shape->ZcRate(in3y) < 0.0, "the 3y zero rate is still negative, not floored");
		Check(shape->DiscountFactor(in3y) > 1.0, "a negative zero gives a discount factor above 1");
	}

	void SteepCurveRepricesAfterResweep()
	{
		Section("A steep curve reprices once the bootstrap re-sweeps");

		// With one pass the bootstrap solves each pillar against a curve ending
		// at that pillar and never returns once later pillars have moved the
		// interpolant underneath it: +0.4511 bp at 10Y on quotes running 0.15 %
		// to 7.40 %. It is the curve a single pass serves worst, so it is the
		// one the re-sweep must fix.
		const double worst = WorstResidualBp(SteepQuotes(), EuriborParam(), 'm',
											 "EUR steep HW", kHaganTolBp);
		std::printf("     steep-curve residual: %+.6f bp (0.4511 bp with a single pass)\n", worst);
		WorstResidualBp(SteepQuotes(), EuriborParam(), 'l', "EUR steep linear", kLinearTolBp);
	}

	void DuplicatePillarsAreRefused()
	{
		Section("Duplicate pillars");

		// If two quotes at the same tenor silently overwrote each other, the
		// curve would be stripped from an input set the user did not supply
		// (here the 2.85 % 5Y quote would reprice 115 bp off).
		// Rule 1 of NX_DiscountLoc_PillarRules.h: same kind, same date -> refused.
		QuoteSet q = NormalQuotes();
		q.swapTenors.push_back("5Y");		// already present, different quote
		q.swapQuotes.push_back(0.0400);

		std::shared_ptr<NxIndexParam> param = EuriborParam();
		CheckThrows([&]{
			std::shared_ptr<NxIborData> data = MakeData(param, q);
			Strip(data, 'm');
		}, "same date", "a duplicate 5Y swap is refused");

		// Two spellings of one maturity are the same pillar too.
		QuoteSet spelt = NormalQuotes();
		spelt.swapTenors.push_back("12M");	// = the 1Y already there
		spelt.swapQuotes.push_back(0.0260);
		CheckThrows([&]{
			std::shared_ptr<NxIborData> data = MakeData(param, spelt);
			Strip(data, 'l');
		}, "two swap quotes", "1Y and 12M swaps are refused, and the message names the kind");
	}

	// Strip with cash deposits as well as the swaps.
	std::shared_ptr<NxIborShape> StripWithCash(std::shared_ptr<NxIborData> data, char interp,
	                                           const std::vector<std::string> & cashTenors,
	                                           const std::vector<double> & cashQuotes)
	{
		std::vector<Date>   diracDates;
		std::vector<double> diracRates;
		return std::make_shared<NxIborShape>(
			kToday, data, cashTenors, cashQuotes, diracDates, diracRates, "", interp);
	}

	void CashAndSwapOnOneDateKeepTheSwap()
	{
		Section("Pillar rule 3: cash and a swap on one date -- the swap wins");

		// Cash 1Y and swap 1Y both run from spot and end on the same day. The
		// cash quote is deliberately far off; if it survived it would move the
		// 1Y pillar away from the swap's quote.
		std::shared_ptr<NxIndexParam> param = EuriborParam();
		QuoteSet q = NormalQuotes();
		std::shared_ptr<NxIborData> data = MakeData(param, q);
		std::shared_ptr<NxIborShape> shape;
		CheckNoThrow([&]{
			shape = StripWithCash(data, 'l', { "1D", "1Y" }, { 0.0250, 0.0500 });
		}, "cash 1Y beside swap 1Y is accepted");
		if(shape)
			CheckClose(ResidualBp(*shape, data, "1Y", 0.0255), 0.0, 1e-4,
			           "the 1Y swap reprices exactly: the cash quote was dropped");
	}

	void FraNearASwapWins()
	{
		Section("Pillar rule 2: a FRA within 14 days of a swap pillar wins");

		// FRA 18x24 has no spot lag, so it ends on 15 Jan 2028; the 2Y swap runs
		// from spot (19 Jan 2026) and ends on 19 Jan 2028 -- four days apart,
		// a near-duplicate pillar (FRAs start from the trade date, not spot).
		// The 2Y swap quote is absurd on
		// purpose: kept, it would be repriced exactly (linear interpolation
		// reprices every pillar it solves); dropped, it is nowhere near.
		std::shared_ptr<NxIndexParam> param = EuriborParam();
		QuoteSet q = NormalQuotes();
		for(size_t i = 0; i < q.swapTenors.size(); ++i)
			if(q.swapTenors[i] == "2Y") q.swapQuotes[i] = 0.0500;
		q.fraTenors.push_back("18x24");
		q.fraQuotes.push_back(0.0270);

		std::shared_ptr<NxIborData> data = MakeData(param, q);
		std::shared_ptr<NxIborShape> shape;
		CheckNoThrow([&]{ shape = Strip(data, 'l'); }, "FRA 18x24 beside a 2Y swap calibrates");
		if(!shape) return;

		Check(std::fabs(ResidualBp(*shape, data, "2Y", 0.0500)) > 100.0,
		      "the 2Y swap quote was dropped in favour of the FRA");
		CheckClose(ResidualBp(*shape, data, "3Y", 0.0270), 0.0, 1e-4,
		           "the swaps further out still reprice exactly");
		// The window's edge (14 days in, 15 out) is tested on the rule itself
		// in test_pillar_rules.cpp: no FRA code lands a curve pillar there.
	}

	void EmptyInputIsRefused()
	{
		Section("An empty quote set is refused, not a segfault");

		// calibBonds is built only from the cash and swap tenors. With both
		// empty it stays empty, and evaluating calibBonds[calibBonds.size()-1]
		// would wrap size()-1 to SIZE_MAX and index far outside the vector: a
		// segfault inside Schedule::EndDate, reachable from a cell formula with
		// two empty ranges. The shape now throws instead.
		//
		// nxtest::Run could not contain the unguarded case -- Run catches
		// throws, and a segfault is not a throw -- so a regression here takes
		// the whole binary down.
		QuoteSet q;
		q.fixingMat  = 6;
		q.lastFixing = 0.025;

		std::shared_ptr<NxIndexParam> param = EuriborParam();
		CheckThrows([&]{
			std::shared_ptr<NxIborData> data = MakeData(param, q);
			Strip(data, 'm');
		}, "at least one cash or swap quote", "an empty quote set is refused with a message");

		// One pillar is enough, provided it is near enough the front. The guard
		// must refuse nothing that used to work.
		QuoteSet one;
		one.fixingMat  = 6;
		one.lastFixing = 0.025;
		one.swapTenors.push_back("2Y");
		one.swapQuotes.push_back(0.03);
		CheckNoThrow([&]{
			std::shared_ptr<NxIborData> data = MakeData(param, one);
			std::shared_ptr<NxIborShape> shape = Strip(data, 'm');
			(void)shape->DiscountFactor(Date::GetFwdDate(kToday, "2Y", "EUR"));
		}, "a one-pillar curve at 2Y still calibrates");

		// Observation, not an assertion. A lone pillar at 5Y or beyond fails
		// with "NxIborShape could not calibrate" -- the solver cannot bridge
		// from the 6M fixing to a single distant swap with nothing in between.
		// It fails cleanly rather than crashing, and a curve built from one
		// 30Y swap is a degenerate input, so this is recorded rather than
		// filed. Worth knowing before someone reports it as a bug.
		for(const char* tenor : { "1Y", "2Y", "3Y", "5Y", "10Y", "30Y" })
		{
			QuoteSet solo;
			solo.fixingMat  = 6;
			solo.lastFixing = 0.025;
			solo.swapTenors.push_back(tenor);
			solo.swapQuotes.push_back(0.0285);
			ThrowOutcome o = Catch([&]{
				std::shared_ptr<NxIborData> data = MakeData(param, solo);
				Strip(data, 'm');
			});
			std::printf("     sole pillar at %-4s : %s\n", tenor,
						o.threw ? o.what.c_str() : "calibrates");
		}
	}
}

int main()
{
	Run("OrdinaryCurveRepricesItsInputs", OrdinaryCurveRepricesItsInputs);
	Run("NegativeCurveRepricesItsInputs", NegativeCurveRepricesItsInputs);
	Run("SteepCurveRepricesAfterResweep",        SteepCurveRepricesAfterResweep);
	Run("DuplicatePillarsAreRefused",     DuplicatePillarsAreRefused);
	Run("CashAndSwapOnOneDateKeepTheSwap", CashAndSwapOnOneDateKeepTheSwap);
	Run("FraNearASwapWins",               FraNearASwapWins);
	Run("EmptyInputIsRefused",             EmptyInputIsRefused);
	return Report("bootstrap");
}
