// The NitroxSwaps category through the generated Excel layer.
//
// The curve stripper and swaps are the core of the library, so this category
// gets more than the "does it build" coverage the exotics get.
//
// The checks are properties of a swap on a flat curve, and they are chosen so
// that each one fails on a different wiring error:
//
//   The par rate of a swap on a flat 3% curve is 3%. That fails if the curve,
//   the schedule or the leg index is wrong.
//
//   A swap struck at par has a sensitivity that is positive and grows with
//   maturity. That fails if the annuity is computed off the wrong leg.
//
//   CalcSensi and CalcPV01 return the same annuity scaled two different ways,
//   so their ratio is the notional over ten thousand and nothing else. That
//   fails if either scaling is applied to the wrong one, or if two copies of
//   this calculation drift apart.

#include "nx_test.h"

#include <cmath>
#include <string>
#include <vector>

#include "NX_Date.h"
#include "nx_exports.gen.h"
#include "nx_host_portable.h"
#include "nx_test_world.h"

using nx::portable::Handles;
using nx::portable::Oper;
using nx::portable::Result;
using nx::portable::Take;

namespace
{
	const double kNotional = 1000000.0;

	/// A vanilla EUR swap, spot start, on the shared world.
	Result MakeSwap(const nxtest::World& w, const char* matCode = "10Y",
					double fixRate = 0.03, const char* startCode = "0D")
	{
		const Oper start = Oper::Str(startCode);
		const Oper mat = Oper::Str(matCode);
		const Oper blank = Oper::Missing();
		const Oper info = Oper::Str("vanilla");
		const Oper rate = Oper::Num(fixRate);
		const Oper notional = Oper::Num(kNotional);

		return Take(nxSwap_VanillaInit_4(w.market.c_str(), "EUR", &start, &mat, &blank,
										 &blank, &blank, &blank, &blank, &blank, &info,
										 &rate, &notional));
	}

	void BuildsAVanillaSwap()
	{
		nxtest::Section("nxSwap.VanillaInit");
		Handles::Instance().Clear();

		const nxtest::World w = nxtest::BuildWorld();
		const Result swap = MakeSwap(w);

		nxtest::Check(swap.ok(), std::string("it builds: ") + swap.error);
		nxtest::Check(std::string(swap.value.handle_type()) == "NxSwapPtr",
			"returning a swap handle");
		nxtest::Check(swap.value.handle_info() == "vanilla", "carrying its Info");

		// Every convention was blank, so all of them came from the index.
		const char* key = swap.handle_key.c_str();
		const Oper leg0 = Oper::Num(0);
		const Oper leg1 = Oper::Num(1);

		// Reason: the frequency comes back in the case the sheet used. The
		// index parameters upper-case the currency and the index name and
		// leave the convention codes alone, so "a" in gives "a" out. The
		// library compares these case-insensitively, so it is not a defect --
		// but the getter echoes rather than normalises, and a sheet that
		// compares the result against "A" will not match.
		const Result fixFreq = Take(nxSwap_Frequency_4(key, &leg0));
		nxtest::Check(fixFreq.ok() && fixFreq.value.text() == "a",
			std::string("the fixed leg is annual, from the index: ") + fixFreq.error);

		const Result floatFreq = Take(nxSwap_Frequency_4(key, &leg1));
		nxtest::Check(floatFreq.ok() && floatFreq.value.text() == "q",
			std::string("and the float leg quarterly: ") + floatFreq.error);

		const Result fixBasis = Take(nxSwap_Basis_4(key, &leg0));
		nxtest::Check(fixBasis.ok() && fixBasis.value.text() == "AA",
			std::string("the fixed leg takes the index's long basis: ") + fixBasis.error);

		const Result floatBasis = Take(nxSwap_Basis_4(key, &leg1));
		nxtest::Check(floatBasis.ok() && floatBasis.value.text() == "MM",
			std::string("and the float leg its float basis: ") + floatBasis.error);

		// Reason: the fixed leg has no index and the float leg does, so this
		// is the cheapest check that the two legs are not the same object.
		const Result fixIndex = Take(nxSwap_IndexName_4(key, &leg0));
		nxtest::Check(fixIndex.ok()
				&& fixIndex.value.text() == "This leg has no floating index.",
			"the fixed leg says it has no index");

		const Result floatIndex = Take(nxSwap_IndexName_4(key, &leg1));
		nxtest::Check(floatIndex.ok() && floatIndex.value.text() == "EURIBOR",
			std::string("and the float leg names it: ") + floatIndex.error);
	}

