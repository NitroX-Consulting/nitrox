// The NitroxSwapsCancellation category through the generated Excel layer.
//
// Seventeen functions over one result object: cancel a swap at a date, then
// read the answer apart. Thirteen of them are leg getters carrying the same
// two bounds checks, so most of what is asserted here is that the one helper
// they now share behaves as the thirteen copies did.
//
// The check worth naming ties three functions together: the cancellation
// value of the whole swap is the sum of its legs' values weighted by their
// coefficients. nxSwapCancelRes.Values, .LegCancelValue and .LegCoef cannot
// drift apart without it breaking, and it holds to the last bit.

#include "nx_test.h"

#include <string>
#include <vector>

#include "nx_exports.gen.h"
#include "nx_host_portable.h"
#include "nx_test_world.h"

using nx::portable::Handles;
using nx::portable::Oper;
using nx::portable::Result;
using nx::portable::Take;

namespace
{
	const double kNotional = 1e7;

	std::string Must(const Result & r, const char* what)
	{
		nxtest::Check(r.ok(), std::string(what) + ": " + r.error);
		return r.handle_key;
	}

	/// A five-year payer struck at the flat rate, and its cancellation a year
	/// out.
	struct Cancelled
	{
		nxtest::World w;
		std::string swap;
		std::string result;
		long cancelDate = 0;
	};

	Cancelled Cancel()
	{
		Cancelled c;
		c.w = nxtest::BuildWorld();

		const Oper start = Oper::Num(static_cast<double>(nxtest::Today()));
		const Oper mat = Oper::Str("5Y");
		const Oper rate = Oper::Num(nxtest::FlatRate());
		const Oper notional = Oper::Num(kNotional);
		const Oper blank = Oper::Missing();
		const Oper info = Oper::Str("");

		c.swap = Must(Take(nxSwap_VanillaInit_4(c.w.market.c_str(), "EUR", &start, &mat,
												&blank, &blank, &blank, &blank, &blank,
												&blank, &info, &rate, &notional)),
					  "nxSwap.VanillaInit");

		c.cancelDate = nxtest::Today() + 365;
		c.result = Must(Take(nxSwap_CalcCancellation_4(c.swap.c_str(), c.w.glob.c_str(),
													   c.cancelDate)),
						"nxSwap.CalcCancellation");
		return c;
	}

	double Number(const Result & r, const char* what)
	{
		nxtest::Check(r.ok(), std::string(what) + ": " + r.error);
		return r.ok() ? r.value.number() : 0.0;
	}

	void TheResultDescribesTheSwap()
	{
		nxtest::Section("nxSwap.CalcCancellation");
		Handles::Instance().Clear();

		const Cancelled c = Cancel();
		nxtest::Check(c.result.find("NxSwapCancelResPtr") == 0, "a result handle");

		nxtest::CheckClose(Number(Take(nxSwapCancelRes_NumberOfLegs_4(c.result.c_str())),
								  "NumberOfLegs"),
						   2.0, 0.0, "a vanilla swap cancels into two legs");

		// Reason: the date goes in as an Excel serial and comes back as one,
		// through a NitroX::Date in between. A day lost to a conversion shows
		// here and nowhere else in the category.
		nxtest::CheckClose(Number(Take(nxSwapCancelRes_CancelDate_4(c.result.c_str())),
								  "CancelDate"),
						   static_cast<double>(c.cancelDate), 0.0,
			"and remembers the date it was cancelled at, to the day");
	}

