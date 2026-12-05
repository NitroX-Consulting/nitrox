// What a curve does when two quotes want the same pillar.
//
// The rules live in CommonSources/Implementation/NX_DiscountLoc_PillarRules.h
// and are applied by all six calibrations (IBOR shape and its basis-spread
// curve, OIS shape, IBOR index, OIS index, inflation index). This file tests
// the rules on their own, then end to end through the OIS shape and, via the
// Excel layer, the inflation index. The IBOR shape cases are in
// test_bootstrap.cpp, beside the residual helpers they use.
#include "nx_test.h"
#include "nx_test_world.h"

#include "NX_Date.h"
#include "NX_DiscountLoc_PillarRules.h"
#include "NX_Params_NxIndexParam.h"
#include "NX_Datas_NxOisData.h"
#include "NX_DiscountLoc_NxOisShape.h"
#include "NX_IndexLoc_NxOisIndex.h"
#include "NX_DiscountLoc_NxDiscountLoc.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

using namespace NitroX;
using nxtest::Check;
using nxtest::CheckClose;
using nxtest::CheckNoThrow;
using nxtest::CheckThrows;
using nx::portable::Oper;
using nx::portable::Result;
using nx::portable::Take;

namespace
{
	// The rules need only a pillar date and a rate from an instrument.
	struct Quote
	{
		Date date;
		double rate;
		double TargetRate()const { return rate; }
	};

	std::vector<Quote> Resolve(const std::vector<TaggedPillar<Quote>> & in)
	{
		return ResolvePillars(in, [](const Quote & q){ return q.date; }, "the test curve");
	}

	TaggedPillar<Quote> P(int d, int m, int y, double rate, PillarKind kind)
	{
		return { Quote{ Date(d, m, y), rate }, kind };
	}

	void SameKindSameDateIsRefused()
	{
		nxtest::Section("Rule 1: two quotes of one kind on one date are refused");

		CheckThrows([]{ Resolve({ P(15,1,2031, 0.0285, PillarKind::Swap),
		                          P(15,1,2031, 0.0400, PillarKind::Swap) }); },
		            "two swap quotes put a pillar on the same date, 2031-01-15 (2.8500% and 4.0000%), in the test curve",
		            "two swaps: the message names the kind, the date, both rates and the curve");
		CheckThrows([]{ Resolve({ P(15,3,2027, 0.030, PillarKind::FraOrFuture),
		                          P(15,3,2027, 0.031, PillarKind::FraOrFuture) }); },
		            "two FRA/futures quotes", "two futures on one date");
		CheckThrows([]{ Resolve({ P(15,7,2026, 0.030, PillarKind::Cash),
		                          P(15,7,2026, 0.030, PillarKind::Cash) }); },
		            "two cash quotes", "even with the same rate");

		CheckNoThrow([]{ Resolve({ P(15,1,2031, 0.0285, PillarKind::Swap),
		                           P(18,1,2031, 0.0290, PillarKind::Swap) }); },
		             "two swaps a few days apart are kept (same kind, not the same date)");
		CheckNoThrow([]{ Resolve({ P(16,1,2026, 0.025, PillarKind::Anchor),
		                           P(16,1,2026, 0.026, PillarKind::Anchor) }); },
		             "anchors are never refused");
	}

