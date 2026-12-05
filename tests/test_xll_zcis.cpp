// Zero-coupon inflation swaps through the generated Excel layer.
//
// A zero-coupon inflation swap's fixed rate is quoted compounded annually: the
// fixed leg pays N * ((1 + r)^t - 1) at maturity. nxSwap.CalcFixRate always
// got that right, but the PV paths multiplied the quoted rate straight into
// Coverage(i) * rate * N -- simple interest -- so the two disagreed everywhere
// except 1Y. A 10Y swap struck at its own par rate showed a PV of about -2%
// of notional through nxPortfolio.CalcPv. NxSwapLeg::CouponFixRate is the fix.
//
// Three checks:
//
//   * a swap at its own par rate is worth zero, from 1Y (which was always
//     right, and is the edge case) out to 30Y;
//   * an off-par swap is worth the compounded fixed-leg difference, computed
//     here from the discount factor and the 30/360 year fraction rather than
//     by any NitroX pricing function;
//   * the cancellation path agrees with CalcPv, since it is a separate path
//     to the leg PV and could carry the same defect.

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
	const double kNotional = 1e7;
	const double kZcRate = 0.025;	///< flat zero-coupon inflation swap quote

	std::string Must(const Result & r, const char* what)
	{
		nxtest::Check(r.ok(), std::string(what) + ": " + r.error);
		return r.handle_key;
	}

	double Number(const Result & r, const std::string & what)
	{
		nxtest::Check(r.ok(), what + ": " + r.error);
		return r.ok() ? r.value.number() : 0.0;
	}

	/// The EUR world plus a zero-coupon HICP index stripped on its discount curve.
	struct ZcWorld
	{
		nxtest::World w;
		std::string market;	///< carries HICPZ's conventions
		std::string glob;	///< carries the stripped HICPZ index
	};

	ZcWorld BuildZcWorld()
	{
		ZcWorld zw;
		zw.w = nxtest::BuildWorld();
		const Oper info = Oper::Str("");
		const Oper missing = Oper::Missing();

		// Zero-coupon conventions throughout: "Z" basis, "Z" frequencies.
		const std::string param =
			Must(Take(nxParam_CreateIndex_4("EUR", "HICPZ", "EUR", "0EUR", "m", "Z", 370, "Z",
											"z", "z", "Z", "z", "z", &missing, &info)),
				 "nxParam.CreateIndex for HICPZ");

		const std::vector<std::string> tenors{"1Y", "2Y", "5Y", "10Y", "30Y"};
		const Oper t = Oper::Col(tenors);
		const Oper q = Oper::Col(std::vector<double>(tenors.size(), kZcRate));
		const Oper interp = Oper::Bool(false);
		const Oper pubDates = Oper::Col(std::vector<double>{
			static_cast<double>(nxtest::Today() - 365),
			static_cast<double>(nxtest::Today())});
		const Oper pubValues = Oper::Col(std::vector<double>{100.0, 102.0});
		const std::string data =
			Must(Take(nxData_InflationIndex_4(param.c_str(), 3, "Z", &interp, &t, &q,
											  &pubDates, &pubValues, &info)),
				 "nxData.InflationIndex");

		const Oper seasonality = Oper::Col(std::vector<double>(12, 0.0));
		const std::string index =
			Must(Take(nxStrip_BuildInflationIndex_4(zw.w.discount.c_str(), data.c_str(),
													&seasonality, &info)),
				 "nxStrip.BuildInflationIndex");

		const Oper discount = Oper::Str(zw.w.discount);
		const Oper locs = Oper::Col(std::vector<std::string>{index});
		const std::string ccyIndexes =
			Must(Take(nxStrip_BuildCcyIndexes_4(&discount, &locs, &info)), "BuildCcyIndexes");
		const Oper ccyIndexesVect = Oper::Col(std::vector<std::string>{ccyIndexes});
		zw.glob = Must(Take(nxStrip_BuildGlobalIndex_4(&ccyIndexesVect, &info)),
					   "BuildGlobalIndex");

		const Oper params = Oper::Col(std::vector<std::string>{zw.w.indexParam, param});
		const std::string ccy =
			Must(Take(nxParam_CreateCcy_4("EUR", &params, "EURIBOR", &info)), "CreateCcy");
		const std::string option =
			Must(Take(nxParam_CreateIrOption_4("EUR", zw.w.indexParam.c_str(), "C", "S", &info)),
				 "CreateIrOption");
		const Oper ccys = Oper::Col(std::vector<std::string>{ccy});
		const Oper options = Oper::Col(std::vector<std::string>{option});
		const Oper today = Oper::Num(static_cast<double>(nxtest::Today()));
		zw.market = Must(Take(nxParam_CreateMarket_4("EOD", &today, &ccys, &options, &info)),
						 "CreateMarket");
		return zw;
	}

	/// A zero-coupon HICPZ swap from today; positive notional receives fixed.
	std::string MakeZcis(const ZcWorld & zw, const std::string & mat, double rate,
						 double notional)
	{
		const Oper start = Oper::Num(static_cast<double>(nxtest::Today()));
		const Oper m = Oper::Str(mat);
		const Oper index = Oper::Str("HICPZ");
		const Oper z = Oper::Str("Z");
		const Oper blank = Oper::Missing();
		const Oper info = Oper::Str("");
		const Oper r = Oper::Num(rate);
		const Oper n = Oper::Num(notional);
		return Must(Take(nxSwap_VanillaInit_4(zw.market.c_str(), "EUR", &start, &m, &index, &z,
											  &z, &z, &z, &blank, &info, &r, &n)),
					"nxSwap.VanillaInit (ZC)");
	}

	double ParRate(const ZcWorld & zw, const std::string & swap)
	{
		const Oper fixedLeg = Oper::Num(0);
		return Number(Take(nxSwap_CalcFixRate_4(swap.c_str(), zw.glob.c_str(), &fixedLeg)),
					  "CalcFixRate");
	}

	/// The swap's PV through nxPortfolio.CalcPv, the path the demo workbook uses.
	double PortfolioPv(const ZcWorld & zw, const std::string & swap)
	{
		const Oper info = Oper::Str("");
		const std::string cpty =
			Must(Take(nxPortfolio_CreateCounterparty_4("ACME", &info)), "counterparty");
		const Oper inst = Oper::Str(swap);
		const std::string trade =
			Must(Take(nxPortfolio_CreateTrade_4(cpty.c_str(), &inst, &info)), "trade");
		const Oper trades = Oper::Col(std::vector<std::string>{trade});
		const std::string book =
			Must(Take(nxPortfolio_CreatePortfolio_4("BOOK", &trades, &info)), "portfolio");
		const Oper pricer = Oper::Str(zw.glob);
		const std::string wallet =
			Must(Take(nxPortfolio_CalcPv_4(book.c_str(), &pricer, nxtest::Today())), "CalcPv");
		const Oper rowWise = Oper::Bool(true);
		const Result amounts = Take(nxWallet_Amounts_4(wallet.c_str(), &rowWise));
		nxtest::Check(amounts.ok(), std::string("Amounts: ") + amounts.error);
		return amounts.ok() ? amounts.value.numbers()[0] : 0.0;
	}

	void AZeroCouponSwapAtParIsWorthNothing()
	{
		Handles::Instance().Clear();
		const ZcWorld zw = BuildZcWorld();

		// Reason: 1Y is the edge case -- simple and compounded agree over one
		// 30/360 year, which is why the defect never showed there -- and the
		// longer tenors are where it did, growing with maturity.
		for(const std::string mat : {"1Y", "2Y", "5Y", "10Y", "30Y"})
		{
			const double par = ParRate(zw, MakeZcis(zw, mat, 0.0, kNotional));
			// Reason: exact to 1e-10 at every tenor, including 2Y and 30Y, whose
			// maturities fall on a Saturday in this world. Converting each quote
			// Z -> BB over the unadjusted maturity and the par rate over the
			// adjusted one would leave those two tenors ~0.017bp off their quote.
			nxtest::CheckClose(par, kZcRate, 1e-10,
				mat + " par rate reprices the flat quote the index was stripped from");
			const double pv = PortfolioPv(zw, MakeZcis(zw, mat, par, kNotional));
			nxtest::CheckClose(pv, 0.0, 1e-6,
				mat + " ZC swap struck at its par rate is worth zero through CalcPv");
		}
	}

	void AnOffParSwapIsWorthTheCompoundedDifference()
	{
		Handles::Instance().Clear();
		const ZcWorld zw = BuildZcWorld();

		const double par = ParRate(zw, MakeZcis(zw, "10Y", 0.0, kNotional));
		const double strike = par + 0.0010;	// receive 10bp over par
		const std::string swap = MakeZcis(zw, "10Y", strike, kNotional);

		const Oper fixedLeg = Oper::Num(0);
		const long start = static_cast<long>(
			Number(Take(nxSwap_StartDate_4(swap.c_str(), &fixedLeg)), "StartDate"));
		const long end = static_cast<long>(
			Number(Take(nxSwap_EndDate_4(swap.c_str(), &fixedLeg)), "EndDate"));
		const Oper curve = Oper::Str(zw.w.discount);
		const Oper missing = Oper::Missing();
		const double df =
			Number(Take(nxStrip_DiscountFactor_4(&curve, &missing, end, &missing)), "DF");

		NitroX::Date s, e;
		s.SetFromExcel(start);
		e.SetFromExcel(end);
		const double t = NitroX::Date::Coverage(s, e, "BB");

		// Reason: at par the two legs cancel, so what is left is the fixed leg's
		// extra compounded payout, received, discounted from maturity.
		const double expected =
			kNotional * df * (std::pow(1.0 + strike, t) - std::pow(1.0 + par, t));
		nxtest::CheckClose(PortfolioPv(zw, swap), expected, 1e-4,
			"10bp over par on a 10Y receiver is worth the compounded payout difference");

		const double payer = PortfolioPv(zw, MakeZcis(zw, "10Y", strike, -kNotional));
		nxtest::CheckClose(payer, -expected, 1e-4, "and the payer is worth exactly minus that");
	}

	void CancellationAgreesWithCalcPv()
	{
		Handles::Instance().Clear();
		const ZcWorld zw = BuildZcWorld();

		const double par = ParRate(zw, MakeZcis(zw, "10Y", 0.0, kNotional));
		const std::string swap = MakeZcis(zw, "10Y", par + 0.0010, kNotional);
		const std::string res = Must(Take(nxSwap_CalcCancellation_4(swap.c_str(),
			zw.glob.c_str(), nxtest::Today())), "CalcCancellation");

		const long legs = static_cast<long>(
			Number(Take(nxSwapCancelRes_NumberOfLegs_4(res.c_str())), "legs"));
		double total = 0.0;
		for(long leg = 0; leg < legs; ++leg)
			total += Number(Take(nxSwapCancelRes_LegCancelValue_4(res.c_str(), leg)), "value")
				   * Number(Take(nxSwapCancelRes_LegCoef_4(res.c_str(), leg)), "coef");

		nxtest::CheckClose(total, PortfolioPv(zw, swap), 1e-4,
			"the cancellation path values the ZC fixed leg the same way as CalcPv");

		const Oper row = Oper::Bool(true);
		const Result fixRates = Take(nxSwapCancelRes_LegFixRates_4(res.c_str(), 0, &row));
		nxtest::Check(fixRates.ok(), std::string("LegFixRates: ") + fixRates.error);
		if(fixRates.ok())
			nxtest::CheckClose(fixRates.value.numbers()[0], par + 0.0010, 1e-15,
				"but the report still shows the rate as quoted, not its simple equivalent");
	}

	/// A ZC swap between two explicit dates (a past start makes it seasoned).
	std::string MakeZcisDated(const ZcWorld & zw, long start, long mat, double rate,
							  double notional)
	{
		const Oper s = Oper::Num(static_cast<double>(start));
		const Oper m = Oper::Num(static_cast<double>(mat));
		const Oper index = Oper::Str("HICPZ");
		const Oper z = Oper::Str("Z");
		const Oper blank = Oper::Missing();
		const Oper info = Oper::Str("");
		const Oper r = Oper::Num(rate);
		const Oper n = Oper::Num(notional);
		return Must(Take(nxSwap_VanillaInit_4(zw.market.c_str(), "EUR", &s, &m, &index, &z,
											  &z, &z, &z, &blank, &info, &r, &n)),
					"nxSwap.VanillaInit (seasoned ZC)");
	}

	void ASeasonedSwapHasAParRateAndAPv01()
	{
		Handles::Instance().Clear();
		const ZcWorld zw = BuildZcWorld();

		// Reason: started six months ago, so its base CPI is published history.
		// A seasoned swap must still have a par rate, a PV01 and a non-zero
		// annuity, rather than being refused as "start date in the past".
		const long start = nxtest::Today() - 182;
		const long mat = start + 5 * 365;
		const Oper fixedLeg = Oper::Num(0);
		const Result par = Take(nxSwap_CalcFixRate_4(
			MakeZcisDated(zw, start, mat, 0.0, kNotional).c_str(), zw.glob.c_str(), &fixedLeg));
		nxtest::Check(par.ok(), std::string("a seasoned ZC swap has a par rate: ") + par.error);
		if(!par.ok())
			return;
		const double k = par.value.number();
		nxtest::Check(k > 0.0 && k < 0.10, "and it is a plausible rate");

		const std::string atPar = MakeZcisDated(zw, start, mat, k, kNotional);
		nxtest::CheckClose(PortfolioPv(zw, atPar), 0.0, 1e-6,
			"struck at that par rate, the seasoned swap is worth zero through CalcPv");

		// Reason: PV01 is first-order -- a 0.01bp central difference scaled to
		// 1bp, the house convention -- so it is compared with the PV's own
		// central difference at the same size, x100. (A one-sided 1bp step would
		// be ~2e-4 relative above this at 5Y.)
		const Oper sensiType = Oper::Str("S");
		const Result pv01 = Take(nxSwap_CalcPV01_4(atPar.c_str(), zw.glob.c_str(), &fixedLeg,
												   &sensiType));
		nxtest::Check(pv01.ok(), std::string("a seasoned ZC swap has a PV01: ") + pv01.error);
		const double up = PortfolioPv(zw, MakeZcisDated(zw, start, mat, k + 0.0000005, kNotional));
		const double dn = PortfolioPv(zw, MakeZcisDated(zw, start, mat, k - 0.0000005, kNotional));
		if(pv01.ok())
			nxtest::CheckCloseRel(pv01.value.number(), (up - dn) * 100.0, 1e-6,
				"and it equals the PV's first-order change per bp (0.01bp x 100)");
	}
}

int main()
{
	nxtest::Run("AZeroCouponSwapAtParIsWorthNothing", AZeroCouponSwapAtParIsWorthNothing);
	nxtest::Run("AnOffParSwapIsWorthTheCompoundedDifference",
				AnOffParSwapIsWorthTheCompoundedDifference);
	nxtest::Run("CancellationAgreesWithCalcPv", CancellationAgreesWithCalcPv);
	nxtest::Run("ASeasonedSwapHasAParRateAndAPv01", ASeasonedSwapHasAParRateAndAPv01);
	return nxtest::Report("test_xll_zcis");
}
