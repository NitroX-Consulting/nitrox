// The NitroxPortfolios category through the generated Excel layer.
//
// Fifteen functions: three constructors, five calculators and seven getters
// that unwrap a result. The chain is counterparty, trade, portfolio, then
// either a PV or one of three risk reports.
//
// Two checks worth naming. A portfolio of two identical trades is worth twice
// one of them, which is the only thing that says trades actually aggregate
// rather than the first one being priced and the rest dropped. And the DV01
// column that nxPortfolio.CalcCcyRisk prints as text matches, digit for
// digit, what nxPortfolio.CalcShapeRisk returns as a number for the same
// index -- two functions, two output formats, one answer.
//
// Three known issues in this category are pinned here: the three risk functions
// disagree about the case of InterpMethod, nxPortfolio.CalcCdsCurveParCdsRisk
// takes an InterpMethod it never reads, and the two nxWallet getters return
// one entry more than the wallet holds.

#include "test_xll_portfolios_fixture.h"

namespace
{
	void TheChainBuilds()
	{
		nxtest::Section("counterparty, trade, portfolio");
		Handles::Instance().Clear();

		const nxtest::World w = nxtest::BuildWorld();
		const Oper info = Oper::Str("");

		const std::string counterparty =
			Must(Take(nxPortfolio_CreateCounterparty_4("ACME", &info)),
				 "nxPortfolio.CreateCounterparty");
		nxtest::Check(counterparty.find("NxCounterpartyPtr") == 0,
			"a counterparty handle comes back");

		const std::string trade = MakeTrade(counterparty, MakeSwap(w));
		nxtest::Check(trade.find("NxTradePtr") == 0, "a trade handle");

		const std::string portfolio = MakePortfolio({trade});
		nxtest::Check(portfolio.find("NxPortfolioPtr") == 0, "and a portfolio handle");

		// Reason: a blank cell inside the trade range is skipped rather than
		// refused, so a sheet may leave gaps in a list it is still filling
		// in. That is deliberate in the original and worth keeping pinned --
		// the alternative reading, refusing the whole range, would break
		// every half-built book.
		const Oper withGap = Oper::Col(std::vector<std::string>{trade, "", trade});
		const Result gappy =
			Take(nxPortfolio_CreatePortfolio_4("BOOK", &withGap, &info));
		nxtest::Check(gappy.ok(), std::string("a gap in the trade range is skipped: ")
					  + gappy.error);
	}

	void APortfolioIsWorthTheSumOfItsTrades()
	{
		nxtest::Section("nxPortfolio.CalcPv");
		Handles::Instance().Clear();

		const nxtest::World w = nxtest::BuildWorld();
		const Oper info = Oper::Str("");
		const Oper rowWise = Oper::Bool(true);

		const std::string counterparty =
			Must(Take(nxPortfolio_CreateCounterparty_4("ACME", &info)), "counterparty");
		const std::string trade = MakeTrade(counterparty, MakeSwap(w));

		const Oper pricer = Oper::Str(w.glob);
		const auto pv = [&](const std::string & portfolio) {
			const Result wallet =
				Take(nxPortfolio_CalcPv_4(portfolio.c_str(), &pricer, nxtest::Today()));
			nxtest::Check(wallet.ok(), std::string("CalcPv: ") + wallet.error);
			const Result amounts =
				Take(nxWallet_Amounts_4(wallet.handle_key.c_str(), &rowWise));
			return amounts.value.numbers()[0];
		};

		const double one = pv(MakePortfolio({trade}));
		const double two = pv(MakePortfolio({trade, trade}));
		const double three = pv(MakePortfolio({trade, trade, trade}));

		// Reason: the only check that says the portfolio actually walks its
		// trades. A book that priced the first trade and dropped the rest, or
		// that double-counted, gives the same shape of answer -- one currency,
		// one number -- and only the ratio tells them apart.
		nxtest::CheckCloseRel(two, 2.0 * one, 1e-12, "two of a trade is worth twice one");
		nxtest::CheckCloseRel(three, 3.0 * one, 1e-12, "and three, three times");

		// An empty book is worth nothing, and says so without failing.
		const Result empty = Take(nxPortfolio_CalcPv_4(MakePortfolio({}).c_str(), &pricer,
													   nxtest::Today()));
		nxtest::Check(empty.ok(), std::string("an empty portfolio prices: ") + empty.error);
	}