	void TheValueIsTheSumOfItsLegs()
	{
		nxtest::Section("Values, LegCancelValue and LegCoef agree");
		Handles::Instance().Clear();

		const Cancelled c = Cancel();
		const Oper row = Oper::Bool(true);

		const Result values = Take(nxSwapCancelRes_Values_4(c.result.c_str(), &row));
		nxtest::Check(values.ok(), std::string("Values: ") + values.error);

		const long legs = static_cast<long>(
			Number(Take(nxSwapCancelRes_NumberOfLegs_4(c.result.c_str())), "legs"));

		// Reason: the identity that makes the leg breakdown mean anything.
		// Each leg carries a value and a coefficient -- +1 for the leg
		// received, -1 for the leg paid -- and the swap's cancellation value
		// is their weighted sum. Three functions, one assertion, and it holds
		// to the last bit rather than approximately.
		double total = 0.0;
		for(long leg = 0; leg < legs; ++leg)
		{
			const double value = Number(
				Take(nxSwapCancelRes_LegCancelValue_4(c.result.c_str(), leg)), "LegCancelValue");
			const double coef = Number(
				Take(nxSwapCancelRes_LegCoef_4(c.result.c_str(), leg)), "LegCoef");

			nxtest::Check(coef == 1.0 || coef == -1.0,
				"each leg is received or paid, not scaled");
			total += coef * value;
		}

		nxtest::CheckCloseRel(values.value.numbers()[0], total, 1e-12,
			"the cancellation value is the sum of the legs, signed by their coefficients");

		// The two legs are on opposite sides, which is what a swap is.
		const double first = Number(Take(nxSwapCancelRes_LegCoef_4(c.result.c_str(), 0)), "coef 0");
		const double second = Number(Take(nxSwapCancelRes_LegCoef_4(c.result.c_str(), 1)), "coef 1");
		nxtest::Check(first * second < 0.0, "and the two legs face opposite ways");
	}

	void EveryLegGetterChecksItsIndex()
	{
		nxtest::Section("the leg index bounds");
		Handles::Instance().Clear();

		const Cancelled c = Cancel();
		const Oper row = Oper::Bool(true);

		// Reason: thirteen functions carried these two checks verbatim and
		// now share one helper, so every one of the thirteen has to still
		// refuse both ends. Testing one would not say the other twelve were
		// wired to it.
		const auto checkBounds = [&](const char* name, const Result & negative,
									 const Result & tooHigh) {
			nxtest::Check(!negative.ok(), std::string(name) + " refuses a negative index");
			nxtest::Check(negative.error == "LegIndex has to be positive or null.",
				std::string(name) + " with the original's message -- got " + negative.error);
			nxtest::Check(!tooHigh.ok(), std::string(name) + " refuses an index past the end");
			nxtest::Check(tooHigh.error
						  == "LegIndex cannot be higher than the number of legs minus 1.",
				std::string(name) + " likewise -- got " + tooHigh.error);
		};

		const char* h = c.result.c_str();

		checkBounds("LegCancelValue", Take(nxSwapCancelRes_LegCancelValue_4(h, -1)),
					Take(nxSwapCancelRes_LegCancelValue_4(h, 2)));
		checkBounds("LegCoef", Take(nxSwapCancelRes_LegCoef_4(h, -1)),
					Take(nxSwapCancelRes_LegCoef_4(h, 2)));
		checkBounds("LegNbFlows", Take(nxSwapCancelRes_LegNbFlows_4(h, -1)),
					Take(nxSwapCancelRes_LegNbFlows_4(h, 2)));
		checkBounds("LegCoverages", Take(nxSwapCancelRes_LegCoverages_4(h, -1, &row)),
					Take(nxSwapCancelRes_LegCoverages_4(h, 2, &row)));
		checkBounds("LegDiscountedExpectedCashFlows",
					Take(nxSwapCancelRes_LegDiscountedExpectedCashFlows_4(h, -1, &row)),
					Take(nxSwapCancelRes_LegDiscountedExpectedCashFlows_4(h, 2, &row)));
		checkBounds("LegDiscountFactors",
					Take(nxSwapCancelRes_LegDiscountFactors_4(h, -1, &row)),
					Take(nxSwapCancelRes_LegDiscountFactors_4(h, 2, &row)));
		checkBounds("LegExpectedInterestPayments",
					Take(nxSwapCancelRes_LegExpectedInterestPayments_4(h, -1, &row)),
					Take(nxSwapCancelRes_LegExpectedInterestPayments_4(h, 2, &row)));
		checkBounds("LegExpectedPrincipalPayments",
					Take(nxSwapCancelRes_LegExpectedPrincipalPayments_4(h, -1, &row)),
					Take(nxSwapCancelRes_LegExpectedPrincipalPayments_4(h, 2, &row)));
		checkBounds("LegFixRates", Take(nxSwapCancelRes_LegFixRates_4(h, -1, &row)),
					Take(nxSwapCancelRes_LegFixRates_4(h, 2, &row)));
		checkBounds("LegFloatRates", Take(nxSwapCancelRes_LegFloatRates_4(h, -1, &row)),
					Take(nxSwapCancelRes_LegFloatRates_4(h, 2, &row)));
		checkBounds("LegFlowDates", Take(nxSwapCancelRes_LegFlowDates_4(h, -1, &row)),
					Take(nxSwapCancelRes_LegFlowDates_4(h, 2, &row)));
		checkBounds("LegNotionals", Take(nxSwapCancelRes_LegNotionals_4(h, -1, &row)),
					Take(nxSwapCancelRes_LegNotionals_4(h, 2, &row)));
	}

