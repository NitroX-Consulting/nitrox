// The NitroxSwapsCancellation category, ported off XLL+.
//
// Seventeen functions, 260 hand-written lines, and thirteen of them are the
// same five lines: check the leg index against the result, reach into
// `legCancelRes[LegIndex]` for one member, hand it back. Those two checks
// were written out thirteen times verbatim; they are `Leg` below.
//
// One thing is preserved rather than fixed, so existing sheets are unchanged:
// `nxSwapCancelRes.Currencies` and `nxSwapCancelRes.Values` each append an
// empty element to the vector they return, so both come back one longer than
// the result they describe, with a trailing blank and a trailing zero. The
// thirteen leg getters do not. Four functions across the add-in do this.

#include <memory>
#include "NX_Error.h"
#include <string>
#include <vector>

#include "nx_functions.gen.h"

#include "NX_Date.h"
#include "NX_SwapPricer_NxSwapPricer.h"

namespace NitroX {
namespace impl {
namespace {

/// One leg of a cancellation result, with the bounds checks the thirteen
/// getters each carried.
///
/// The two messages are the original's, including the second's phrasing --
/// it names "the number of legs minus 1" rather than giving the number.
const NxSwapLegCancelRes& Leg(const nx::NxHandle<NxSwapCancelRes>& result, long legIndex)
{
	if (legIndex < 0)
		throw NitroX::Error("LegIndex has to be positive or null.");
	if (static_cast<std::size_t>(legIndex) >= result->legCancelRes.size())
		throw NitroX::Error("LegIndex cannot be higher than the number of legs minus 1.");

	return result->legCancelRes[static_cast<std::size_t>(legIndex)];
}

/// `ResFormat` decides which way a vector is written into the sheet.
nx::Value::Orient Orient(bool resFormat)
{
	return resFormat ? nx::Value::Orient::Row : nx::Value::Orient::Column;
}

}  // namespace

nx::Value nxSwap_CalcCancellation(const nx::NxHandle<NxSwap>& NxSwapId,
								  const nx::NxHandle<IndexGlob>& NxIndexGlobId,
								  long CancelDate)
{
	Date cancelDate;
	cancelDate.SetFromExcel(CancelDate);

	auto res = std::make_shared<NxSwapCancelRes>(
		NxSwapPricer::CalcCancellation(*NxSwapId.ptr, *NxIndexGlobId.ptr, cancelDate));

	return nx::Value(NxSwapCancelResPtr{std::move(res), ""});
}

nx::Value nxSwapCancelRes_CancelDate(const nx::NxHandle<NxSwapCancelRes>& SwapCancelRes)
{
	return nx::Value(static_cast<double>(SwapCancelRes->cancelDate.ExcelJulian()));
}

nx::Value nxSwapCancelRes_NumberOfLegs(const nx::NxHandle<NxSwapCancelRes>& SwapCancelRes)
{
	return nx::Value(static_cast<double>(SwapCancelRes->legCancelRes.size()));
}

nx::Value nxSwapCancelRes_Currencies(const nx::NxHandle<NxSwapCancelRes>& SwapCancelRes,
									 bool ResFormat)
{
	// The trailing empty string is the original's. Preserved: a sheet reading
	// this into a fixed range depends on the length it has always had.
	std::vector<std::string> res = SwapCancelRes->resCcy;
	res.push_back("");

	return nx::Value(std::move(res), Orient(ResFormat));
}

nx::Value nxSwapCancelRes_Values(const nx::NxHandle<NxSwapCancelRes>& SwapCancelRes,
								 bool ResFormat)
{
	// Likewise a trailing zero, so Values and Currencies stay the same length
	// as each other -- which is the only thing that makes the pair usable.
	std::vector<double> res = SwapCancelRes->resCcyAmount;
	res.push_back(0.0);

	return nx::Value(std::move(res), Orient(ResFormat));
}

nx::Value nxSwapCancelRes_LegCancelValue(const nx::NxHandle<NxSwapCancelRes>& SwapCancelRes,
										 long LegIndex)
{
	return nx::Value(Leg(SwapCancelRes, LegIndex).totPv);
}

nx::Value nxSwapCancelRes_LegCoef(const nx::NxHandle<NxSwapCancelRes>& SwapCancelRes,
								  long LegIndex)
{
	return nx::Value(Leg(SwapCancelRes, LegIndex).coef);
}

nx::Value nxSwapCancelRes_LegNbFlows(const nx::NxHandle<NxSwapCancelRes>& SwapCancelRes,
									 long LegIndex)
{
	return nx::Value(static_cast<double>(Leg(SwapCancelRes, LegIndex).flowDates.size()));
}

nx::Value nxSwapCancelRes_LegCoverages(const nx::NxHandle<NxSwapCancelRes>& SwapCancelRes,
									   long LegIndex, bool ResFormat)
{
	return nx::Value(Leg(SwapCancelRes, LegIndex).coverage, Orient(ResFormat));
}

nx::Value nxSwapCancelRes_LegDiscountedExpectedCashFlows(
	const nx::NxHandle<NxSwapCancelRes>& SwapCancelRes, long LegIndex, bool ResFormat)
{
	return nx::Value(Leg(SwapCancelRes, LegIndex).pv, Orient(ResFormat));
}

nx::Value nxSwapCancelRes_LegDiscountFactors(
	const nx::NxHandle<NxSwapCancelRes>& SwapCancelRes, long LegIndex, bool ResFormat)
{
	return nx::Value(Leg(SwapCancelRes, LegIndex).df, Orient(ResFormat));
}

nx::Value nxSwapCancelRes_LegExpectedInterestPayments(
	const nx::NxHandle<NxSwapCancelRes>& SwapCancelRes, long LegIndex, bool ResFormat)
{
	return nx::Value(Leg(SwapCancelRes, LegIndex).expInterest, Orient(ResFormat));
}

nx::Value nxSwapCancelRes_LegExpectedPrincipalPayments(
	const nx::NxHandle<NxSwapCancelRes>& SwapCancelRes, long LegIndex, bool ResFormat)
{
	return nx::Value(Leg(SwapCancelRes, LegIndex).expPrincipal, Orient(ResFormat));
}

nx::Value nxSwapCancelRes_LegFixRates(const nx::NxHandle<NxSwapCancelRes>& SwapCancelRes,
									  long LegIndex, bool ResFormat)
{
	return nx::Value(Leg(SwapCancelRes, LegIndex).fixRate, Orient(ResFormat));
}

nx::Value nxSwapCancelRes_LegFloatRates(const nx::NxHandle<NxSwapCancelRes>& SwapCancelRes,
										long LegIndex, bool ResFormat)
{
	return nx::Value(Leg(SwapCancelRes, LegIndex).floatRate, Orient(ResFormat));
}

nx::Value nxSwapCancelRes_LegNotionals(const nx::NxHandle<NxSwapCancelRes>& SwapCancelRes,
									   long LegIndex, bool ResFormat)
{
	return nx::Value(Leg(SwapCancelRes, LegIndex).notional, Orient(ResFormat));
}

nx::Value nxSwapCancelRes_LegFlowDates(const nx::NxHandle<NxSwapCancelRes>& SwapCancelRes,
									   long LegIndex, bool ResFormat)
{
	// The only leg getter that is not a straight member read: the dates have
	// to become Excel serials on the way out.
	const NxSwapLegCancelRes& leg = Leg(SwapCancelRes, LegIndex);

	std::vector<double> res;
	res.reserve(leg.flowDates.size());
	for (const Date& date : leg.flowDates)
		res.push_back(static_cast<double>(date.ExcelJulian()));

	return nx::Value(std::move(res), Orient(ResFormat));
}

}  // namespace impl
}  // namespace NitroX
