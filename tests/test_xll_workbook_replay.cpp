// A replay of the USD demo workbook's call pattern through the generated layer.
//
// Excel crashed intermittently on that workbook (access violation inside
// NitroX.xll, once a heap-corruption abort), and the crash surfaced when the
// workbook closed -- the signature of memory misused earlier and noticed when
// it is freed. An ASan build cannot be loaded into Excel (the runtime has to be
// there before the process allocates), but this executable can be fully
// instrumented, and the portable host runs the same adapters and library code.
//
// So this does what the workbook does, in the same shape: a SOFR curve with
// fixings, special-day Diracs, FOMC steps and futures; a CPI curve; spot,
// forward and seasoned swaps; a SOFR book and a CPI book; CalcShapeRisk on
// both; bumped-curve rebuilds; several "recalculations" that leave the old
// objects alive; and finally Handles::Clear, which runs every destructor the
// way closing the workbook does. Under ASan any misuse is reported with a
// stack; without it, the checks still pin that the sequence computes.

#include "nx_test.h"

#include <cmath>
#include <string>
#include <vector>

#include "NX_Date.h"
#include "nx_exports.gen.h"
#include "nx_host_portable.h"

using nx::portable::Handles;
using nx::portable::Oper;
using nx::portable::Result;
using nx::portable::Take;

namespace
{
	const NitroX::Date kToday(30, 11, 2026);

	long Serial(const NitroX::Date& d) { return d.ExcelJulian(); }

	std::string Must(const Result& r, const char* what)
	{
		if (!r.ok())
			throw std::string(what) + " failed: " + r.error;
		return r.handle_key;
	}

	double Num(const Result& r, const char* what)
	{
		if (!r.ok())
			throw std::string(what) + " failed: " + r.error;
		return r.value.number();
	}

	Oper Nums(const std::vector<double>& v) { return Oper::Col(v); }
	Oper Texts(const std::vector<std::string>& v) { return Oper::Col(v); }

	/// The two USD index parameters, the market and the history -- built once.
	struct Statics
	{
		std::string sofrParam, cpiParam, market;
		std::vector<double> fixDates, fixRates, pubDates, pubValues;
	};

	Statics BuildStatics()
	{
		const Oper missing = Oper::Missing();
		const Oper info = Oper::Str("");
		Statics s;
		// The Market sheet's spot date, through the wide entry point Excel uses.
		Num(Take(nxDate_AddBizzDays_12(Serial(kToday), L"2USD")), "AddBizzDays");
		s.sofrParam = Must(Take(nxParam_CreateIndex_4("USD", "SOFR", "USD", "2USD", "M", "MM", 370,
													  "MM", "A", "A", "MM", "A", "A", &missing,
													  &info)), "CreateIndex SOFR");
		s.cpiParam = Must(Take(nxParam_CreateIndex_4("USD", "USCPI", "USD", "2USD", "M", "Z", 370,
													 "Z", "Z", "Z", "Z", "Z", "Z", &missing,
													 &info)), "CreateIndex USCPI");
		const Oper params = Texts({s.sofrParam, s.cpiParam});
		const std::string ccy = Must(Take(nxParam_CreateCcy_4("USD", &params, "SOFR", &info)),
									 "CreateCcy");
		const Oper ccys = Texts({ccy});
		const Oper today = Oper::Num(static_cast<double>(Serial(kToday)));
		s.market = Must(Take(nxParam_CreateMarket_4("demo", &today, &ccys, &missing, &info)),
						"CreateMarket");

		// One year of weekday SOFR fixings, newest first, as the History sheet has.
		for (NitroX::Date d = kToday; Serial(d) > Serial(kToday) - 366;)
		{
			d.AddDay(-1);
			// Reason: weekday from the Excel serial (46356, 2026-11-30, is a
			// Monday and 46356 % 7 == 2), so Monday..Friday is 2..6.
			const long wd = Serial(d) % 7;
			if (wd >= 2 && wd <= 6)
			{
				s.fixDates.push_back(static_cast<double>(Serial(d)));
				s.fixRates.push_back(0.0363);
			}
		}
		// Three years of monthly CPI, oldest first.
		for (int i = 0; i < 36; ++i)
		{
			NitroX::Date m(1, 11, 2023);
			m.AddMonth(i);
			s.pubDates.push_back(static_cast<double>(Serial(m)));
			s.pubValues.push_back(307.05 * std::pow(1.028, i / 12.0));
		}
		return s;
	}