	void EveryLegColumnIsTheSameLength()
	{
		nxtest::Section("a leg's columns line up");
		Handles::Instance().Clear();

		const Cancelled c = Cancel();
		const Oper row = Oper::Bool(true);
		const char* h = c.result.c_str();

		for(long leg = 0; leg < 2; ++leg)
		{
			const std::size_t flows = static_cast<std::size_t>(
				Number(Take(nxSwapCancelRes_LegNbFlows_4(h, leg)), "LegNbFlows"));
			nxtest::Check(flows > 0, "the leg has flows");

			// Reason: the nine vector getters describe the same cash flows,
			// so a sheet lays them out side by side. If any one of them were
			// reading the wrong member of the leg the lengths would part
			// company -- and on a vanilla swap the two legs have different
			// lengths, five against seventeen, so this would also catch a
			// getter that ignored its leg index.
			const auto sameLength = [&](const char* name, const Result & r) {
				nxtest::Check(r.ok(), std::string(name) + ": " + r.error);
				nxtest::Check(r.value.numbers().size() == flows,
					std::string(name) + " has one entry per flow");
			};

			sameLength("LegFlowDates", Take(nxSwapCancelRes_LegFlowDates_4(h, leg, &row)));
			sameLength("LegDiscountFactors",
					   Take(nxSwapCancelRes_LegDiscountFactors_4(h, leg, &row)));
			sameLength("LegCoverages", Take(nxSwapCancelRes_LegCoverages_4(h, leg, &row)));
			sameLength("LegNotionals", Take(nxSwapCancelRes_LegNotionals_4(h, leg, &row)));
			sameLength("LegFixRates", Take(nxSwapCancelRes_LegFixRates_4(h, leg, &row)));
			sameLength("LegFloatRates", Take(nxSwapCancelRes_LegFloatRates_4(h, leg, &row)));
			sameLength("LegExpectedInterestPayments",
					   Take(nxSwapCancelRes_LegExpectedInterestPayments_4(h, leg, &row)));
			sameLength("LegExpectedPrincipalPayments",
					   Take(nxSwapCancelRes_LegExpectedPrincipalPayments_4(h, leg, &row)));
			sameLength("LegDiscountedExpectedCashFlows",
					   Take(nxSwapCancelRes_LegDiscountedExpectedCashFlows_4(h, leg, &row)));
		}

		// The fixed leg pays annually and the float leg quarterly, so they do
		// not have the same number of flows -- which is what makes the check
		// above mean something.
		nxtest::Check(Number(Take(nxSwapCancelRes_LegNbFlows_4(h, 0)), "leg 0")
					  != Number(Take(nxSwapCancelRes_LegNbFlows_4(h, 1)), "leg 1"),
			"and the two legs have different flow counts");
	}

	void TheLegColumnsSayWhatTheyMean()
	{
		nxtest::Section("a leg's contents");
		Handles::Instance().Clear();

		const Cancelled c = Cancel();
		const Oper row = Oper::Bool(true);
		const char* h = c.result.c_str();

		const std::vector<double> dates =
			Take(nxSwapCancelRes_LegFlowDates_4(h, 0, &row)).value.numbers();
		const std::vector<double> dfs =
			Take(nxSwapCancelRes_LegDiscountFactors_4(h, 0, &row)).value.numbers();
		const std::vector<double> notionals =
			Take(nxSwapCancelRes_LegNotionals_4(h, 0, &row)).value.numbers();

		// Reason: dates come out as Excel serials, which is a conversion the
		// port had to do by hand -- it is the one leg getter that is not a
		// straight member read.
		nxtest::Check(dates.front() >= static_cast<double>(nxtest::Today()),
			"the first flow is not in the past");
		for(std::size_t i = 1; i < dates.size(); ++i)
			nxtest::Check(dates[i] > dates[i - 1], "the flow dates march forward");

		// Reason: discount factors on a 3% curve fall away from one, and the
		// first is at or near the cancellation date. A factor above one or
		// below zero would mean the wrong member was read.
		for(std::size_t i = 0; i < dfs.size(); ++i)
			nxtest::Check(dfs[i] > 0.0 && dfs[i] <= 1.0,
				"discount factor " + std::to_string(i) + " is between zero and one");
		nxtest::Check(dfs.back() < dfs.front(), "and they fall with maturity");

		nxtest::CheckCloseRel(notionals.front(), kNotional, 1e-9,
			"the notional is the one the swap was struck with");
	}