	void FraOrFutureWinsNearby()
	{
		nxtest::Section("Rule 2: a FRA or future within 14 days beats cash and swaps");

		// Swap 14 days after a future: dropped. Swap 15 days after: kept.
		std::vector<Quote> in14 = Resolve({ P(1,3,2028, 0.030, PillarKind::FraOrFuture),
		                                    P(15,3,2028, 0.050, PillarKind::Swap) });
		Check(in14.size() == 1 && in14[0].rate == 0.030, "a swap 14 days from a future is dropped");

		std::vector<Quote> in15 = Resolve({ P(1,3,2028, 0.030, PillarKind::FraOrFuture),
		                                    P(16,3,2028, 0.050, PillarKind::Swap) });
		Check(in15.size() == 2, "a swap 15 days from a future is kept");

		// Before as well as after, and on the same date.
		std::vector<Quote> before = Resolve({ P(10,3,2028, 0.050, PillarKind::Swap),
		                                      P(15,3,2028, 0.030, PillarKind::FraOrFuture) });
		Check(before.size() == 1 && before[0].rate == 0.030, "a swap 5 days before a future is dropped");
		std::vector<Quote> same = Resolve({ P(15,3,2028, 0.050, PillarKind::Cash),
		                                    P(15,3,2028, 0.030, PillarKind::FraOrFuture) });
		Check(same.size() == 1 && same[0].rate == 0.030, "cash on a future's date is dropped");

		// Anchors and other FRAs are untouched.
		std::vector<Quote> anchor = Resolve({ P(19,1,2026, 0.025, PillarKind::Anchor),
		                                      P(22,1,2026, 0.030, PillarKind::FraOrFuture) });
		Check(anchor.size() == 2, "a future next to the fixing leaves the fixing alone");
		std::vector<Quote> twoFras = Resolve({ P(15,3,2028, 0.030, PillarKind::FraOrFuture),
		                                       P(20,3,2028, 0.031, PillarKind::FraOrFuture) });
		Check(twoFras.size() == 2, "two futures a few days apart are both kept");
	}

	void SwapBeatsCashOnTheSameDate()
	{
		nxtest::Section("Rule 3: cash and a swap on one date -- the swap wins");

		std::vector<Quote> out = Resolve({ P(19,1,2027, 0.050, PillarKind::Cash),
		                                   P(19,1,2027, 0.0255, PillarKind::Swap) });
		Check(out.size() == 1 && out[0].rate == 0.0255, "the swap is kept, the cash dropped");

		std::vector<Quote> apart = Resolve({ P(19,1,2027, 0.050, PillarKind::Cash),
		                                     P(21,1,2027, 0.0255, PillarKind::Swap) });
		Check(apart.size() == 2, "cash two days from a swap is kept (rule 3 is same-date only)");
	}

	void InputOrderIsKept()
	{
		nxtest::Section("Survivors come back in input order");
		std::vector<Quote> out = Resolve({ P(1,1,2030, 0.01, PillarKind::Swap),
		                                   P(1,1,2027, 0.02, PillarKind::Cash),
		                                   P(1,1,2029, 0.03, PillarKind::Swap) });
		Check(out.size() == 3 && out[0].rate == 0.01 && out[1].rate == 0.02 && out[2].rate == 0.03,
		      "nothing dropped, nothing reordered");
	}

	// ---------------------------------------------------------------------
	// End to end: the OIS shape

	const Date kToday(15, 1, 2026);

	std::shared_ptr<NxOisData> Ois(const std::vector<std::string> & tenors, const std::vector<double> & quotes,
	                               const std::vector<Date> & customStart = {},
	                               const std::vector<Date> & customEnd = {},
	                               const std::vector<double> & customQuotes = {})
	{
		auto param = std::make_shared<NxIndexParam>(
			"EUR", "ESTR", "EUR", "2EUR", 'm', "MM", 365, "MM", 'A', 'A', "MM", 'A', 'A');
		const std::vector<std::string> none;
		const std::vector<double> noQuotes;
		const std::vector<Date> noDates;
		return std::make_shared<NxOisData>(
			param, 0.025, tenors, quotes, none, noQuotes,
			customStart, customEnd, customQuotes,
			noDates, noQuotes, "MM", noDates, noDates, noQuotes, false);
	}