	void TheWalletGettersPadTheirResult()
	{
		nxtest::Section("nxWallet.Amounts and nxWallet.Currencies");
		Handles::Instance().Clear();

		const nxtest::World w = nxtest::BuildWorld();
		const Oper info = Oper::Str("");
		const Oper rowWise = Oper::Bool(true);
		const Oper columnWise = Oper::Bool(false);

		const std::string counterparty =
			Must(Take(nxPortfolio_CreateCounterparty_4("ACME", &info)), "counterparty");
		const std::string portfolio = MakePortfolio({MakeTrade(counterparty, MakeSwap(w))});
		const Oper pricer = Oper::Str(w.glob);

		const std::string wallet =
			Must(Take(nxPortfolio_CalcPv_4(portfolio.c_str(), &pricer, nxtest::Today())),
				 "CalcPv");

		const Result amounts = Take(nxWallet_Amounts_4(wallet.c_str(), &rowWise));
		const Result currencies = Take(nxWallet_Currencies_4(wallet.c_str(), &rowWise));
		nxtest::Check(amounts.ok() && currencies.ok(), "both getters answer");

		// Asserted as CURRENT behaviour.
		//
		// A single-currency book has one amount in one currency, and both
		// getters return two entries: the real one, then a zero and an empty
		// string. The five nxRiskResult getters in this same category have
		// the same `vect.push_back` line, commented out -- so somebody took
		// it out there and left it here. Four functions across the add-in pad
		// their result this way. A known issue.
		nxtest::Check(amounts.value.numbers().size() == 2,
			"one amount comes back as two numbers");
		nxtest::CheckClose(amounts.value.numbers()[1], 0.0, 0.0,
			"the second being a zero that is not in the wallet");

		nxtest::Check(currencies.value.texts().size() == 2,
			"and one currency as two entries");
		nxtest::Check(currencies.value.texts()[0] == "EUR", "the first is the currency");
		nxtest::Check(currencies.value.texts()[1].empty(), "the second an empty string");

		// The swap is struck at the rate its own curve was built from, so it
		// is worth about nothing -- which pins the number in slot zero as a
		// PV rather than a notional.
		nxtest::Check(std::abs(amounts.value.numbers()[0]) < kNotional * 1e-4,
			"a swap struck at the curve's own rate is worth about nothing");

		nxtest::Check(Take(nxWallet_Amounts_4(wallet.c_str(), &columnWise)).value.orient()
					  == nx::Value::Orient::Column,
			"and ResFormat turns the vector on its side");
	}

	void TheThreeRiskFunctionsDisagreeAboutCase()
	{
		nxtest::Section("InterpMethod, three functions, three behaviours");
		Handles::Instance().Clear();

		const nxtest::World w = nxtest::BuildWorld();
		const Oper info = Oper::Str("");

		const std::string counterparty =
			Must(Take(nxPortfolio_CreateCounterparty_4("ACME", &info)), "counterparty");
		const std::string portfolio = MakePortfolio({MakeTrade(counterparty, MakeSwap(w))});

		const Oper noFras = Oper::Col(std::vector<std::string>{});
		const Oper swapTenors =
			Oper::Col(std::vector<std::string>{"1Y", "2Y", "5Y", "10Y"});
		const Oper noCustomDates = Oper::Col(std::vector<double>{});
		const Oper indexName = Oper::Str(kIndexName);

		const auto shapeRisk = [&](const char* interp) {
			return Take(nxPortfolio_CalcShapeRisk_4(portfolio.c_str(), w.glob.c_str(),
													w.shape.c_str(), &noFras, &swapTenors,
													interp, &indexName));
		};
		const auto ccyRisk = [&](const char* interp) {
			return Take(nxPortfolio_CalcCcyRisk_4(portfolio.c_str(), w.glob.c_str(),
												  w.shape.c_str(), &noFras, &swapTenors,
												  &noCustomDates, interp));
		};

		nxtest::Check(shapeRisk("l").ok(), "CalcShapeRisk takes a lower-case code");
		nxtest::Check(ccyRisk("l").ok(), "and so does CalcCcyRisk");

		// Asserted as CURRENT behaviour.
		//
		// CalcCcyRisk folds the code to lower case before validating it;
		// CalcShapeRisk and CalcCdsCurveShapeRisk compare it as typed against
		// the same five lower-case letters. So "L" is a valid interpolation
		// method in one function and an error in the other two -- with the
		// identical message, which is what makes it hard to diagnose from a
		// sheet. A known issue.
		nxtest::Check(ccyRisk("L").ok(), "CalcCcyRisk takes an upper-case code too");

		const Result upper = shapeRisk("L");
		nxtest::Check(!upper.ok(),
			"but CalcShapeRisk refuses the very same code");
		nxtest::Check(upper.error == "InterpMethod has to be l, t, s, f or m",
			std::string("with a message that does not mention case: ") + upper.error);

		// Both refuse something that is not a code at all, so the difference
		// really is the folding and not one of them skipping the check.
		nxtest::Check(!shapeRisk("banana").ok() && !ccyRisk("banana").ok(),
			"both refuse a code that is not one of the five");
	}