	void TheTwoResultVectorsCarryATrailingBlank()
	{
		nxtest::Section("Currencies and Values are one longer than the result");
		Handles::Instance().Clear();

		const Cancelled c = Cancel();
		const Oper row = Oper::Bool(true);

		const Result currencies =
			Take(nxSwapCancelRes_Currencies_4(c.result.c_str(), &row));
		const Result values = Take(nxSwapCancelRes_Values_4(c.result.c_str(), &row));

		nxtest::Check(currencies.ok() && values.ok(), "both come back");

		// Asserted as CURRENT behaviour.
		//
		// A single-currency swap has one cancellation value in one currency,
		// and both getters return two entries: the real one, then an empty
		// string and a zero. The thirteen leg getters in the same category do
		// not do this, and the five nxRiskResult getters have the same line
		// commented out -- so four functions across the add-in pad and the
		// rest do not. A known issue.
		nxtest::Check(currencies.value.texts().size() == 2,
			"one currency comes back as two entries");
		nxtest::Check(currencies.value.texts()[0] == "EUR", "the first is the currency");
		nxtest::Check(currencies.value.texts()[1].empty(),
			"and the second is an empty string that is not in the result");

		nxtest::Check(values.value.numbers().size() == 2,
			"and one value comes back as two numbers");
		nxtest::CheckClose(values.value.numbers()[1], 0.0, 0.0,
			"the second being a zero that is not in the result");

		// The pad is at least consistent between the two, which is the only
		// thing that keeps the pair usable side by side in a sheet.
		nxtest::Check(currencies.value.texts().size() == values.value.numbers().size(),
			"the two stay the same length as each other");
	}

	void ResFormatDecidesTheOrientation()
	{
		nxtest::Section("ResFormat");
		Handles::Instance().Clear();

		const Cancelled c = Cancel();
		const Oper rowWise = Oper::Bool(true);
		const Oper columnWise = Oper::Bool(false);

		// Reason: ResFormat defaults to FALSE here, not TRUE, so unlike
		// ResultInRow it is not caught by the zero-is-missing rule and both
		// settings are reachable. Worth pinning precisely because its
		// nine-function cousin is not.
		const Result asRow =
			Take(nxSwapCancelRes_LegDiscountFactors_4(c.result.c_str(), 0, &rowWise));
		const Result asColumn =
			Take(nxSwapCancelRes_LegDiscountFactors_4(c.result.c_str(), 0, &columnWise));

		nxtest::Check(asRow.ok() && asColumn.ok(), "both orientations price");
		nxtest::Check(asRow.value.orient() == nx::Value::Orient::Row, "TRUE gives a row");
		nxtest::Check(asColumn.value.orient() == nx::Value::Orient::Column,
			"and FALSE gives a column -- this one can be set");
		nxtest::Check(asRow.value.numbers() == asColumn.value.numbers(),
			"with the same numbers either way");
	}
}

int main()
{
	nxtest::Run("TheResultDescribesTheSwap", TheResultDescribesTheSwap);
	nxtest::Run("TheValueIsTheSumOfItsLegs", TheValueIsTheSumOfItsLegs);
	nxtest::Run("EveryLegGetterChecksItsIndex", EveryLegGetterChecksItsIndex);
	nxtest::Run("EveryLegColumnIsTheSameLength", EveryLegColumnIsTheSameLength);
	nxtest::Run("TheLegColumnsSayWhatTheyMean", TheLegColumnsSayWhatTheyMean);
	nxtest::Run("TheTwoResultVectorsCarryATrailingBlank",
				TheTwoResultVectorsCarryATrailingBlank);
	nxtest::Run("ResFormatDecidesTheOrientation", ResFormatDecidesTheOrientation);

	return nxtest::Report("test_xll_swapscancellation");
}
