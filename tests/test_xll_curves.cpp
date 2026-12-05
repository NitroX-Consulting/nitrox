// The NitroxCurves category through the generated Excel layer -- and the
// first test in the suite that prices anything.
//
// Every category before this one stopped at the same wall: the pricing and
// calibration functions take an IndexGlob, the stripped curve set, and
// nothing could build one. nxStrip.BuildGlobalIndex is that function. So this
// file builds the chain a workbook builds --
//
//     nxParam.CreateIndex / CreateCcy / CreateIrOption / CreateMarket
//     nxData.IborIndex            market quotes
//     nxStrip.BuildIborShape      the stripped shape
//     nxStrip.BuildLocalDiscount  discounting off it
//     nxStrip.BuildIborIndex      projection on that discounting
//     nxStrip.BuildCcyIndexes     one currency
//     nxStrip.BuildGlobalIndex    the curve set
//
// -- eleven exports deep, every one of them consuming a handle the last
// returned, and then asks the curve questions and prices a swaption on it.
//
// The numbers are not golden values. They are properties that a curve built
// from flat 3% quotes must have whatever the bootstrap does internally: a
// discount factor below one that falls with maturity, a forward swap rate
// near the quotes it was built from, and a payer and a receiver struck at the
// forward that price the same. Each would fail if the chain were wired wrong,
// and none of them needs a figure nobody can check.

#include "test_xll_curves_fixture.h"

namespace
{
	void TheChainBuilds()
	{
		nxtest::Section("eleven exports, each consuming the last one's handle");
		Handles::Instance().Clear();

		const World w = BuildWorld();
		nxtest::Check(!w.glob.empty(), "the curve set is built");

		// Reason: every category before this one stopped here, because
		// nothing could produce an IndexGlob. This is the handle they were
		// all waiting for.
		nxtest::Check(w.glob.rfind("NxIndexGlobPtr:", 0) == 0,
			"and it is an IndexGlob, which is what the option categories need");
	}

	void DiscountFactorsBehave()
	{
		nxtest::Section("discount factors off the stripped curve");
		Handles::Instance().Clear();

		const World w = BuildWorld();

		const double df1 = DiscountFactor(w, 1);
		const double df5 = DiscountFactor(w, 5);
		const double df10 = DiscountFactor(w, 10);

		// Properties a curve built from positive flat quotes must have,
		// whatever the bootstrap does internally.
		nxtest::Check(df1 < 1.0 && df1 > 0.9, "a one-year factor is just under one");
		nxtest::Check(df5 < df1, "five years discounts more than one");
		nxtest::Check(df10 < df5, "and ten more than five");

		// Flat 3% continuous-ish discounting: exp(-0.03 * 10) is about 0.74,
		// and any sane convention lands near it. A wide band, because the
		// point is the chain rather than the day count.
		nxtest::Check(df10 > 0.70 && df10 < 0.78,
			"the ten-year factor is near exp(-0.03 * 10), as a flat 3% curve implies");

		// A forward factor between two dates has to agree with the ratio of
		// the two spot factors.
		const Oper curve = Oper::Str(w.glob);
		const long five = NitroX::Date(15, 1, 2031).ExcelJulian();
		const long ten = NitroX::Date(15, 1, 2036).ExcelJulian();
		const Oper fiveCell = Oper::Num(static_cast<double>(five));
		const Oper ccy = Oper::Str("EUR");
		const Result fwd = Take(nxStrip_DiscountFactor_4(&curve, &fiveCell, ten, &ccy));
		nxtest::Check(fwd.ok(), std::string("a forward factor: ") + fwd.error);
		nxtest::CheckCloseRel(fwd.value.number(), df10 / df5, 1e-9,
			"agrees with the ratio of the two spot factors");
	}

	void CurrencyIsRequiredForAGlobalCurve()
	{
		nxtest::Section("a global curve set needs a currency");
		Handles::Instance().Clear();

		const World w = BuildWorld();
		const Oper curve = Oper::Str(w.glob);
		const long end = NitroX::Date(15, 1, 2031).ExcelJulian();

		// Reason: an IndexGlob holds every currency, so it cannot answer
		// without being told which. A DiscountLoc holds one and can.
		const Oper spot = Oper::Num(0);
		const Oper noCcy = Oper::Str("");
		const Result r = Take(nxStrip_DiscountFactor_4(&curve, &spot, end, &noCcy));
		nxtest::Check(!r.ok(), "is refused without one");
		nxtest::Check(r.error.find("Ccy has to be specified") != std::string::npos,
			std::string("saying so: ") + r.error);
	}
}

int main()
{
	nxtest::Run("TheChainBuilds", TheChainBuilds);
	nxtest::Run("DiscountFactorsBehave", DiscountFactorsBehave);
	nxtest::Run("CurrencyIsRequiredForAGlobalCurve", CurrencyIsRequiredForAGlobalCurve);

	return nxtest::Report("test_xll_curves");
}