	void DatesFollowTheTenor()
	{
		nxtest::Section("the schedule");
		Handles::Instance().Clear();

		const nxtest::World w = nxtest::BuildWorld();
		const std::string ten = MakeSwap(w, "10Y").handle_key;
		const std::string thirty = MakeSwap(w, "30Y").handle_key;

		const Oper leg0 = Oper::Num(0);
		const auto endOf = [&](const std::string& key) {
			return static_cast<long>(
				Take(nxSwap_EndDate_4(key.c_str(), &leg0)).value.number());
		};
		const auto startOf = [&](const std::string& key) {
			return static_cast<long>(
				Take(nxSwap_StartDate_4(key.c_str(), &leg0)).value.number());
		};

		nxtest::Check(endOf(ten) > startOf(ten), "a swap ends after it starts");
		nxtest::Check(endOf(ten) - startOf(ten) > 3600 && endOf(ten) - startOf(ten) < 3700,
			"a 10Y swap spans about ten years");

		// Reason: move the tenor and check the end moves while the start does
		// not. Same technique as the CMS and swaption date getters -- it pins
		// which date each getter returns without asserting an interpretation.
		nxtest::Check(startOf(thirty) == startOf(ten),
			"a longer swap starts on the same day");
		nxtest::Check(endOf(thirty) - endOf(ten) > 7200,
			"and ends twenty years later");
	}

	void ParRateIsTheCurveRate()
	{
		nxtest::Section("nxSwap.CalcFixRate");
		Handles::Instance().Clear();

		const nxtest::World w = nxtest::BuildWorld();
		const std::string swap = MakeSwap(w, "10Y").handle_key;

		// Reason: the curve was stripped from flat 3% par swaps, so the par
		// rate of a ten-year swap on it is 3%. This is the single strongest
		// check in the file -- it fails if the curve is wrong, if the
		// schedule is wrong, or if the leg index is read as the wrong leg --
		// and it comes back exact rather than near, which says the bootstrap
		// reprices its own inputs.
		const Oper fixedLeg = Oper::Num(0);
		const Result rate = Take(nxSwap_CalcFixRate_4(swap.c_str(), w.glob.c_str(),
													   &fixedLeg));
		nxtest::Check(rate.ok(), std::string("it computes: ") + rate.error);
		nxtest::CheckClose(rate.value.number(), nxtest::FlatRate(), 1e-12,
			"the par rate of a swap on a flat 3% curve is 3%, to twelve places");

		// And it is the same whatever the maturity, because the curve is flat.
		const std::string five = MakeSwap(w, "5Y").handle_key;
		const Result shorter = Take(nxSwap_CalcFixRate_4(five.c_str(), w.glob.c_str(),
														 &fixedLeg));
		nxtest::Check(shorter.ok(), std::string("a five-year swap: ") + shorter.error);
		nxtest::CheckClose(shorter.value.number(), rate.value.number(), 1e-12,
			"and a five-year swap prices at the same rate on a flat curve");

		// The float leg asked the same question answers with its margin,
		// which is zero on a swap quoted flat against the index.
		const Oper floatLeg = Oper::Num(1);
		const Result margin = Take(nxSwap_CalcFixRate_4(swap.c_str(), w.glob.c_str(),
														 &floatLeg));
		nxtest::Check(margin.ok(), std::string("the float leg: ") + margin.error);
		nxtest::CheckClose(margin.value.number(), 0.0, 1e-10,
			"answers with its margin, which is zero");
	}