	void OisShapeApplysTheRules()
	{
		nxtest::Section("OIS shape: duplicates refused, a custom period beats a nearby tenor");

		CheckThrows([]{
			NxOisShape shape(kToday, Ois({ "1Y", "2Y", "1Y" }, { 0.025, 0.026, 0.030 }), 'l');
		}, "two swap quotes", "a duplicate 1Y OIS tenor is refused");

		// A custom period (how futures enter an OIS curve) ending three days
		// before the 1Y tenor. The 1Y quote is absurd; if it were kept, the 1Y
		// zero would sit near 5 %.
		const Date customStart(19, 1, 2026), customEnd(16, 1, 2027);
		std::unique_ptr<NxOisShape> shape;
		CheckNoThrow([&]{
			shape.reset(new NxOisShape(kToday, Ois({ "1Y", "2Y" }, { 0.050, 0.026 },
			                                        { customStart }, { customEnd }, { 0.025 }), 'l'));
		}, "a custom period beside the 1Y tenor calibrates");
		if(shape)
			CheckClose(shape->ZcRate(Date(19, 1, 2027)), 0.025, 0.0020,
			           "the 1Y zero follows the custom period, not the dropped 1Y quote");
	}

	// ---------------------------------------------------------------------
	// Rule 4 (OIS only): futures win over every swap maturing in their strip

	// Four IMM quarters from 2026-03-18 to 2027-03-17: H26, M26, U26, Z26.
	const std::vector<Date> kFutStart = { Date(18,3,2026), Date(17,6,2026), Date(16,9,2026), Date(16,12,2026) };
	const std::vector<Date> kFutEnd   = { Date(17,6,2026), Date(16,9,2026), Date(16,12,2026), Date(17,3,2027) };

	std::vector<Quote> Strip(const std::vector<TaggedPillar<Quote>> & in,
	                         const std::vector<Date> & starts, const std::vector<Date> & ends)
	{
		std::vector<TaggedPillar<Quote>> kept = DropSwapsInsideFuturesStrip(
			in, [](const Quote & q){ return q.date; }, starts, ends);
		std::vector<Quote> out;
		for(const auto & t : kept) out.push_back(t.inst);
		return out;
	}

	bool Has(const std::vector<Quote> & out, double rate)
	{
		for(const Quote & q : out) if(q.rate == rate) return true;
		return false;
	}

	void FuturesStripBeatsSwapsInside()
	{
		nxtest::Section("Rule 4: a swap maturing inside the futures strip is dropped");

		const std::vector<TaggedPillar<Quote>> in = {
			P(15,1,2026, 0.0100, PillarKind::Anchor),
			P(17,3,2026, 0.0101, PillarKind::Swap),   // the day before the strip: kept
			P(18,3,2026, 0.0102, PillarKind::Swap),   // on the first start: dropped
			P(19,1,2027, 0.0103, PillarKind::Swap),   // inside: dropped
			P(31,3,2027, 0.0104, PillarKind::Swap),   // last end + 14 days: dropped
			P(1,4,2027,  0.0105, PillarKind::Swap),   // last end + 15 days: kept
			P(19,7,2027, 0.0106, PillarKind::Swap),   // well after: kept
			P(19,1,2027, 0.0107, PillarKind::Cash),   // cash inside: dropped too
			P(17,6,2026, 0.0108, PillarKind::FraOrFuture) };  // a future is never dropped here
		const std::vector<Quote> out = Strip(in, kFutStart, kFutEnd);

		Check(Has(out, 0.0100), "the anchor is kept");
		Check(Has(out, 0.0101), "a swap maturing the day before the first future starts is kept");
		Check(!Has(out, 0.0102), "a swap maturing on the first future's start is dropped");
		Check(!Has(out, 0.0103), "a swap maturing inside the strip is dropped");
		Check(!Has(out, 0.0104), "and 14 days after its end");
		Check(Has(out, 0.0105), "15 days after it, the swap is kept");
		Check(Has(out, 0.0106), "a swap beyond the strip is kept");
		Check(!Has(out, 0.0107), "cash inside the strip is dropped like a swap");
		Check(Has(out, 0.0108), "the futures themselves are untouched");
		Check(out.size() == 5 && out[0].rate == 0.0100 && out[4].rate == 0.0108,
		      "survivors come back in input order");
	}

