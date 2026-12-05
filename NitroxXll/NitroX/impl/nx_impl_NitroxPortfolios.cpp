// The NitroxPortfolios category, ported off XLL+: the part every build has.
//
// Constructors, the IndexGlob shape and currency risk, and the getters that
// unwrap a risk result or a wallet. CreateTrade and CalcPv take a choice of
// instrument or pricer and live in nx_impl_NitroxPortfolios_ext.cpp (every
// instrument) or nx_impl_NitroxPortfolios_step1.cpp (swaps, IndexGlob); the
// helpers shared by the three files are in nx_impl_portfolios.h.
//
// Preserved rather than fixed, so existing workbooks see the same results:
// `CalcCcyRisk` folds InterpMethod to lower case before validating and drops
// blank tenors, `CalcShapeRisk` does neither; `nxWallet.Amounts` and
// `nxWallet.Currencies` each append an empty element; and `CalcCcyRisk`
// returns every number formatted as text.

#include <memory>
#include "NX_Error.h"
#include <string>
#include <vector>

#include "nx_functions.gen.h"
#include "nx_impl_portfolios.h"

#include "NX_Date.h"
#include "NX_NxWallet.h"
#include "NX_Portfolio.h"
#include "NX_StringTools.h"
#include "NX_Trade.h"

