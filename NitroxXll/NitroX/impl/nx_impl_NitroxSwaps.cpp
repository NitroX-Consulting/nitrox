// The NitroxSwaps category, ported off XLL+.
//
// Ten functions, 470 lines. Six are one-line reads off a leg, two build a
// swap, and two compute a sensitivity -- those last two being the same thirty
// lines with a different final scaling, which is `LegSensitivity` here.
//
// Two things worth knowing:
//
//   The Forced-nothing default rules differ between the two builders.
//   VanillaInit fills every blank convention from the index parameters, and
//   which value it takes depends on how long the swap is. CrossCcyInit fills
//   none of them -- every convention is required, because there is no single
//   index to take them from.
//
//   nxSwap.CalcSensi and nxSwap.CalcPV01 both return the annuity, once per
//   unit of notional and once per basis point. Neither name says which, and
//   copies of this calculation have drifted apart elsewhere in the library,
//   so the shared helper is deliberately one function with the scaling
//   applied by the caller.

#include <memory>
#include "NX_Error.h"
#include <string>

#include "nx_functions.gen.h"

#include "NX_Date.h"
#include "NX_IndexGlob_NxIndexGlob.h"
#include "NX_Params_NxMarketParam.h"
#include "NX_StringTools.h"
#include "NX_SwapLeg_NxSwapLeg.h"
#include "NX_Swap_NxSwap.h"