	void FuturesStripIgnoresGapsAndUnpricedFutures()
	{
		nxtest::Section("Rule 4: the strip runs from the first future to the last");

		// H26 left out (as a blank price would): the strip starts on 2026-06-17.
		const std::vector<Date> s(kFutStart.begin() + 1, kFutStart.end());
		const std::vector<Date> e(kFutEnd.begin() + 1, kFutEnd.end());
		const std::vector<Quote> out = Strip({ P(19,4,2026, 0.0201, PillarKind::Swap),
		                                       P(19,7,2026, 0.0202, PillarKind::Swap) }, s, e);
		Check(Has(out, 0.0201), "a 3M swap before the first priced future is kept");
		Check(!Has(out, 0.0202), "a 6M swap inside the remaining strip is dropped");

		// A hole in the middle of the strip does not let a swap back in.
		const std::vector<Date> hs = { kFutStart[0], kFutStart[3] };
		const std::vector<Date> he = { kFutEnd[0], kFutEnd[3] };
		const std::vector<Quote> hole = Strip({ P(19,10,2026, 0.0203, PillarKind::Swap) }, hs, he);
		Check(hole.empty(), "a swap maturing in a gap between futures is still dropped");

		// No futures, no strip.
		const std::vector<Date> none;
		const std::vector<Quote> all = Strip({ P(19,4,2026, 0.0204, PillarKind::Swap) }, none, none);
		Check(all.size() == 1, "without futures every swap is kept");
	}

	void OisCurvesDropTheSameSwaps()
	{
		nxtest::Section("Rule 4 end to end: OIS shape and OIS index");

		const std::vector<double> futQ = { 0.0250, 0.0245, 0.0240, 0.0238 };
		// Every tenor quoted; 3M to 1Y mature inside H26..Z26 (+14 days).
		const std::vector<std::string> full = { "1W","1M","3M","6M","9M","1Y","18M","2Y","5Y","10Y" };
		const std::vector<double> fullQ = { 0.0250,0.0251,0.0300,0.0310,0.0320,0.0330,0.0242,0.0245,0.0260,0.0280 };
		// The same curve with the swaps the rule should drop left out by hand.
		const std::vector<std::string> kept = { "1W","1M","18M","2Y","5Y","10Y" };
		const std::vector<double> keptQ = { 0.0250,0.0251,0.0242,0.0245,0.0260,0.0280 };

		std::shared_ptr<NxOisData> dFull, dKept;
		std::shared_ptr<NxOisShape> sFull, sKept;
		CheckNoThrow([&]{
			dFull = Ois(full, fullQ, kFutStart, kFutEnd, futQ);
			sFull = std::make_shared<NxOisShape>(kToday, dFull, 'm');
		}, "every tenor quoted beside the futures calibrates");
		dKept = Ois(kept, keptQ, kFutStart, kFutEnd, futQ);
		sKept = std::make_shared<NxOisShape>(kToday, dKept, 'm');
		if(!sFull) return;

		const std::vector<Date> probes = { Date(26,1,2026), Date(19,2,2026), Date(19,4,2026),
		                                   Date(19,1,2027), Date(19,7,2027), Date(19,1,2031) };
		double worst = 0.0;
		for(const Date & d : probes)
			worst = std::max(worst, std::fabs(sFull->ZcRate(d) - sKept->ZcRate(d)));
		Check(worst < 1e-14, "the shape equals the one built without 3M..1Y (|dz| "
		      + std::to_string(worst) + ")");

		// Discounting on the shape itself, as the demo's zero funding margin does.
		NxOisIndex iFull(std::make_shared<NxDiscountLoc>(sFull), sFull, dFull);
		NxOisIndex iKept(std::make_shared<NxDiscountLoc>(sKept), sKept, dKept);
		double worstIdx = 0.0;
		for(std::size_t i = 0; i + 1 < probes.size(); ++i)
			worstIdx = std::max(worstIdx, std::fabs(iFull.IndexRate(probes[i], probes[i + 1], "MM")
			                                        - iKept.IndexRate(probes[i], probes[i + 1], "MM")));
		Check(worstIdx < 1e-14, "and so does the index (|dr| " + std::to_string(worstIdx) + ")");
	}

