// Shared setup for test_xll_curves.cpp and test_xll_curves_options.cpp: the includes and the
// helpers both halves use. Split 2026-12-05 so the step-1 build profile can
// run the part that needs no options or credit (cmake/Step1.cmake).

#ifndef NITROX_TESTS_TEST_XLL_CURVES_FIXTURE_H
#define NITROX_TESTS_TEST_XLL_CURVES_FIXTURE_H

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
{	const long kToday = NitroX::Date(15, 1, 2026).ExcelJulian();
	const double kFlatRate = 0.03;

	struct World {
		std::string market;
		std::string indexParam;
		std::string glob;
	};

	std::string Must(const Result& r, const char* what)
	{
		if (!r.ok())
			throw std::string(what) + " failed: " + r.error;
		return r.handle_key;
	}

	/// The market parameters: one index, one currency, one option set.
	World BuildParams()
	{
		const Oper missing = Oper::Missing();
		const Oper info = Oper::Str("");

		World w;
		w.indexParam = Must(Take(nxParam_CreateIndex_4("EUR", "EURIBOR", "EUR", "2EUR",
													   "m", "MM", 1, "MM", "a", "a", "AA",
													   "a", "q", &missing, &info)),
							"nxParam.CreateIndex");

		const Oper indexes = Oper::Col(std::vector<std::string>{w.indexParam});
		const std::string ccy =
			Must(Take(nxParam_CreateCcy_4("EUR", &indexes, "EURIBOR", &info)),
				 "nxParam.CreateCcy");

		const std::string option =
			Must(Take(nxParam_CreateIrOption_4("EUR", w.indexParam.c_str(), "C", "S",
											   &info)),
				 "nxParam.CreateIrOption");

		const Oper ccys = Oper::Col(std::vector<std::string>{ccy});
		const Oper options = Oper::Col(std::vector<std::string>{option});
		const Oper today = Oper::Num(static_cast<double>(kToday));
		w.market = Must(Take(nxParam_CreateMarket_4("EOD", &today, &ccys, &options,
													&info)),
						"nxParam.CreateMarket");
		return w;
	}

	/// Market data, a shape, discounting, an index, and the curve set.
	void BuildCurves(World& w)
	{
		const Oper missing = Oper::Missing();
		const Oper info = Oper::Str("");

		// Flat 3% par swaps out to thirty years. No FRAs, no spreads, no
		// past fixings -- the least a curve can be built from.
		const std::vector<std::string> tenors{"1Y", "2Y", "5Y", "10Y", "30Y"};
		const std::vector<double> quotes(tenors.size(), kFlatRate);

		const Oper noTenors = Oper::Col(std::vector<std::string>{});
		const Oper noQuotes = Oper::Col(std::vector<double>{});
		const Oper swapTenors = Oper::Col(tenors);
		const Oper swapQuotes = Oper::Col(quotes);
		const Oper rejectZeros = Oper::Bool(false);

		const std::string iborData =
			Must(Take(nxData_IborIndex_4(w.indexParam.c_str(), 3, "A", kFlatRate,
										 &noTenors, &noQuotes, &swapTenors, &swapQuotes,
										 &noTenors, &noQuotes, &missing, &missing, &info,
										 &rejectZeros)),
				 "nxData.IborIndex");

		// The shape: cash out to a year, then the swaps above.
		const std::vector<std::string> cashTenors{"3M", "6M", "1Y"};
		const std::vector<double> cashQuotes(cashTenors.size(), kFlatRate);
		const Oper cashT = Oper::Col(cashTenors);
		const Oper cashQ = Oper::Col(cashQuotes);
		const Oper noDates = Oper::Col(std::vector<double>{});
		const Oper start = Oper::Num(static_cast<double>(kToday));
		const Oper diracBasis = Oper::Str("MM");
		const Oper interp = Oper::Str("l");

		const std::string shape =
			Must(Take(nxStrip_BuildIborShape_4(iborData.c_str(), &start, &cashT, &cashQ,
											   &noDates, &noQuotes, &diracBasis, &interp,
											   &info)),
				 "nxStrip.BuildIborShape");

		// Discounting off that shape, with no funding margin.
		const std::string discount =
			Must(Take(nxStrip_BuildLocalDiscount_4(shape.c_str(), &noTenors, &noQuotes,
												   "A", "AA", &info)),
				 "nxStrip.BuildLocalDiscount");

		const std::string index =
			Must(Take(nxStrip_BuildIborIndex_4(discount.c_str(), shape.c_str(),
											   iborData.c_str(), &info)),
				 "nxStrip.BuildIborIndex");

		const Oper discountCell = Oper::Str(discount);
		const Oper indexes = Oper::Col(std::vector<std::string>{index});
		const std::string ccyIndexes =
			Must(Take(nxStrip_BuildCcyIndexes_4(&discountCell, &indexes, &info)),
				 "nxStrip.BuildCcyIndexes");

		const Oper ccyIndexesVect = Oper::Col(std::vector<std::string>{ccyIndexes});
		w.glob = Must(Take(nxStrip_BuildGlobalIndex_4(&ccyIndexesVect, &info)),
					  "nxStrip.BuildGlobalIndex");
	}

	World BuildWorld()
	{
		World w = BuildParams();
		BuildCurves(w);
		return w;
	}

	double DiscountFactor(const World& w, int years)
	{
		const Oper curve = Oper::Str(w.glob);
		const Oper spot = Oper::Num(0);
		const Oper ccy = Oper::Str("EUR");
		const long end = NitroX::Date(15, 1, 2026 + years).ExcelJulian();
		const Result r = Take(nxStrip_DiscountFactor_4(&curve, &spot, end, &ccy));
		if (!r.ok())
			throw std::string("nxStrip.DiscountFactor failed: ") + r.error;
		return r.value.number();
	}
}

#endif