namespace NitroX {
namespace impl {
namespace {

Date FromSerial(double serial)
{
	Date dt;
	dt.SetFromExcel(static_cast<long>(serial));
	return dt;
}

/// One leg's sensitivity to its own rate, unscaled.
///
/// nxSwap.CalcSensi and nxSwap.CalcPV01 were the same thirty lines twice over
/// and differ only in what they divide by at the end -- the first notional,
/// or ten thousand. Sharing the body means the two cannot drift, which
/// matters because copies of this calculation have already drifted apart
/// elsewhere in the library.
///
/// `sensiType` of "F" measures from the leg's own start; anything else
/// measures from the discount curve's start, which is spot.
double LegSensitivity(const NxSwap& swap, const IndexGlob& curves, long legIndex,
					  const std::string& sensiType)
{
	const int leg = static_cast<int>(legIndex);
	const std::string legCcy = swap.Leg(leg)->Ccy();
	const std::shared_ptr<DiscountLoc> discount = curves.GetDiscountLoc(legCcy);

	const Date sensiDate = StringTool::upperCase(sensiType) == "F"
							   ? swap.Leg(leg)->StartDate()
							   : discount->StartDate();

	// A zero-coupon leg is an inflation leg, and its sensitivity needs the
	// rate the leg would fix at -- there is no coupon schedule to read it
	// from.
	const std::string legBasis = swap.Leg(leg)->Basis();
	if (legBasis == "z" || legBasis == "Z")
	{
		const Date swapStart = swap.Leg(0)->StartDate();
		const double inflaRate = swap.CalcFixRate(curves, leg, swapStart, 0.0);
		return swap.Leg(leg)->CalcSensi(&(*discount), sensiDate, inflaRate);
	}

	return swap.Leg(leg)->CalcSensi(curves, sensiDate);
}

}  // namespace

// ---------------------------------------------------------------------------
// reading a leg

nx::Value nxSwap_StartDate(const nx::NxHandle<NxSwap>& NxSwapId, long LegIndex)
{
	return nx::Value(static_cast<double>(
		NxSwapId->StartDate(static_cast<int>(LegIndex)).ExcelJulian()));
}

nx::Value nxSwap_EndDate(const nx::NxHandle<NxSwap>& NxSwapId, long LegIndex)
{
	return nx::Value(static_cast<double>(
		NxSwapId->EndDate(static_cast<int>(LegIndex)).ExcelJulian()));
}

nx::Value nxSwap_Frequency(const nx::NxHandle<NxSwap>& NxSwapId, long LegIndex)
{
	// Reason: Frequency returns a char, and the original assigned it to a
	// std::string -- which is a one-character string, not a number. A cell
	// showing 65 instead of "A" would be the alternative.
	return nx::Value(std::string(1, NxSwapId->Frequency(static_cast<int>(LegIndex))));
}

nx::Value nxSwap_Basis(const nx::NxHandle<NxSwap>& NxSwapId, long LegIndex)
{
	return nx::Value(NxSwapId->Basis(static_cast<int>(LegIndex)));
}

nx::Value nxSwap_IndexName(const nx::NxHandle<NxSwap>& NxSwapId, long LegIndex)
{
	const std::string name = NxSwapId->IndexName(static_cast<int>(LegIndex));

	// A fixed leg has no index, and the cell says so rather than showing a
	// blank that could be mistaken for a missing curve.
	return nx::Value(name.empty() ? std::string("This leg has no floating index.")
								  : name);
}

// ---------------------------------------------------------------------------
// calculating

nx::Value nxSwap_CalcFixRate(const nx::NxHandle<NxSwap>& NxSwapId,
							 const nx::NxHandle<IndexGlob>& NxIndexGlobId, long LegIndex)
{
	// The rate is quoted as of the swap's own start, which is leg 0's start
	// whichever leg is being asked about.
	const Date swapStart = NxSwapId->Leg(0)->StartDate();

	return nx::Value(NxSwapId->CalcFixRate(*NxIndexGlobId.ptr,
										   static_cast<int>(LegIndex), swapStart, 0.0));
}

nx::Value nxSwap_CalcSensi(const nx::NxHandle<NxSwap>& NxSwapId,
						   const nx::NxHandle<IndexGlob>& NxIndexGlobId, long LegIndex,
						   const std::string& SensiType)
{
	const double sensi =
		LegSensitivity(*NxSwapId.ptr, *NxIndexGlobId.ptr, LegIndex, SensiType);

	// Per unit of notional. A zero first notional leaves it unscaled rather
	// than dividing by zero, which is what the original did.
	const double firstNotional = NxSwapId->Leg(static_cast<int>(LegIndex))->Notional(0);

	return nx::Value(firstNotional != 0 ? sensi / firstNotional : sensi);
}

nx::Value nxSwap_CalcPV01(const nx::NxHandle<NxSwap>& NxSwapId,
						  const nx::NxHandle<IndexGlob>& NxIndexGlobId, long LegIndex,
						  const std::string& SensiType)
{
	// The same number per basis point instead of per unit of notional.
	return nx::Value(
		LegSensitivity(*NxSwapId.ptr, *NxIndexGlobId.ptr, LegIndex, SensiType) / 10000);
}

// ---------------------------------------------------------------------------
// building

nx::Value nxSwap_VanillaInit(const nx::NxHandle<NxMarketParam>& MarketParamId,
							 const std::string& Ccy, const nxSwap_VanillaInit_Start& Start,
							 const nxSwap_VanillaInit_Mat& Mat,
							 const std::string& FloatIndex, const std::string& FixFreq,
							 const std::string& FixBasis, const std::string& FloatFreq,
							 const std::string& FloatBasis,
							 const std::string& BizzDaysRule, const std::string& Info,
							 double FixRate, double Notional)
{
	const std::string ccy = StringTool::upperCase(Ccy);
	const std::shared_ptr<NxCcyCurvesParam> curves =
		MarketParamId->GetCcyCurvesParam(ccy);

	std::string indexName = StringTool::upperCase(FloatIndex);
	if (indexName.empty())
		indexName = curves->DefaultSwapIndex();

	const std::shared_ptr<NxIndexParam> indexParam = curves->GetIndexParam(indexName);
	const std::string rollHol = indexParam->HolidayCurrencies();
	const char rollRule = indexParam->RollRule();

	// O and N both mean "the index's own rule". N means something more as
	// well, further down: with a forward start it suppresses the spot lag.
	const std::string bizzDaysRuleIn = StringTool::upperCase(BizzDaysRule);
	std::string bizzDaysRule = (bizzDaysRuleIn == "O" || bizzDaysRuleIn == "N")
								   ? indexParam->BizzDayRule()
								   : bizzDaysRuleIn;

	char fixFreq = StringTool::firstChar(StringTool::upperCase(FixFreq));
	char floatFreq = StringTool::firstChar(StringTool::upperCase(FloatFreq));
	std::string fixBasis = StringTool::upperCase(FixBasis);
	std::string floatBasis = StringTool::upperCase(FloatBasis);

	// Whatever was left blank comes from the index, and which value depends
	// on how long the swap is -- so it can only be settled once both dates
	// are known.
	const auto fill = [&](int matDays) {
		if (fixFreq == '\0')
			fixFreq = indexParam->FixFreq(matDays);
		if (floatFreq == '\0')
			floatFreq = indexParam->FloatFreq(matDays);
		if (fixBasis.empty())
			fixBasis = indexParam->FixBasis(matDays);
		if (floatBasis.empty())
			floatBasis = indexParam->FloatBasis();
	};

	std::shared_ptr<NxSwap> swap;

	if (Start.index == 0)
	{
		const Date startDate = FromSerial(Start.StartDate);

		if (Mat.index == 0)
		{
			const Date matDate = FromSerial(Mat.MatDate);
			fill(matDate - startDate);
			swap = std::make_shared<NxSwap>(ccy, startDate, matDate, rollHol, rollRule,
											FixRate, fixFreq, fixBasis, indexName,
											floatFreq, floatBasis, false, Notional);
		}
		else
		{
			const std::string matCode = StringTool::upperCase(Mat.MatCode);
			fill(Date::GetFwdDate(startDate, matCode, rollHol) - startDate);
			swap = std::make_shared<NxSwap>(ccy, startDate, matCode, rollHol, rollRule,
											FixRate, fixFreq, fixBasis, indexName,
											floatFreq, floatBasis, false, Notional);
		}
	}
	else
	{
		if (Mat.index == 0)
			throw NitroX::Error("Error : cannot initialize a swap with a start tenor and "
							  "an end date");

		std::string startCode = StringTool::upperCase(Start.StartCode);
		// A tenor beginning with a zero -- "0D", "0Y" -- is spot, and spot is
		// the empty tenor as far as GetFwdDate is concerned.
		if (!startCode.empty() && startCode[0] == '0')
			startCode.clear();

		const std::string matCode = StringTool::upperCase(Mat.MatCode);
		const Date startDate = Date::GetFwdDate(MarketParamId->Today(), startCode,
												rollHol);
		fill(Date::GetFwdDate(startDate, matCode, rollHol) - startDate);

		// Reason: a swap that starts forward has already had its spot lag
		// applied by the start tenor, so applying it again would move the
		// start twice. N is how a caller says so.
		if (!startCode.empty() && bizzDaysRuleIn == "N")
			bizzDaysRule.clear();

		swap = std::make_shared<NxSwap>(ccy, MarketParamId->Today(), bizzDaysRule,
										startCode, matCode, rollHol, rollRule, FixRate,
										fixFreq, fixBasis, indexName, floatFreq,
										floatBasis, false, Notional);
	}

	return nx::Value(NxSwapPtr{std::move(swap), Info});
}

nx::Value nxSwap_CrossCcyInit(const nx::NxHandle<NxMarketParam>& MarketParamId,
							  const nxSwap_CrossCcyInit_Start& Start,
							  const nxSwap_CrossCcyInit_Mat& Mat,
							  const std::string& RecCcy, const std::string& RecIndex,
							  double RecRate, const std::string& RecFreq,
							  const std::string& RecBasis, const std::string& PayCcy,
							  const std::string& PayIndex, double PayRate,
							  const std::string& PayFreq, const std::string& PayBasis,
							  const std::string& BizzDaysRule,
							  const std::string& RollHolidays, const std::string& RollRule,
							  const std::string& Info, double RecNotional, double PayNotional)
{
	// RecNotional / PayNotional are the last two arguments and optional, so a
	// workbook written for the old add-in leaves them out and gets 1 per
	// currency, as before. NxSwap::CrossCcy refuses one that is not positive,
	// and a single currency: that is nxSwap.SwapInit.
	// Reason: the two currencies are NOT upper-cased here, unlike everywhere
	// else a currency is read. Preserved -- a workbook holding "eur" fails
	// this function and works in nxSwap.VanillaInit, which is a difference
	// somebody may have built a sheet around.
	const std::string recIndex = StringTool::upperCase(RecIndex);
	const std::string payIndex = StringTool::upperCase(PayIndex);

	// Every convention is required: there is no single index to default them
	// from when the two legs are in different currencies.
	const char rollRule = StringTool::firstChar(RollRule);
	const char recFreq = StringTool::firstChar(RecFreq);
	const char payFreq = StringTool::firstChar(PayFreq);

	std::shared_ptr<NxSwap> swap;

	if (Start.index == 0)
	{
		const Date startDate = FromSerial(Start.StartDate);

		if (Mat.index == 0)
		{
			swap = std::make_shared<NxSwap>(NxSwap::CrossCcy(startDate, FromSerial(Mat.MatDate),
											RollHolidays, rollRule, RecCcy, RecRate,
											recIndex, recFreq, RecBasis, PayCcy, PayRate,
											payIndex, payFreq, PayBasis, true, RecNotional, PayNotional));
		}
		else
		{
			swap = std::make_shared<NxSwap>(NxSwap::CrossCcy(startDate, StringTool::upperCase(Mat.MatCode),
											RollHolidays, rollRule, RecCcy, RecRate,
											recIndex, recFreq, RecBasis, PayCcy, PayRate,
											payIndex, payFreq, PayBasis, true, RecNotional, PayNotional));
		}
	}
	else
	{
		if (Mat.index == 0)
			throw NitroX::Error("Error : cannot initialize a swap with a start tenor and "
							  "an end date");

		swap = std::make_shared<NxSwap>(NxSwap::CrossCcy(
			MarketParamId->Today(), BizzDaysRule, StringTool::upperCase(Start.StartCode),
			StringTool::upperCase(Mat.MatCode), RollHolidays, rollRule, RecCcy, RecRate,
			recIndex, recFreq, RecBasis, PayCcy, PayRate, payIndex, payFreq, PayBasis,
			true, RecNotional, PayNotional));
	}

	return nx::Value(NxSwapPtr{std::move(swap), Info});
}

nx::Value nxSwap_SwapInit(const nx::NxHandle<NxMarketParam>& MarketParamId,
						  const std::string& Ccy, const nxSwap_SwapInit_Start& Start,
						  const nxSwap_SwapInit_Mat& Mat, const std::string& RecIndex,
						  double RecRate, const std::string& RecFreq,
						  const std::string& RecBasis, const std::string& PayIndex,
						  double PayRate, const std::string& PayFreq,
						  const std::string& PayBasis, const std::string& BizzDaysRule,
						  const std::string& RollHolidays, const std::string& RollRule,
						  const std::string& Info, double Notional)
{
	// The standard swap -- two legs in one currency, each fixed (no index) or
	// floating (index + margin), one notional. nxSwap.CrossCcyInit is for two
	// different currencies only.
	const std::string ccy = StringTool::upperCase(Ccy);
	const std::string recIndex = StringTool::upperCase(RecIndex);
	const std::string payIndex = StringTool::upperCase(PayIndex);
	const char rollRule = StringTool::firstChar(RollRule);
	const char recFreq = StringTool::firstChar(RecFreq);
	const char payFreq = StringTool::firstChar(PayFreq);

	std::shared_ptr<NxSwap> swap;

	if (Start.index == 0)
	{
		const Date startDate = FromSerial(Start.StartDate);

		if (Mat.index == 0)
		{
			swap = std::make_shared<NxSwap>(NxSwap::Swap(
				ccy, startDate, FromSerial(Mat.MatDate), RollHolidays, rollRule, RecRate,
				recIndex, recFreq, RecBasis, PayRate, payIndex, payFreq, PayBasis, false,
				Notional));
		}
		else
		{
			swap = std::make_shared<NxSwap>(NxSwap::Swap(
				ccy, startDate, StringTool::upperCase(Mat.MatCode), RollHolidays, rollRule,
				RecRate, recIndex, recFreq, RecBasis, PayRate, payIndex, payFreq, PayBasis,
				false, Notional));
		}
	}
	else
	{
		if (Mat.index == 0)
			throw NitroX::Error("Error : cannot initialize a swap with a start tenor and "
							  "an end date");

		swap = std::make_shared<NxSwap>(NxSwap::Swap(
			ccy, MarketParamId->Today(), BizzDaysRule, StringTool::upperCase(Start.StartCode),
			StringTool::upperCase(Mat.MatCode), RollHolidays, rollRule, RecRate, recIndex,
			recFreq, RecBasis, PayRate, payIndex, payFreq, PayBasis, false, Notional));
	}

	return nx::Value(NxSwapPtr{std::move(swap), Info});
}

}  // namespace impl
}  // namespace NitroX
