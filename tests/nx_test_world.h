// A market and a stripped curve set, built through the real exports. The SABR
// cube and swaption helper used by the option tests are in
// nx_test_world_options.h, so the curve and swap tests build without options.
//
// Three test files need the same world now that NitroxCurves is ported, and
// building it is eleven exports deep before anything interesting happens.
// Having one copy matters for more than tidiness: if the chain changes shape,
// it changes in one place, and a failure in the setup is reported as a setup
// failure rather than as whatever the test was actually checking.
//
// Nothing here reaches into the library. Every object is made by calling the
// export a workbook would call, which is the point -- the setup is itself
// coverage of the layer.
//
// tests/test_xll_curves.cpp deliberately does NOT use this: building the
// chain step by step, checking each handle as it comes back, is what that
// file is testing. Everything downstream of it uses this instead.

#ifndef __NITROX_TESTS_NX_TEST_WORLD_H__
#define __NITROX_TESTS_NX_TEST_WORLD_H__

#include <string>
#include <vector>

#include "NX_Date.h"
#include "nx_exports.gen.h"
#include "nx_host_portable.h"

namespace nxtest
{
	/// Everything a pricing test needs, as handle text.
	struct World
	{
		std::string market;		///< NxMarketParamPtr
		std::string indexParam;	///< NxIndexParamPtr
		std::string shape;		///< NxShapePtr -- the stripped ibor shape
		std::string discount;	///< NxDiscountLocPtr -- the local discount curve
		std::string glob;		///< NxIndexGlobPtr -- the stripped curve set
	};

	/// 15 Jan 2026, the day every curve in the suite is built on.
	inline long Today() { return NitroX::Date(15, 1, 2026).ExcelJulian(); }

	/// The flat rate every curve in the suite is stripped from.
	inline double FlatRate() { return 0.03; }

	namespace world_detail
	{
		using nx::portable::Oper;
		using nx::portable::Result;
		using nx::portable::Take;

		inline std::string Must(const Result & r, const char* what)
		{
			if(!r.ok())
				throw std::string(what) + " failed: " + r.error;
			return r.handle_key;
		}
	}

	/// Build the whole world. Throws a std::string naming the export that
	/// failed, so a broken setup says which link of the chain broke.
	inline World BuildWorld()
	{
		using nx::portable::Oper;
		using nx::portable::Result;
		using nx::portable::Take;
		using world_detail::Must;

		const Oper missing = Oper::Missing();
		const Oper info = Oper::Str("");

		World w;

		// --- market parameters -------------------------------------------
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
		const Oper today = Oper::Num(static_cast<double>(Today()));
		w.market = Must(Take(nxParam_CreateMarket_4("EOD", &today, &ccys, &options,
													&info)),
						"nxParam.CreateMarket");

		// --- curves ------------------------------------------------------
		//
		// Flat par swaps out to thirty years, cash to a year. The least a
		// curve can be built from, and flat so that every forward off it is
		// the same number -- which is what makes the pricing checks
		// properties rather than golden values.
		const std::vector<std::string> swaps{"1Y", "2Y", "5Y", "10Y", "30Y"};
		const std::vector<double> swapQuotesVec(swaps.size(), FlatRate());
		const std::vector<std::string> cash{"3M", "6M", "1Y"};
		const std::vector<double> cashQuotesVec(cash.size(), FlatRate());

		const Oper noTenors = Oper::Col(std::vector<std::string>{});
		const Oper noQuotes = Oper::Col(std::vector<double>{});
		const Oper swapTenors = Oper::Col(swaps);
		const Oper swapQuotes = Oper::Col(swapQuotesVec);
		const Oper cashTenors = Oper::Col(cash);
		const Oper cashQuotes = Oper::Col(cashQuotesVec);
		const Oper rejectZeros = Oper::Bool(false);
		const Oper start = Oper::Num(static_cast<double>(Today()));
		const Oper diracBasis = Oper::Str("MM");
		const Oper interp = Oper::Str("l");

		const std::string iborData =
			Must(Take(nxData_IborIndex_4(w.indexParam.c_str(), 3, "A", FlatRate(),
										 &noTenors, &noQuotes, &swapTenors, &swapQuotes,
										 &noTenors, &noQuotes, &missing, &missing, &info,
										 &rejectZeros)),
				 "nxData.IborIndex");

		// Exposed on World as well: tests/test_xll_portfolios.cpp needs a
		// shape to reprice against, and reusing this one means the risk is
		// taken on the same curve the portfolio was priced on.
		w.shape =
			Must(Take(nxStrip_BuildIborShape_4(iborData.c_str(), &start, &cashTenors,
											   &cashQuotes, &noQuotes, &noQuotes,
											   &diracBasis, &interp, &info)),
				 "nxStrip.BuildIborShape");
		const std::string & shape = w.shape;

		// Exposed on World as well as used below: tests/test_xll_cds.cpp needs
		// a risk-free curve, and this is the one the rest of the world is
		// built on, so a CDS priced against it sees the same 3% flat rates.
		w.discount =
			Must(Take(nxStrip_BuildLocalDiscount_4(shape.c_str(), &noTenors, &noQuotes,
												   "A", "AA", &info)),
				 "nxStrip.BuildLocalDiscount");
		const std::string & discount = w.discount;

		const std::string index =
			Must(Take(nxStrip_BuildIborIndex_4(discount.c_str(), shape.c_str(),
											   iborData.c_str(), &info)),
				 "nxStrip.BuildIborIndex");

		const Oper discountCell = Oper::Str(discount);
		const Oper indexLocs = Oper::Col(std::vector<std::string>{index});
		const std::string ccyIndexes =
			Must(Take(nxStrip_BuildCcyIndexes_4(&discountCell, &indexLocs, &info)),
				 "nxStrip.BuildCcyIndexes");

		const Oper ccyIndexesVect = Oper::Col(std::vector<std::string>{ccyIndexes});
		w.glob = Must(Take(nxStrip_BuildGlobalIndex_4(&ccyIndexesVect, &info)),
					  "nxStrip.BuildGlobalIndex");

		return w;
	}

}

#endif /* __NITROX_TESTS_NX_TEST_WORLD_H__ */