	void SensitivityAndPv01AgreeUpToScale()
	{
		nxtest::Section("nxSwap.CalcSensi and nxSwap.CalcPV01");
		Handles::Instance().Clear();

		const nxtest::World w = nxtest::BuildWorld();
		const std::string swap = MakeSwap(w, "10Y").handle_key;

		const Oper leg0 = Oper::Num(0);
		const Oper spot = Oper::Str("");

		const Result sensi = Take(nxSwap_CalcSensi_4(swap.c_str(), w.glob.c_str(), &leg0,
													  &spot));
		const Result pv01 = Take(nxSwap_CalcPV01_4(swap.c_str(), w.glob.c_str(), &leg0,
													&spot));

		nxtest::Check(sensi.ok() && pv01.ok(),
			std::string("both compute: ") + sensi.error + pv01.error);
		nxtest::Check(sensi.value.number() > 0.0, "the sensitivity is positive");
		nxtest::Check(pv01.value.number() > 0.0, "and so is the PV01");

		// Reason: the two are the same annuity, divided by the notional and
		// by ten thousand respectively. So their ratio is fixed by those two
		// constants and nothing else -- which is exactly the invariant that
		// breaks when two copies of a calculation drift apart.
		nxtest::CheckCloseRel(sensi.value.number() / pv01.value.number(),
							  10000.0 / kNotional, 1e-9,
			"sensitivity over PV01 is ten thousand over the notional");

		// A longer swap has more annuity.
		const std::string thirty = MakeSwap(w, "30Y").handle_key;
		const Result longer = Take(nxSwap_CalcPV01_4(thirty.c_str(), w.glob.c_str(),
													  &leg0, &spot));
		nxtest::Check(longer.ok() && longer.value.number() > pv01.value.number(),
			"a thirty-year swap is worth more per basis point than a ten-year one");
	}

	void SensiTypeChoosesTheOrigin()
	{
		nxtest::Section("the SensiType argument");
		Handles::Instance().Clear();

		const nxtest::World w = nxtest::BuildWorld();

		// A forward-starting swap, so that its own start and spot differ.
		const std::string forward = MakeSwap(w, "10Y", 0.03, "5Y").handle_key;

		const Oper leg0 = Oper::Num(0);
		const Oper fromSpot = Oper::Str("");
		const Oper fromStart = Oper::Str("F");

		const Result spot = Take(nxSwap_CalcPV01_4(forward.c_str(), w.glob.c_str(), &leg0,
													&fromSpot));
		const Result start = Take(nxSwap_CalcPV01_4(forward.c_str(), w.glob.c_str(),
													 &leg0, &fromStart));

		nxtest::Check(spot.ok() && start.ok(),
			std::string("both compute: ") + spot.error + start.error);

		// Reason: "F" measures the annuity from the swap's own start, so it
		// is not discounted back over the five years to that start. It is
		// therefore the larger of the two, and a forward swap is the only
		// shape where the difference shows.
		nxtest::Check(start.value.number() > spot.value.number(),
			"measuring from the swap's own start gives more than from spot");

		// Lower case reaches the same branch, since the code is upper-cased.
		const Oper lower = Oper::Str("f");
		const Result folded = Take(nxSwap_CalcPV01_4(forward.c_str(), w.glob.c_str(),
													  &leg0, &lower));
		nxtest::Check(folded.ok(), std::string("a lower-case F: ") + folded.error);
		nxtest::CheckClose(folded.value.number(), start.value.number(), 0.0,
			"means the same as the upper-case one");
	}

	void StartTenorWithEndDateIsRefused()
	{
		nxtest::Section("a start tenor with an end date");
		Handles::Instance().Clear();

		const nxtest::World w = nxtest::BuildWorld();

		// Reason: the two are measured from different origins, so the
		// schedule between them would mean nothing. Refused explicitly, the
		// same way the CMS and swaption builders refuse it.
		const Oper start = Oper::Str("1Y");
		const Oper matDate =
			Oper::Num(static_cast<double>(NitroX::Date(15, 1, 2036).ExcelJulian()));
		const Oper blank = Oper::Missing();
		const Oper info = Oper::Str("");
		const Oper rate = Oper::Num(0.03);
		const Oper notional = Oper::Num(kNotional);

		const Result r = Take(nxSwap_VanillaInit_4(w.market.c_str(), "EUR", &start,
												   &matDate, &blank, &blank, &blank,
												   &blank, &blank, &blank, &info, &rate,
												   &notional));
		nxtest::Check(!r.ok(), "is refused");
		nxtest::Check(r.error.find("start tenor and an end date") != std::string::npos,
			std::string("saying why: ") + r.error);
	}

