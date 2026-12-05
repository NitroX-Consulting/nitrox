// Shared setup for test_xll_portfolios.cpp and test_xll_portfolios_ext.cpp: the includes and the
// helpers both halves use. Split 2026-12-05 so the step-1 build profile can
// run the part that needs no options or credit (cmake/Step1.cmake).

#ifndef NITROX_TESTS_TEST_XLL_PORTFOLIOS_FIXTURE_H
#define NITROX_TESTS_TEST_XLL_PORTFOLIOS_FIXTURE_H

#include "nx_test.h"

#include <cstdlib>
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
{	const double kNotional = 1e7;

	/// What the stripped EURIBOR index is actually called once it is in the
	/// curve set -- the index name plus its tenor, which is what the risk
	/// report keys on.
	const char* const kIndexName = "EURIBOR3";

	std::string Must(const Result & r, const char* what)
	{
		nxtest::Check(r.ok(), std::string(what) + ": " + r.error);
		return r.handle_key;
	}

	/// A five-year payer at the flat rate.
	std::string MakeSwap(const nxtest::World & w)
	{
		const Oper start = Oper::Num(static_cast<double>(nxtest::Today()));
		const Oper mat = Oper::Str("5Y");
		const Oper rate = Oper::Num(nxtest::FlatRate());
		const Oper notional = Oper::Num(kNotional);
		const Oper blank = Oper::Missing();
		const Oper info = Oper::Str("");

		return Must(Take(nxSwap_VanillaInit_4(w.market.c_str(), "EUR", &start, &mat, &blank,
											  &blank, &blank, &blank, &blank, &blank, &info,
											  &rate, &notional)),
					"nxSwap.VanillaInit");
	}

	std::string MakeTrade(const std::string & counterparty, const std::string & instrument)
	{
		const Oper inst = Oper::Str(instrument);
		const Oper info = Oper::Str("");
		return Must(Take(nxPortfolio_CreateTrade_4(counterparty.c_str(), &inst, &info)),
					"nxPortfolio.CreateTrade");
	}

	std::string MakePortfolio(const std::vector<std::string> & trades)
	{
		const Oper range = Oper::Col(trades);
		const Oper info = Oper::Str("");
		return Must(Take(nxPortfolio_CreatePortfolio_4("BOOK", &range, &info)),
					"nxPortfolio.CreatePortfolio");
	}
}

#endif
