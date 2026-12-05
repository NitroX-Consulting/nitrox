// nxPortfolio.CreateTrade and nxPortfolio.CalcPv for the step-1 profile:
// trades on swaps, priced on an IndexGlob. The step-1 model prunes the other
// instrument and pricer choices, so the generated choice structs hold only
// these members. The full build compiles nx_impl_NitroxPortfolios_ext.cpp
// instead.

#include <memory>
#include <string>

#include "nx_functions.gen.h"

#include "NX_Date.h"
#include "NX_Error.h"
#include "NX_NxWallet.h"
#include "NX_Portfolio.h"
#include "NX_Swap_NxSwap.h"
#include "NX_Trade.h"

namespace NitroX {
namespace impl {

nx::Value nxPortfolio_CreateTrade(const nx::NxHandle<NxCounterparty>& Counterparty,
								  const nxPortfolio_CreateTrade_Instrument& Instrument,
								  const std::string& Info)
{
	if (Instrument.index != 0)
		throw NitroX::Error("Error : Instrument is not one of the types "
						  "nxPortfolio.CreateTrade accepts (a swap).");

	auto trade = std::make_shared<NxTrade>();
	trade->Init(Counterparty.ptr, Instrument.Swap.ptr);

	return nx::Value(NxTradePtr{std::move(trade), Info});
}

nx::Value nxPortfolio_CalcPv(const nx::NxHandle<NxPortfolio>& NxPortfolioId,
							 const nxPortfolio_CalcPv_Pricer& Pricer, long PvDate)
{
	if (Pricer.index != 0)
		throw NitroX::Error("Error : Pricer is not one of the types "
						  "nxPortfolio.CalcPv accepts (an IndexGlob).");

	Date pvDate;
	pvDate.SetFromExcel(PvDate);
	NxWallet wallet = NxPortfolioId->Pv(*Pricer.NxIndexGlobId.ptr, pvDate);

	return nx::Value(NxWalletPtr{std::make_shared<NxWallet>(std::move(wallet)), ""});
}

}  // namespace impl
}  // namespace NitroX