	void BlankStartIsSpot()
	{
		nxtest::Section("nxSwap.VanillaInit, Start left blank");
		Handles::Instance().Clear();

		const nxtest::World w = nxtest::BuildWorld();

		// Reason: the StartCode branch of the Start choice is Optional
		// BlankToDefault with default "", and the body reads "" as spot. The
		// generated decode used to drop the branch's rules, so a blank Start
		// matched neither branch: "argument Start is not one of the things it
		// accepts". The 2016 Risk sheets leave it blank.
		const Oper leg0 = Oper::Num(0);
		const auto startOf = [&](const Result& r) {
			return static_cast<long>(
				Take(nxSwap_StartDate_4(r.handle_key.c_str(), &leg0)).value.number());
		};
		const Result spot = MakeSwap(w, "10Y", 0.03, "0D");
		nxtest::Check(spot.ok(), std::string("the 0D swap builds: ") + spot.error);

		const Oper mat = Oper::Str("10Y");
		const Oper missing = Oper::Missing();
		const Oper info = Oper::Str("");
		const Oper rate = Oper::Num(0.03);
		const Oper notional = Oper::Num(kNotional);
		const auto withStart = [&](const Oper& start) {
			return Take(nxSwap_VanillaInit_4(w.market.c_str(), "EUR", &start, &mat, &missing,
											 &missing, &missing, &missing, &missing,
											 &missing, &info, &rate, &notional));
		};

		const Result omitted = withStart(Oper::Missing());
		nxtest::Check(omitted.ok(), std::string("an omitted Start builds: ") + omitted.error);
		nxtest::Check(omitted.ok() && startOf(omitted) == startOf(spot),
			"and starts on the spot date, as \"0D\" does");

		const Result blankCell = withStart(Oper::Blank());
		nxtest::Check(blankCell.ok(), std::string("so does a blank cell: ") + blankCell.error);
		nxtest::Check(blankCell.ok() && startOf(blankCell) == startOf(spot),
			"on the same date");

		// The choice still refuses what neither branch reads: a two-cell
		// range is neither a date nor a code.
		const Result wrong =
			withStart(Oper::Col(std::vector<std::string>{"0D", "1Y"}));
		nxtest::Check(!wrong.ok()
				&& wrong.error.find("argument Start is not one of the things it accepts")
					   != std::string::npos,
			std::string("while a range is refused as before: ") + wrong.error);

		// Mat has no default branch, so blank stays an error there.
		const Oper start = Oper::Str("0D");
		const Result noMat = Take(nxSwap_VanillaInit_4(w.market.c_str(), "EUR", &start,
													   &missing, &missing, &missing,
													   &missing, &missing, &missing,
													   &missing, &info, &rate, &notional));
		nxtest::Check(!noMat.ok() && noMat.error.find("argument Mat") != std::string::npos,
			std::string("and a blank Mat is refused: ") + noMat.error);
	}