	// ---------------------------------------------------------------------
	// End to end through the Excel layer: the inflation index

	Result BuildInflation(const nxtest::World & w, const std::vector<std::string> & tenors)
	{
		const Oper info = Oper::Str("");
		const Oper missing = Oper::Missing();
		const Result param = Take(nxParam_CreateIndex_4("EUR", "HICPZ", "EUR", "0EUR", "m", "Z", 370, "Z",
		                                                "z", "z", "Z", "z", "z", &missing, &info));
		if(!param.ok()) return param;
		const Oper t = Oper::Col(tenors);
		const Oper q = Oper::Col(std::vector<double>(tenors.size(), 0.025));
		const Oper interp = Oper::Bool(false);
		const Oper pubDates = Oper::Col(std::vector<double>{
			static_cast<double>(nxtest::Today() - 365), static_cast<double>(nxtest::Today()) });
		const Oper pubValues = Oper::Col(std::vector<double>{ 100.0, 102.0 });
		const Result data = Take(nxData_InflationIndex_4(param.handle_key.c_str(), 3, "Z", &interp,
		                                                 &t, &q, &pubDates, &pubValues, &info));
		if(!data.ok()) return data;
		const Oper seasonality = Oper::Col(std::vector<double>(12, 0.0));
		return Take(nxStrip_BuildInflationIndex_4(w.discount.c_str(), data.handle_key.c_str(),
		                                          &seasonality, &info));
	}

	void InflationIndexRefusesASharedMonth()
	{
		nxtest::Section("Inflation index: two tenors on one CPI month are refused");

		const nxtest::World w = nxtest::BuildWorld();

		// Named and filled with push_back, not passed as braced temporaries:
		// gcc 15 at -O2 reports a false -Wfree-nonheap-object on a temporary
		// std::vector<std::string> built from an initializer_list here, and
		// linux-gcc builds with -Werror.
		std::vector<std::string> distinct;
		distinct.push_back("1Y");
		distinct.push_back("2Y");
		distinct.push_back("5Y");
		std::vector<std::string> sharedMonth;
		sharedMonth.push_back("1Y");
		sharedMonth.push_back("12M");
		sharedMonth.push_back("5Y");

		const Result ok = BuildInflation(w, distinct);
		Check(ok.ok(), "distinct tenors build: " + ok.error);

		const Result dup = BuildInflation(w, sharedMonth);
		Check(!dup.ok(), "1Y and 12M (one CPI month) are refused");
		Check(dup.error.find("same date") != std::string::npos
		      && dup.error.find("inflation index") != std::string::npos,
		      "the message says why and names the index: " + dup.error);
	}
}

int main()
{
	nxtest::Run("SameKindSameDateIsRefused", SameKindSameDateIsRefused);
	nxtest::Run("FraOrFutureWinsNearby", FraOrFutureWinsNearby);
	nxtest::Run("SwapBeatsCashOnTheSameDate", SwapBeatsCashOnTheSameDate);
	nxtest::Run("InputOrderIsKept", InputOrderIsKept);
	nxtest::Run("OisShapeApplysTheRules", OisShapeApplysTheRules);
	nxtest::Run("FuturesStripBeatsSwapsInside", FuturesStripBeatsSwapsInside);
	nxtest::Run("FuturesStripIgnoresGapsAndUnpricedFutures", FuturesStripIgnoresGapsAndUnpricedFutures);
	nxtest::Run("OisCurvesDropTheSameSwaps", OisCurvesDropTheSameSwaps);
	nxtest::Run("InflationIndexRefusesASharedMonth", InflationIndexRefusesASharedMonth);
	return nxtest::Report("pillar_rules");
}