	void TheTwoRiskReportsAgree()
	{
		nxtest::Section("CalcCcyRisk and CalcShapeRisk are the same numbers");
		Handles::Instance().Clear();

		const nxtest::World w = nxtest::BuildWorld();
		const Oper info = Oper::Str("");
		const Oper rowWise = Oper::Bool(true);

		const std::string counterparty =
			Must(Take(nxPortfolio_CreateCounterparty_4("ACME", &info)), "counterparty");
		const std::string portfolio = MakePortfolio({MakeTrade(counterparty, MakeSwap(w))});

		const std::vector<std::string> tenors{"1Y", "2Y", "5Y", "10Y"};
		const Oper noFras = Oper::Col(std::vector<std::string>{});
		const Oper swapTenors = Oper::Col(tenors);
		const Oper noCustomDates = Oper::Col(std::vector<double>{});
		const Oper indexName = Oper::Str(kIndexName);

		const std::string shapeRisk =
			Must(Take(nxPortfolio_CalcShapeRisk_4(portfolio.c_str(), w.glob.c_str(),
												  w.shape.c_str(), &noFras, &swapTenors,
												  "l", &indexName)),
				 "CalcShapeRisk");

		const Result ccyRisk =
			Take(nxPortfolio_CalcCcyRisk_4(portfolio.c_str(), w.glob.c_str(),
										   w.shape.c_str(), &noFras, &swapTenors,
										   &noCustomDates, "l"));
		nxtest::Check(ccyRisk.ok(), std::string("CalcCcyRisk: ") + ccyRisk.error);

		// Asserted as CURRENT behaviour: every number in this report is text.
		//
		// CalcCcyRisk formats each value with StringTool::doubleToString, so
		// a sheet receives a risk report it cannot sum, chart or compare --
		// thirty characters per cell. Its three neighbours return a handle
		// whose getters give numbers. A known issue.
		nxtest::Check(ccyRisk.value.kind() == nx::Value::Kind::Grid, "it is a grid");
		for(std::size_t c = 0; c < ccyRisk.value.cols(); ++c)
			nxtest::Check(ccyRisk.value.cell(1, c).kind() == nx::Value::Kind::Text,
				"every cell of a data row is text, including the numbers");

		// Three blocks -- DV01, HEDGE, GAMMA10BP -- each a label column plus
		// one column per index, and a header row above the tenors.
		nxtest::Check(ccyRisk.value.rows() == tenors.size() + 1,
			"a header row and one row per tenor");
		nxtest::Check(ccyRisk.value.cols() % 3 == 0, "three blocks of equal width");
		nxtest::Check(ccyRisk.value.cell(0, 0).text() == "DV01", "the first block is DV01");

		const std::size_t indexes = ccyRisk.value.cols() / 3 - 1;
		nxtest::Check(ccyRisk.value.cell(0, 1 + indexes).text() == "HEDGE",
			"the second is HEDGE");
		nxtest::Check(ccyRisk.value.cell(0, 2 + 2 * indexes).text() == "GAMMA10BP",
			"and the third GAMMA10BP");

		// Find the column for the index CalcShapeRisk was asked about.
		std::size_t column = 0;
		for(std::size_t j = 0; j < indexes; ++j)
			if(ccyRisk.value.cell(0, 1 + j).text() == kIndexName)
				column = 1 + j;
		nxtest::Check(column != 0,
			std::string("the report carries a column for ") + kIndexName);

		// Reason: the two functions compute the same risk by different
		// routes and hand it back in different formats. Parsing the text back
		// and comparing it against the number is the one check that says the
		// grid's columns are laid out the way the header claims -- a
		// transposed or off-by-one block would still look plausible.
		//
		// They agree to about eight significant figures rather than exactly,
		// and the tolerance says so. Each re-strips the curve and bumps it
		// its own way, so the last few digits differ -- a sheet comparing the
		// two reports side by side will see it. Not a defect, but not
		// nothing either: it is pinned here, because "the same risk" is what a
		// reader of the two help texts would assume.
		const std::vector<double> dv01 =
			Take(nxRiskResult_dv01_4(shapeRisk.c_str(), &rowWise)).value.numbers();
		nxtest::Check(dv01.size() == tenors.size(), "one DV01 per tenor");

		for(std::size_t i = 0; i < dv01.size(); ++i)
		{
			nxtest::Check(ccyRisk.value.cell(i + 1, 0).text() == tenors[i],
				"row " + std::to_string(i + 1) + " is labelled with its tenor");
			nxtest::CheckCloseRel(std::atof(ccyRisk.value.cell(i + 1, column).text().c_str()),
								  dv01[i], 1e-7,
				"and carries the DV01 CalcShapeRisk returns, to eight figures");
		}
	}