	/// One build of the whole curve set; `jumpBump` adds to the first Dirac rate.
	struct Curves
	{
		std::string shape, discount, glob;
	};

	Curves BuildCurves(const Statics& s, double jumpBump)
	{
		const Oper missing = Oper::Missing();
		const Oper info = Oper::Str("");
		const Oper tenors = Texts({"1W", "1M", "3Y", "5Y", "7Y", "10Y", "15Y", "20Y", "30Y"});
		const Oper quotes = Nums({0.0363, 0.0362, 0.0321, 0.033, 0.034, 0.0355, 0.037, 0.0375,
								  0.0365});
		const Oper diracDates = Nums({static_cast<double>(Serial(NitroX::Date(4, 1, 2027))),
									  static_cast<double>(Serial(NitroX::Date(1, 4, 2027))),
									  static_cast<double>(Serial(NitroX::Date(3, 1, 2028)))});
		const Oper diracRates = Nums({0.040583 + jumpBump, 0.002536, 0.030438});
		const Oper basis = Oper::Str("MM");
		const Oper steps = Nums({static_cast<double>(Serial(NitroX::Date(10, 12, 2026))),
								 static_cast<double>(Serial(NitroX::Date(28, 1, 2027))),
								 static_cast<double>(Serial(NitroX::Date(18, 3, 2027))),
								 static_cast<double>(Serial(NitroX::Date(17, 6, 2027)))});
		const Oper fixD = Nums(s.fixDates), fixR = Nums(s.fixRates);
		const Oper futS = Nums({static_cast<double>(Serial(NitroX::Date(16, 12, 2026))),
								static_cast<double>(Serial(NitroX::Date(17, 3, 2027))),
								static_cast<double>(Serial(NitroX::Date(16, 6, 2027))),
								static_cast<double>(Serial(NitroX::Date(15, 9, 2027)))});
		const Oper futE = Nums({static_cast<double>(Serial(NitroX::Date(17, 3, 2027))),
								static_cast<double>(Serial(NitroX::Date(16, 6, 2027))),
								static_cast<double>(Serial(NitroX::Date(15, 9, 2027))),
								static_cast<double>(Serial(NitroX::Date(15, 12, 2027)))});
		const Oper futQ = Nums({0.0358, 0.0338, 0.0320, 0.0308});
		const std::string ois = Must(Take(nxData_OisIndex_4(
			s.sofrParam.c_str(), 0.0363, &tenors, &quotes, &diracDates, &diracRates, &basis,
			&steps, &fixD, &fixR, &missing, &missing, &futS, &futE, &futQ, &info, &missing,
			&missing)),
			"OisIndex");

		Curves c;
		const Oper start = Oper::Num(static_cast<double>(Serial(kToday)));
		const Oper interp = Oper::Str("m");
		c.shape = Must(Take(nxStrip_BuildOisShape_4(ois.c_str(), &start, &missing, &interp,
													 &info)), "BuildOisShape");
		const Oper fundT = Texts({"1Y", "30Y"});
		const Oper fundQ = Nums({0.0, 0.0});
		c.discount = Must(Take(nxStrip_BuildLocalDiscount_4(c.shape.c_str(), &fundT, &fundQ, "A",
															"MM", &info)), "BuildLocalDiscount");
		const std::string sofr = Must(Take(nxStrip_BuildOisIndex_4(
			c.discount.c_str(), c.shape.c_str(), ois.c_str(), &info)), "BuildOisIndex");

		const Oper zcT = Texts({"1Y", "2Y", "5Y", "10Y", "20Y", "30Y"});
		const Oper zcQ = Nums({0.026, 0.025, 0.024, 0.0242, 0.0247, 0.0248});
		const Oper interpCpi = Oper::Bool(true);
		const Oper pubD = Nums(s.pubDates), pubV = Nums(s.pubValues);
		const std::string cpiData = Must(Take(nxData_InflationIndex_4(
			s.cpiParam.c_str(), 3, "Z", &interpCpi, &zcT, &zcQ, &pubD, &pubV, &info)),
			"InflationIndex");
		const Oper seasonality = Nums(std::vector<double>(12, 0.0));
		const std::string cpi = Must(Take(nxStrip_BuildInflationIndex_4(
			c.discount.c_str(), cpiData.c_str(), &seasonality, &info)), "BuildInflationIndex");

		const Oper disc = Oper::Str(c.discount);
		const Oper locs = Texts({sofr, cpi});
		const std::string ccyIdx = Must(Take(nxStrip_BuildCcyIndexes_4(&disc, &locs, &info)),
										"BuildCcyIndexes");
		const Oper ccyIdxV = Texts({ccyIdx});
		c.glob = Must(Take(nxStrip_BuildGlobalIndex_4(&ccyIdxV, &info)), "BuildGlobalIndex");
		return c;
	}