	void IndexesMayBeLeftOut()
	{
		nxtest::Section("nxSwap.SwapInit / CrossCcyInit, RecIndex/PayIndex left out");
		Handles::Instance().Clear();

		const nxtest::World w = nxtest::BuildWorld();

		// Reason: both are Optional with default "" and no BlankToDefault --
		// XLL+'s XLA_DEFAULT_EMPTY. The generated decode passed no rule, so
		// leaving either out of the formula was refused as "required".
		const Oper start = Oper::Str("0D");
		const Oper mat = Oper::Str("5Y");
		const Oper info = Oper::Str("");
		const Oper index = Oper::Str("EURIBOR");
		const Oper missing = Oper::Missing();
		const Oper zero = Oper::Num(0.0);
		const Oper roll = Oper::Str("m");

		const Oper empty = Oper::Str("");
		const Result named = Take(nxSwap_SwapInit_4(
			w.market.c_str(), "EUR", &start, &mat, &empty, &zero, "Q", "MM",
			&index, &zero, "Q", "MM", "2EUR", "EUR", &roll, &info, &missing));
		const Result omitted = Take(nxSwap_SwapInit_4(
			w.market.c_str(), "EUR", &start, &mat, &missing, &zero, "Q", "MM",
			&index, &zero, "Q", "MM", "2EUR", "EUR", &roll, &info, &missing));
		nxtest::Check(named.ok(), std::string("an explicit \"\" builds: ") + named.error);
		nxtest::Check(omitted.ok(), std::string("leaving it out builds too: ") + omitted.error);

		// "" means a leg with no floating index; omitted must mean the same.
		const Oper leg0 = Oper::Num(0);
		const auto indexOf = [&](const Result& r) {
			const Result i = Take(nxSwap_IndexName_4(r.handle_key.c_str(), &leg0));
			return i.ok() ? i.value.text() : "error: " + i.error;
		};
		nxtest::Check(omitted.ok() && named.ok() && indexOf(omitted) == indexOf(named),
			"and the receive leg is the one \"\" gives: " + indexOf(omitted));

		const Result bothOut = Take(nxSwap_SwapInit_4(
			w.market.c_str(), "EUR", &start, &mat, &missing, &zero, "Q", "MM",
			&missing, &zero, "Q", "MM", "2EUR", "EUR", &roll, &info, &missing));
		nxtest::Check(bothOut.ok(), std::string("PayIndex may be left out as well: ")
										+ bothOut.error);

		// The same decode serves nxSwap.CrossCcyInit, between two currencies.
		const Result crossOut = Take(nxSwap_CrossCcyInit_4(
			w.market.c_str(), &start, &mat, "EUR", &missing, &zero, "Q", "MM", "USD",
			&missing, &zero, "Q", "MM", "2EUR", "EUR", &roll, &info, &missing, &missing));
		nxtest::Check(crossOut.ok(), std::string("and CrossCcyInit takes both left out: ")
										 + crossOut.error);
	}

	void CrossCurrencyDoesNotFoldItsCurrencies()
	{
		nxtest::Section("nxSwap.CrossCcyInit");
		Handles::Instance().Clear();

		const nxtest::World w = nxtest::BuildWorld();
		const Oper missing = Oper::Missing();	// RecNotional / PayNotional left out

		const Oper start = Oper::Str("0D");
		const Oper mat = Oper::Str("5Y");
		const Oper info = Oper::Str("xccy");
		const Oper index = Oper::Str("EURIBOR");
		const Oper zero = Oper::Num(0.0);
		const Oper roll = Oper::Str("m");

		// EUR floating against USD fixed: the test world has no USD index.
		const Result upper = Take(nxSwap_CrossCcyInit_4(
			w.market.c_str(), &start, &mat, "EUR", &index, &zero, "Q", "MM", "USD",
			&missing, &zero, "A", "MM", "2EUR", "EUR", &roll, &info, &missing, &missing));
		nxtest::Check(upper.ok(), std::string("it builds: ") + upper.error);
		nxtest::Check(std::string(upper.value.handle_type()) == "NxSwapPtr",
			"returning a swap handle");

		// Asserted as CURRENT behaviour. Every other function that reads a
		// currency upper-cases it first; this one does not, so a sheet
		// holding "eur" works in nxSwap.VanillaInit and produces a swap with
		// a currency nothing else will match here. A known issue.
		const Result lower = Take(nxSwap_CrossCcyInit_4(
			w.market.c_str(), &start, &mat, "eur", &index, &zero, "Q", "MM", "usd",
			&missing, &zero, "A", "MM", "2EUR", "EUR", &roll, &info, &missing, &missing));
		nxtest::Check(lower.ok(), std::string("a lower-case currency also builds: ")
									  + lower.error);

		// ...and the difference shows the moment the curve set is asked for
		// that currency's discounting.
		const Oper leg0 = Oper::Num(0);
		const Oper spot = Oper::Str("");
		const Result priced = Take(nxSwap_CalcPV01_4(upper.handle_key.c_str(),
													  w.glob.c_str(), &leg0, &spot));
		nxtest::Check(priced.ok(), std::string("the upper-case one prices: ") + priced.error);

		const Result unpriced = Take(nxSwap_CalcPV01_4(lower.handle_key.c_str(),
														w.glob.c_str(), &leg0, &spot));
		nxtest::Check(!unpriced.ok(),
			"while the lower-case one has a currency the curve set does not know");
	}