namespace NitroX {
namespace impl {

using namespace portfolios;

nx::Value nxPortfolio_CreateCounterparty(const std::string& Name, const std::string& Info)
{
	return nx::Value(NxCounterpartyPtr{std::make_shared<NxCounterparty>(Name), Info});
}

nx::Value nxPortfolio_CreatePortfolio(const std::string& Name,
									  const std::vector<nx::NxHandle<NxTrade>>& Trades,
									  const std::string& Info)
{
	// Blank cells inside the range are skipped rather than refused, so a
	// sheet may leave gaps in its trade list.
	std::vector<std::shared_ptr<NxTrade>> trades;
	trades.reserve(Trades.size());
	for (const auto& trade : Trades)
		if (trade.ptr)
			trades.push_back(trade.ptr);

	return nx::Value(
		NxPortfolioPtr{std::make_shared<NxPortfolio>(std::move(trades), Name), Info});
}

nx::Value nxPortfolio_CalcShapeRisk(const nx::NxHandle<NxPortfolio>& NxPortfolioId,
									const nx::NxHandle<IndexGlob>& NxIndexGlobId,
									const nx::NxHandle<NxShape>& NxShapeId,
									const std::vector<std::string>& FraRiskTenors,
									const std::vector<std::string>& SwapRiskTenors,
									const std::string& InterpMethod,
									const std::string& IndexName)
{
	// Not folded, and blanks kept -- see InterpCode and RiskTenors.
	const char interp = InterpCode(InterpMethod, false);

	return RiskHandle(NxPortfolioId->CalcShapeRisk(
		NxIndexGlobId.ptr, NxShapeId.ptr, RiskTenors(FraRiskTenors, false),
		RiskTenors(SwapRiskTenors, false), interp, StringTool::upperCase(IndexName)));
}

nx::Value nxPortfolio_CalcCcyRisk(const nx::NxHandle<NxPortfolio>& NxPortfolioId,
								  const nx::NxHandle<IndexGlob>& NxIndexGlobId,
								  const nx::NxHandle<NxShape>& NxShapeId,
								  const std::vector<std::string>& FraRiskTenors,
								  const std::vector<std::string>& SwapRiskTenors,
								  const std::vector<long>& CustomDateTenors,
								  const std::string& InterpMethod)
{
	// This one folds the code and drops blank tenors; its two neighbours do
	// neither.
	const char interp = InterpCode(InterpMethod, true);

	std::vector<Date> customDates;
	customDates.reserve(CustomDateTenors.size());
	for (long serial : CustomDateTenors)
	{
		Date date;
		date.SetFromExcel(serial);
		customDates.push_back(date);
	}

	const NxCcyRiskResult ccyRisk = NxPortfolioId->CalcCcyRisk(
		NxIndexGlobId.ptr, NxShapeId.ptr, RiskTenors(FraRiskTenors, true),
		RiskTenors(SwapRiskTenors, true), customDates, interp);

	// The original read vRisk[0] to size the report without checking there
	// was one. A portfolio the engine finds no index for came back as a read
	// past the end; it is an error now, on the same reasoning as the two
	// other defects this port fixed rather than reproduced -- what would be
	// preserved is undefined behaviour, not a value a sheet could depend on.
	if (ccyRisk.vRisk.empty())
		throw NitroX::Error("Error : the portfolio carries no risk for this currency.");

	const std::size_t indexes = ccyRisk.vRisk.size();
	const std::size_t tenors = ccyRisk.vRisk[0].tenors.size();

	// Three blocks side by side -- DV01, HEDGE, GAMMA10BP -- each a column of
	// tenor labels followed by one column per index. The header row carries
	// the block name in the label column and the index names beside it.
	std::vector<nx::Value> cells((tenors + 1) * (3 * (indexes + 1)));
	const std::size_t cols = 3 * (indexes + 1);
	const auto at = [&](std::size_t r, std::size_t c) -> nx::Value& {
		return cells[r * cols + c];
	};

	// Where each block's label column starts.
	const std::size_t blocks[3] = {0, 1 + indexes, 2 + 2 * indexes};
	const char* names[3] = {"DV01", "HEDGE", "GAMMA10BP"};

	for (std::size_t b = 0; b < 3; ++b)
	{
		at(0, blocks[b]) = nx::Value(std::string(names[b]));
		for (std::size_t j = 0; j < indexes; ++j)
			at(0, blocks[b] + 1 + j) = nx::Value(ccyRisk.vRisk[j].index);
		for (std::size_t i = 0; i < tenors; ++i)
			at(i + 1, blocks[b]) = nx::Value(ccyRisk.vRisk[0].tenors[i]);
	}

	// Every number goes in as text, which is the original's doing:
	// StringTool::doubleToString on the way out means a sheet gets a risk
	// report it cannot sum. Preserved so existing sheets are unchanged.
	for (std::size_t i = 0; i < tenors; ++i)
		for (std::size_t j = 0; j < indexes; ++j)
		{
			const NxRiskResult& risk = ccyRisk.vRisk[j];
			at(i + 1, blocks[0] + 1 + j) = nx::Value(StringTool::doubleToString(risk.dv01[i]));
			at(i + 1, blocks[1] + 1 + j) = nx::Value(StringTool::doubleToString(risk.hedge[i]));
			at(i + 1, blocks[2] + 1 + j) = nx::Value(StringTool::doubleToString(risk.gamma[i]));
		}

	return nx::Value::grid(tenors + 1, cols, std::move(cells));
}

nx::Value nxRiskResult_dv01(const nx::NxHandle<NxRiskResult>& NxRiskResultId,
							bool ResFormat)
{
	return nx::Value(NxRiskResultId->dv01, Orient(ResFormat));
}

nx::Value nxRiskResult_hedge(const nx::NxHandle<NxRiskResult>& NxRiskResultId,
							 bool ResFormat)
{
	return nx::Value(NxRiskResultId->hedge, Orient(ResFormat));
}

nx::Value nxRiskResult_Tenors(const nx::NxHandle<NxRiskResult>& NxRiskResultId,
							  bool ResFormat)
{
	return nx::Value(NxRiskResultId->tenors, Orient(ResFormat));
}

nx::Value nxRiskResult_dv01matrix(const nx::NxHandle<NxRiskResult>& NxRiskResultId)
{
	const int size = NxRiskResultId->dv01Matrix.size();

	nx::Matrix<double> res(static_cast<std::size_t>(size), static_cast<std::size_t>(size));
	for (int i = 0; i < size; ++i)
		for (int j = 0; j < size; ++j)
			res(static_cast<std::size_t>(i), static_cast<std::size_t>(j)) =
				NxRiskResultId->dv01Matrix.readVal(i, j);

	return nx::Value(std::move(res));
}

nx::Value nxWallet_Amounts(const nx::NxHandle<NxWallet>& NxWalletId, bool ResFormat)
{
	// The trailing zero is the original's, and the five nxRiskResult getters
	// above have the same line commented out. Preserved: a sheet reading this
	// into a fixed range depends on the length it has always had.
	std::vector<double> res = NxWalletId->Amount();
	res.push_back(0.0);

	return nx::Value(std::move(res), Orient(ResFormat));
}

nx::Value nxWallet_Currencies(const nx::NxHandle<NxWallet>& NxWalletId, bool ResFormat)
{
	std::vector<std::string> res = NxWalletId->Ccy();
	res.push_back("");

	return nx::Value(std::move(res), Orient(ResFormat));
}

}  // namespace impl
}  // namespace NitroX