	std::string Swap(const Statics& s, const Oper& start, const Oper& mat, const char* index,
					 bool zc, double rate, double notional)
	{
		const Oper idx = Oper::Str(index);
		const Oper conv = zc ? Oper::Str("Z") : Oper::Missing();
		const Oper blank = Oper::Missing();
		const Oper info = Oper::Str("");
		const Oper r = Oper::Num(rate), n = Oper::Num(notional);
		return Must(Take(nxSwap_VanillaInit_4(s.market.c_str(), "USD", &start, &mat, &idx, &conv,
											  &conv, &conv, &conv, &blank, &info, &r, &n)),
					"VanillaInit");
	}

	double Pv(const std::string& book, const std::string& glob)
	{
		const Oper pricer = Oper::Str(glob);
		const std::string wallet = Must(Take(nxPortfolio_CalcPv_4(book.c_str(), &pricer,
																   Serial(kToday))), "CalcPv");
		const Oper rowWise = Oper::Bool(true);
		const Result amounts = Take(nxWallet_Amounts_4(wallet.c_str(), &rowWise));
		if (!amounts.ok())
			throw std::string("Amounts failed: ") + amounts.error;
		return amounts.value.numbers()[0];
	}

	/// One "recalculation" of the whole workbook. Nothing it creates is freed.
	void Recalculate(const Statics& s, int pass)
	{
		const Curves base = BuildCurves(s, 0.0);
		const Oper info = Oper::Str("");
		const Oper spot = Oper::Str("0D");
		const Oper seasonedStart = Oper::Num(static_cast<double>(Serial(NitroX::Date(16, 3, 2026))));
		const Oper seasonedEnd = Oper::Num(static_cast<double>(Serial(NitroX::Date(16, 3, 2029))));
		const Oper zcStart = Oper::Num(static_cast<double>(Serial(NitroX::Date(16, 6, 2025))));
		const Oper zcEnd = Oper::Num(static_cast<double>(Serial(NitroX::Date(17, 6, 2030))));

		const std::vector<std::string> irs = {
			Swap(s, spot, Oper::Str("2Y"), "SOFR", false, 0.031, 1e8),
			Swap(s, spot, Oper::Str("5Y"), "SOFR", false, 0.035, -5e7),
			Swap(s, Oper::Str("1Y"), Oper::Str("5Y"), "SOFR", false, 0.0345, -2e7),
			Swap(s, seasonedStart, seasonedEnd, "SOFR", false, 0.0375, 4e7)};
		const std::vector<std::string> zcs = {
			Swap(s, spot, Oper::Str("10Y"), "USCPI", true, 0.0245, 2e7),
			Swap(s, spot, Oper::Str("20Y"), "USCPI", true, 0.025, -1e7),
			Swap(s, zcStart, zcEnd, "USCPI", true, 0.026, 3e7)};

		// Par rates and PV01s, as the Swaps sheet asks for every trade.
		const Oper leg0 = Oper::Num(0);
		const Oper sensi = Oper::Str("S");
		const Oper noLeg = Oper::Missing();
		const Oper discCurve = Oper::Str(base.discount);
		const Oper noStart = Oper::Missing();
		const Oper noCcy = Oper::Missing();
		for (const auto& id : irs)
		{
			Num(Take(nxSwap_CalcFixRate_4(id.c_str(), base.glob.c_str(), &leg0)), "CalcFixRate");
			// Reason: the Swaps sheet shows each trade's dates and the DF to its
			// end, and Excel calls the XLOPER12 entry points, so the text
			// argument goes in wide -- the conversion Excel itself exercises.
			const std::wstring wid(id.begin(), id.end());
			Num(Take(nxSwap_StartDate_12(wid.c_str(), &noLeg)), "StartDate");
			const double end = Num(Take(nxSwap_EndDate_12(wid.c_str(), &noLeg)), "EndDate");
			const double df = Num(Take(nxStrip_DiscountFactor_12(
				&discCurve, &noStart, static_cast<long>(end), &noCcy)), "DiscountFactor");
			nxtest::Check(df > 0.0 && df <= 1.5,
				"pass " + std::to_string(pass) + ": DF to a swap's end is sane");
		}
		for (const auto& id : zcs)
			Num(Take(nxSwap_CalcPV01_4(id.c_str(), base.glob.c_str(), &leg0, &sensi)), "CalcPV01");

		const std::string cpty = Must(Take(nxPortfolio_CreateCounterparty_4("cpty", &info)), "Cpty");
		const auto book = [&](const std::vector<std::string>& swaps, const char* name) {
			std::vector<std::string> trades;
			for (const auto& id : swaps)
			{
				const Oper inst = Oper::Str(id);
				trades.push_back(Must(Take(nxPortfolio_CreateTrade_4(cpty.c_str(), &inst, &info)),
									  "CreateTrade"));
			}
			const Oper range = Texts(trades);
			return Must(Take(nxPortfolio_CreatePortfolio_4(name, &range, &info)), "Portfolio");
		};
		const std::string irBook = book(irs, "SOFR book");
		const std::string zcBook = book(zcs, "CPI book");
		const double irPv = Pv(irBook, base.glob);
		const double zcPv = Pv(zcBook, base.glob);
		nxtest::Check(std::isfinite(irPv) && std::isfinite(zcPv),
			"pass " + std::to_string(pass) + ": both books price");

		// Both CalcShapeRisk calls, as the Risk sheet makes them.
		const Oper fra = Texts({"0x3", "3x6", "6x9"});
		const Oper swp = Texts({"1Y", "2Y", "3Y", "5Y", "7Y", "10Y", "15Y", "20Y", "30Y"});
		const Oper noIndex = Oper::Missing();
		for (const auto& b : {irBook, zcBook})
		{
			const std::string risk = Must(Take(nxPortfolio_CalcShapeRisk_4(
				b.c_str(), base.glob.c_str(), base.shape.c_str(), &fra, &swp, "m", &noIndex)),
				"CalcShapeRisk");
			const Oper rowWise = Oper::Bool(true);
			nxtest::Check(Take(nxRiskResult_dv01_4(risk.c_str(), &rowWise)).ok(),
				"pass " + std::to_string(pass) + ": dv01 reads back");
			// The Risk sheet's other two columns.
			nxtest::Check(Take(nxRiskResult_Tenors_4(risk.c_str(), &rowWise)).ok(),
				"pass " + std::to_string(pass) + ": tenors read back");
			nxtest::Check(Take(nxRiskResult_hedge_4(risk.c_str(), &rowWise)).ok(),
				"pass " + std::to_string(pass) + ": hedge reads back");
		}

		// The special-day block: a bumped curve set per jump, the book revalued.
		const Curves bumped = BuildCurves(s, 0.000001);
		nxtest::Check(std::isfinite(Pv(irBook, bumped.glob)),
			"pass " + std::to_string(pass) + ": the book prices on a bumped curve");
	}

	void ReplayThenClose()
	{
		nxtest::Section("the demo workbook's call pattern, recalculated, then closed");
		Handles::Instance().Clear();
		const Statics s = BuildStatics();
		for (int pass = 1; pass <= 3; ++pass)
			Recalculate(s, pass);
		const std::size_t live = Handles::Instance().Count();
		nxtest::Check(live > 100, "every recalculation left its objects alive: " +
			std::to_string(live) + " handles");
		// Closing the workbook: every object's destructor runs here.
		Handles::Instance().Clear();
		nxtest::Check(Handles::Instance().Count() == 0, "and closing frees them all");
	}
}

int main()
{
	nxtest::Run("ReplayThenClose", ReplayThenClose);
	return nxtest::Report("test_xll_workbook_replay");
}