	/// First notional of a leg, read back through nxSwap.CalcCancellation; -1 on failure.
	double FirstNotional(const nxtest::World & w, const Result & swap, int leg)
	{
		const Result cancel = Take(nxSwap_CalcCancellation_4(
			swap.handle_key.c_str(), w.glob.c_str(), nxtest::Today() + 365));
		if(!cancel.ok())
			return -1.0;
		const Oper row = Oper::Bool(true);
		const std::vector<double> n =
			Take(nxSwapCancelRes_LegNotionals_4(cancel.handle_key.c_str(), leg, &row))
				.value.numbers();
		return n.empty() ? -1.0 : n.front();
	}

	void StandardSwapTakesOneNotional()
	{
		nxtest::Section("nxSwap.SwapInit: a standard swap, one currency, one notional");
		Handles::Instance().Clear();

		const nxtest::World w = nxtest::BuildWorld();
		const Oper start = Oper::Str("0D");
		const Oper mat = Oper::Str("5Y");
		const Oper info = Oper::Str("");
		const Oper index = Oper::Str("EURIBOR");
		const Oper margin = Oper::Num(0.001);
		const Oper zero = Oper::Num(0.0);
		const Oper roll = Oper::Str("m");
		const Oper missing = Oper::Missing();
		const Oper notional = Oper::Num(10000000.0);
		const Oper negative = Oper::Num(-1.0);

		// Float/float basis: EURIBOR + 10bp against EURIBOR flat, both
		// quarterly (the test world strips the 3M index only).
		const Result basis = Take(nxSwap_SwapInit_4(
			w.market.c_str(), "eur", &start, &mat, &index, &margin, "Q", "MM",
			&index, &zero, "Q", "MM", "2EUR", "EUR", &roll, &info, &notional));
		nxtest::Check(basis.ok(), std::string("a basis swap builds: ") + basis.error);
		const Result basisCancel = Take(nxSwap_CalcCancellation_4(
			basis.handle_key.c_str(), w.glob.c_str(), nxtest::Today() + 365));
		nxtest::Check(basisCancel.ok(), std::string("and it prices: ") + basisCancel.error);
		nxtest::CheckClose(FirstNotional(w, basis, 0), 10000000.0, 1e-6, "the receive leg has Notional");
		nxtest::CheckClose(FirstNotional(w, basis, 1), 10000000.0, 1e-6, "and so does the pay leg");
		const Oper leg1 = Oper::Num(1);
		const Result payIndex = Take(nxSwap_IndexName_4(basis.handle_key.c_str(), &leg1));
		nxtest::Check(payIndex.ok() && payIndex.value.text() == "EURIBOR",
			"both legs float: " + (payIndex.ok() ? payIndex.value.text() : payIndex.error));

		const Result fixedFixed = Take(nxSwap_SwapInit_4(
			w.market.c_str(), "EUR", &start, &mat, &missing, &margin, "A", "MM",
			&missing, &zero, "A", "MM", "2EUR", "EUR", &roll, &info, &missing));
		nxtest::Check(fixedFixed.ok(), std::string("fixed/fixed builds: ") + fixedFixed.error);
		nxtest::CheckClose(FirstNotional(w, fixedFixed, 1), 1.0, 1e-12, "left out, the notional is 1");

		const Result refused = Take(nxSwap_SwapInit_4(
			w.market.c_str(), "EUR", &start, &mat, &missing, &margin, "A", "MM",
			&index, &zero, "Q", "MM", "2EUR", "EUR", &roll, &info, &negative));
		nxtest::Check(!refused.ok() && refused.error.find("swap notional") != std::string::npos,
			"a negative Notional is refused: " + refused.error);
	}