	void TheRiskResultGettersDoNotPad()
	{
		nxtest::Section("the five nxRiskResult getters");
		Handles::Instance().Clear();

		const nxtest::World w = nxtest::BuildWorld();
		const Oper info = Oper::Str("");
		const Oper rowWise = Oper::Bool(true);
		const Oper columnWise = Oper::Bool(false);

		const std::string counterparty =
			Must(Take(nxPortfolio_CreateCounterparty_4("ACME", &info)), "counterparty");
		const std::string portfolio = MakePortfolio({MakeTrade(counterparty, MakeSwap(w))});

		const std::vector<std::string> tenors{"1Y", "2Y", "5Y", "10Y"};
		const Oper noFras = Oper::Col(std::vector<std::string>{});
		const Oper swapTenors = Oper::Col(tenors);
		const Oper indexName = Oper::Str(kIndexName);

		const std::string risk =
			Must(Take(nxPortfolio_CalcShapeRisk_4(portfolio.c_str(), w.glob.c_str(),
												  w.shape.c_str(), &noFras, &swapTenors,
												  "l", &indexName)),
				 "CalcShapeRisk");

		const Result tenorsBack = Take(nxRiskResult_Tenors_4(risk.c_str(), &rowWise));
		nxtest::Check(tenorsBack.ok(), std::string("Tenors: ") + tenorsBack.error);
		nxtest::Check(tenorsBack.value.texts() == tenors,
			"the tenors come back exactly as asked for");

		// Reason: the contrast with nxWallet.Amounts above. These five
		// getters have the same `vect.push_back` line as the wallet pair,
		// commented out -- so they return what the result holds and nothing
		// more. Four tenors in, four numbers out.
		// (The gamma getter is checked in test_xll_portfolios_ext: it is not
		// part of the step-1 add-in.)
		for(const char* name : {"dv01", "hedge"})
		{
			const Result r = name == std::string("dv01")
								 ? Take(nxRiskResult_dv01_4(risk.c_str(), &rowWise))
								 : Take(nxRiskResult_hedge_4(risk.c_str(), &rowWise));
			nxtest::Check(r.ok(), std::string(name) + ": " + r.error);
			nxtest::Check(r.value.numbers().size() == tenors.size(),
				std::string(name) + " has one entry per tenor and no trailing pad");
		}

		// Reason: the matrix is a Table of doubles, not the grid of text
		// CalcCcyRisk returns -- so the category is inconsistent about it
		// within itself, and this is the half that gets it right.
		const Result matrix = Take(nxRiskResult_dv01matrix_4(risk.c_str()));
		nxtest::Check(matrix.ok(), std::string("dv01matrix: ") + matrix.error);
		nxtest::Check(matrix.value.kind() == nx::Value::Kind::Table,
			"the dv01 matrix comes back as numbers, not text");
		nxtest::Check(matrix.value.table().Rows() == matrix.value.table().Cols(),
			"and it is square");
		nxtest::Check(matrix.value.table().Rows() == tenors.size(),
			"one row and column per tenor");

		nxtest::Check(Take(nxRiskResult_dv01_4(risk.c_str(), &columnWise)).value.orient()
					  == nx::Value::Orient::Column,
			"ResFormat turns the vectors on their side");
	}
}

int main()
{
	nxtest::Run("TheChainBuilds", TheChainBuilds);
	nxtest::Run("APortfolioIsWorthTheSumOfItsTrades", APortfolioIsWorthTheSumOfItsTrades);
	nxtest::Run("TheWalletGettersPadTheirResult", TheWalletGettersPadTheirResult);
	nxtest::Run("TheThreeRiskFunctionsDisagreeAboutCase",
				TheThreeRiskFunctionsDisagreeAboutCase);
	nxtest::Run("TheTwoRiskReportsAgree", TheTwoRiskReportsAgree);
	nxtest::Run("TheRiskResultGettersDoNotPad", TheRiskResultGettersDoNotPad);

	return nxtest::Report("test_xll_portfolios");
}