	void CrossCurrencyTakesOneNotionalPerLeg()
	{
		nxtest::Section("nxSwap.CrossCcyInit: two currencies, two notionals");
		Handles::Instance().Clear();

		// Reason: the test world prices EUR only, so the notionals of a
		// EUR/USD swap are read back in test_swap_cross_ccy.cpp, on the core;
		// here: it builds, and the add-in's refusals reach the sheet.
		const nxtest::World w = nxtest::BuildWorld();
		const Oper start = Oper::Str("0D");
		const Oper mat = Oper::Str("5Y");
		const Oper info = Oper::Str("");
		const Oper index = Oper::Str("EURIBOR");
		const Oper zero = Oper::Num(0.0);
		const Oper roll = Oper::Str("m");
		const Oper missing = Oper::Missing();
		const Oper rec = Oper::Num(10000000.0);
		const Oper pay = Oper::Num(10850000.0);
		const Oper negative = Oper::Num(-1.0);

		const Result both = Take(nxSwap_CrossCcyInit_4(
			w.market.c_str(), &start, &mat, "EUR", &index, &zero, "Q", "MM", "USD",
			&missing, &zero, "A", "MM", "2EUR", "EUR", &roll, &info, &rec, &pay));
		nxtest::Check(both.ok(), std::string("EUR/USD builds with two notionals: ") + both.error);

		const Result oneCcy = Take(nxSwap_CrossCcyInit_4(
			w.market.c_str(), &start, &mat, "EUR", &missing, &zero, "A", "MM", "eur",
			&index, &zero, "Q", "MM", "2EUR", "EUR", &roll, &info, &rec, &rec));
		nxtest::Check(!oneCcy.ok() && oneCcy.error.find("two different currencies") != std::string::npos
					  && oneCcy.error.find("nxSwap.SwapInit") != std::string::npos,
			"one currency is refused, pointing to nxSwap.SwapInit: " + oneCcy.error);

		const Result refused = Take(nxSwap_CrossCcyInit_4(
			w.market.c_str(), &start, &mat, "EUR", &index, &zero, "Q", "MM", "USD",
			&missing, &zero, "A", "MM", "2EUR", "EUR", &roll, &info, &rec, &negative));
		nxtest::Check(!refused.ok() && refused.error.find("pay leg notional") != std::string::npos,
			"a negative PayNotional is refused, naming the pay leg: " + refused.error);
	}
}

int main()
{
	nxtest::Run("BuildsAVanillaSwap", BuildsAVanillaSwap);
	nxtest::Run("DatesFollowTheTenor", DatesFollowTheTenor);
	nxtest::Run("ParRateIsTheCurveRate", ParRateIsTheCurveRate);
	nxtest::Run("SensitivityAndPv01AgreeUpToScale", SensitivityAndPv01AgreeUpToScale);
	nxtest::Run("SensiTypeChoosesTheOrigin", SensiTypeChoosesTheOrigin);
	nxtest::Run("StartTenorWithEndDateIsRefused", StartTenorWithEndDateIsRefused);
	nxtest::Run("BlankStartIsSpot", BlankStartIsSpot);
	nxtest::Run("IndexesMayBeLeftOut", IndexesMayBeLeftOut);
	nxtest::Run("CrossCurrencyDoesNotFoldItsCurrencies", CrossCurrencyDoesNotFoldItsCurrencies);
	nxtest::Run("StandardSwapTakesOneNotional", StandardSwapTakesOneNotional);
	nxtest::Run("CrossCurrencyTakesOneNotionalPerLeg", CrossCurrencyTakesOneNotionalPerLeg);

	return nxtest::Report("test_xll_swaps");
}
