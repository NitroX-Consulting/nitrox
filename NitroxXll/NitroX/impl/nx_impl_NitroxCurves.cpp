// The NitroxCurves category, ported off XLL+.
//
// 19 functions, 840 lines, and the one the rest of the port was waiting for:
// nxStrip.BuildGlobalIndex produces the IndexGlob that every pricing and
// calibration function in NitroxIrOptions, NitroxCmsSpread and the option
// categories needs before it can be called at all.
//
// The chain a workbook builds, and the one tests/test_xll_curves.cpp now
// builds through the real exports:
//
//     nxData.IborIndex        market quotes for one index
//     nxStrip.BuildIborShape  the stripped shape
//     nxStrip.BuildLocalDiscount   discounting off that shape
//     nxStrip.BuildIborIndex  projection on that discounting
//     nxStrip.BuildCcyIndexes everything for one currency
//     nxStrip.BuildGlobalIndex  every currency
//
// Most of the bulk is upper-casing tenor vectors, which is `Upper` below, and
// converting Excel serials to dates, which is `Dates`. Between them they
// account for about 200 of the 840 lines.
//
// Two defects found, and one of them is fixed rather than preserved -- see
// nxData_OisIndex.

#include <memory>
#include "NX_Error.h"
#include <string>
#include <vector>

#include "nx_functions.gen.h"
#include "nx_impl_futures.h"

#include "NX_CcyIndexes_NxCcyIndexes.h"
#include "NX_Datas_NxIborData.h"
#include "NX_Datas_NxInflationData.h"
#include "NX_Datas_NxOisData.h"
#include "NX_Date.h"
#include "NX_DiscountLoc_NxDiscountLoc.h"
#include "NX_DiscountLoc_NxIborShape.h"
#include "NX_DiscountLoc_NxOisShape.h"
#include "NX_IndexGlob_NxIndexGlob.h"
#include "NX_IndexLoc_NxIborIndex.h"
#include "NX_IndexLoc_NxInflationIndex.h"
#include "NX_IndexLoc_NxOisIndex.h"
#include "NX_StringTools.h"

namespace NitroX {
namespace impl {
namespace {

/// Tenor codes arrive from cells in whatever case the user typed and are
/// compared against fixed spellings downstream. Eleven functions did this
/// with a loop and an MFC MakeUpper.
std::vector<std::string> Upper(const std::vector<std::string>& in)
{
	std::vector<std::string> out;
	out.reserve(in.size());
	for (const std::string& s : in)
		out.push_back(StringTool::upperCase(s));
	return out;
}

/// Excel serials to dates.
std::vector<Date> Dates(const std::vector<long>& serials)
{
	std::vector<Date> out(serials.size());
	for (std::size_t i = 0; i < serials.size(); ++i)
		out[i].SetFromExcel(serials[i]);
	return out;
}

/// Serials to dates, dropping anything at or before the epoch.
///
/// An unfilled cell in a date column reads as zero, and a zero date is not a
/// date. The OIS builder drops those rather than passing them on, and drops
/// the matching rate with them.
void DatesAndRates(const std::vector<long>& serials, const std::vector<double>& rates,
				   std::vector<Date>& outDates, std::vector<double>& outRates)
{
	for (std::size_t i = 0; i < serials.size(); ++i)
	{
		if (serials[i] <= 0)
			continue;
		Date dt;
		dt.SetFromExcel(serials[i]);
		outDates.push_back(dt);
		if (i < rates.size())
			outRates.push_back(rates[i]);
	}
}

/// The custom periods of an OIS curve (how SR3 futures enter it), with
/// cleared rows taken out.
///
/// The three ranges arrive the same length, an empty cell read as zero. A row
/// with no start, no end and no quote is a contract someone deleted from the
/// sheet: it is skipped, as a blank swap quote is. A row with only one of its
/// dates, or a quote and no dates, is a mistake the user has to see, so it is
/// refused by its row number. A row with both dates and no quote is kept: its
/// zero quote is what NxOisData already skips (RejectZeroRates), which is how
/// the demo drops a contract whose price is blank.
///
/// Reason: the ranges used to be cut at their own trailing blanks and read
/// strictly in between, so clearing one futures row refused the whole curve
/// -- "argument CustomStartDates contains an empty cell" -- and every object
/// built on it failed.
void CustomPeriods(const std::vector<long>& starts, const std::vector<long>& ends,
				   const std::vector<double>& quotes, std::vector<Date>& outStarts,
				   std::vector<Date>& outEnds, std::vector<double>& outQuotes)
{
	for (std::size_t i = 0; i < starts.size(); ++i)
	{
		const bool hasStart = starts[i] > 0;
		const bool hasEnd = i < ends.size() && ends[i] > 0;
		const bool hasQuote = i < quotes.size() && quotes[i] != 0.0;
		if (!hasStart && !hasEnd && !hasQuote)
			continue;
		if (!hasStart || !hasEnd)
			throw NitroX::Error(std::string("Error : the custom period in row ") + std::to_string(i + 1)
				+ " has " + (hasStart ? "a start date but no end date"
							 : hasEnd ? "an end date but no start date"
									  : "a quote but no dates")
				+ ". Fill in both dates, or clear the whole row to leave it out.");
		Date start, end;
		start.SetFromExcel(starts[i]);
		end.SetFromExcel(ends[i]);
		outStarts.push_back(start);
		outEnds.push_back(end);
		outQuotes.push_back(i < quotes.size() ? quotes[i] : 0.0);
	}
}

/// A start date, or today when the cell is empty.
Date StartOrToday(long serial)
{
	if (serial <= 0)
		return Date::Today();
	Date dt;
	dt.SetFromExcel(serial);
	return dt;
}

/// The shape interpolation code: l, t, s, f or m.
char InterpMethod(const std::string& given)
{
	const std::string interp = StringTool::lowerCase(given);
	if (interp != "l" && interp != "t" && interp != "s" && interp != "f" && interp != "m")
		throw NitroX::Error("InterpMethod has to be l, t, s, f or m");
	return interp[0];
}

/// The fixing maturity of a past-fixing series, as the code the library uses.
///
/// This was 100 lines of nested if/else in the wrapper, one level deeper per
/// tenor, ending in a throw 17 branches in. The codes are not a formula --
/// the sub-monthly ones are fractions of a month and do not follow from the
/// tenor -- so a table is the honest representation, not arithmetic.
double FixingMatCode(const std::string& given)
{
	const std::string tenor = StringTool::upperCase(given);

	if (tenor == "1D" || tenor == "ON") return 0.01;
	if (tenor == "1W") return 0.25;
	if (tenor == "2W") return 0.5;
	if (tenor == "3W") return 0.75;
	if (tenor == "1M") return 1.0;
	if (tenor == "2M") return 2.0;
	if (tenor == "3M") return 3.0;
	if (tenor == "4M") return 4.0;
	if (tenor == "5M") return 5.0;
	if (tenor == "6M") return 6.0;
	if (tenor == "7M") return 7.0;
	if (tenor == "8M") return 8.0;
	if (tenor == "9M") return 9.0;
	if (tenor == "10M") return 10.0;
	if (tenor == "11M") return 11.0;
	if (tenor == "12M") return 12.0;

	throw NitroX::Error("FixingMat has to be 1D, 1W, 2W, 3W, 1M, 2M, 3M, 4M, 5M, 6M, 7M, "
					  "8M, 9M, 10M, 11M, or 12M.");
}

}  // namespace

// ---------------------------------------------------------------------------
// market data

nx::Value nxData_IborXmPastFixings(const std::string& FixingMat,
								   const std::vector<long>& FixingDates,
								   const std::vector<double>& FixingRates,
								   const std::string& Info)
{
	// The two share a named bound and the adapter has already checked them;
	// the body's own check is kept because its message names the arguments
	// the way a user of this function thinks of them.
	if (FixingDates.size() != FixingRates.size())
		throw NitroX::Error("FixingDates and FixingRates vectors must have the same size.");

	// Reason: Set takes its vectors by non-const reference, so they have to
	// be named rather than passed as temporaries.
	std::vector<Date> dates = Dates(FixingDates);
	std::vector<double> rates = FixingRates;

	auto fixings = std::make_shared<NxIborXmPastFixings>();
	fixings->Set(FixingMatCode(FixingMat), dates, rates);

	return nx::Value(NxIborXmPastFixingsPtr{std::move(fixings), Info});
}

nx::Value nxData_IborPastFixings(
	const std::string& IndexName,
	const std::vector<nx::NxHandle<NxIborXmPastFixings>>& IborXmPastFixingsVect,
	const std::string& HolidayCurrencies, const std::string& RollRule,
	const std::string& Info)
{
	std::vector<NxIborXmPastFixings> series;
	series.reserve(IborXmPastFixingsVect.size());
	for (const nx::NxHandle<NxIborXmPastFixings>& one : IborXmPastFixingsVect)
		series.push_back(*one.ptr);

	// Modified following unless the caller says otherwise.
	const char rollRule = RollRule.empty() ? 'm' : RollRule[0];

	auto fixings = std::make_shared<NxIborPastFixings>();
	fixings->Set(IndexName, HolidayCurrencies, rollRule, series);

	return nx::Value(NxIborPastFixingsPtr{std::move(fixings), Info});
}

nx::Value nxData_IborIndex(const nx::NxHandle<NxIndexParam>& IndexParamId, long FixingMat,
						   const std::string& SwapsFixFreq, double LastFixing,
						   const std::vector<std::string>& FraTenors,
						   const std::vector<double>& FraQuotes,
						   const std::vector<std::string>& SwapTenors,
						   const std::vector<double>& SwapQuotes,
						   const std::vector<std::string>& SpreadTenors,
						   const std::vector<double>& SpreadQuotes,
						   const nx::NxHandle<NxIborData>* SpreadIndexId,
						   const nx::NxHandle<NxIborPastFixings>* IborPastFixings,
						   const std::string& Info, bool RejectZeroRates)
{
	if (SwapsFixFreq != "M" && SwapsFixFreq != "Q" && SwapsFixFreq != "S"
		&& SwapsFixFreq != "A" && SwapsFixFreq != "Z")
	{
		throw NitroX::Error("SwapsFixFreq has to be M or Q or S or A or Z.");
	}

	// An empty past-fixing set rather than none: the constructor takes one
	// either way, and a curve with no history is a curve with an empty
	// history.
	std::shared_ptr<NxIborPastFixings> pastFixings =
		(IborPastFixings != nullptr && IborPastFixings->ptr)
			? IborPastFixings->ptr
			: std::make_shared<NxIborPastFixings>();

	std::shared_ptr<NxIborData> data;
	if (SpreadIndexId == nullptr || !SpreadIndexId->ptr)
	{
		data = std::make_shared<NxIborData>(IndexParamId.ptr, FixingMat, SwapsFixFreq[0],
											LastFixing, Upper(FraTenors), FraQuotes,
											Upper(SwapTenors), SwapQuotes, pastFixings,
											RejectZeroRates);
	}
	else
	{
		// The spread form quotes this index as a basis over another one.
		data = std::make_shared<NxIborData>(
			IndexParamId.ptr, FixingMat, SwapsFixFreq[0], LastFixing, Upper(FraTenors),
			FraQuotes, Upper(SwapTenors), SwapQuotes, Upper(SpreadTenors), SpreadQuotes,
			SpreadIndexId->ptr, pastFixings, RejectZeroRates);
	}

	return nx::Value(NxIborDataPtr{std::move(data), Info});
}

nx::Value nxData_OisIndex(const nx::NxHandle<NxIndexParam>& IndexParamId, double Overnight,
						  const std::vector<std::string>& Tenors,
						  const std::vector<double>& Quotes,
						  const std::vector<long>& DiracDates,
						  const std::vector<double>& DiracRates,
						  const std::optional<std::string>& DiracBasis,
						  const std::vector<long>& StepDates,
						  const std::vector<long>& FixingDates,
						  const std::vector<double>& FixingRates,
						  const std::vector<std::string>& FraTenors,
						  const std::vector<double>& FraQuotes,
						  const std::vector<long>& CustomStartDates,
						  const std::vector<long>& CustomEndDates,
						  const std::vector<double>& CustomQuotes, const std::string& Info,
						  bool RejectZeroRates,
						  const std::vector<nx::NxHandle<NxSr3Future>>& Futures)
{
	// Reason: the original sized the FRA tenor vector with the *swap* tenor
	// count -- `std::vector<std::string> fraTenors(nbTenors);` where nbTenors
	// came from Tenors.size() -- and then filled it to FraTenors.size(). More
	// FRAs than swap tenors wrote past the end of the vector; fewer left
	// trailing empty tenors to be paired with quotes that were not empty.
	// Fixed rather than reproduced: reproducing it means writing a
	// deliberate out-of-bounds write.
	const std::vector<std::string> tenors = Upper(Tenors);
	const std::vector<std::string> fraTenors = Upper(FraTenors);

	// Custom periods are given as explicit start and end dates, cleared rows
	// taken out; SR3 future objects (the Futures range) join them as periods
	// over their IMM quarter.
	std::vector<Date> customStart, customEnd;
	std::vector<double> customQuotes;
	CustomPeriods(CustomStartDates, CustomEndDates, CustomQuotes, customStart, customEnd,
				  customQuotes);
	AppendFutures(Futures, customStart, customEnd, customQuotes);

	// Dirac jumps and central-bank steps both drop unfilled cells.
	std::vector<Date> diracDates;
	std::vector<double> diracRates;
	DatesAndRates(DiracDates, DiracRates, diracDates, diracRates);

	std::vector<Date> stepDates;
	std::vector<double> ignored;
	DatesAndRates(StepDates, {}, stepDates, ignored);

	auto data = std::make_shared<NxOisData>(
		IndexParamId.ptr, Overnight, tenors, Quotes, fraTenors, FraQuotes, customStart,
		customEnd, customQuotes, diracDates, diracRates,
		DiracBasis.has_value() ? *DiracBasis : std::string(), stepDates,
		Dates(FixingDates), FixingRates, RejectZeroRates);

	return nx::Value(NxOisDataPtr{std::move(data), Info});
}

nx::Value nxData_InflationIndex(const nx::NxHandle<NxIndexParam>& IndexParamId, long Lag,
								const std::string& SwapsFixFreq, bool InterpIndex,
								const std::vector<std::string>& SwapTenors,
								const std::vector<double>& SwapQuotes,
								const std::vector<long>& PublishedDates,
								const std::vector<double>& PublishedValues,
								const std::string& Info)
{
	// Z is zero-coupon, which is what an inflation swap is unless told
	// otherwise.
	const char periodicity =
		SwapsFixFreq.empty() ? 'Z' : SwapsFixFreq[0];

	auto data = std::make_shared<NxInflationData>(
		IndexParamId.ptr, Upper(SwapTenors), SwapQuotes, Dates(PublishedDates),
		PublishedValues, periodicity, static_cast<int>(Lag), InterpIndex);

	return nx::Value(NxInflationDataPtr{std::move(data), Info});
}

// ---------------------------------------------------------------------------
// shapes

nx::Value nxStrip_BuildIborShape(const nx::NxHandle<NxIborData>& IborDataId,
								 long StartDate,
								 const std::vector<std::string>& CashTenors,
								 const std::vector<double>& CashQuotes,
								 const std::vector<long>& DiracDates,
								 const std::vector<double>& DiracRates,
								 const std::string& DiracBasis,
								 const std::string& InterpMethodIn, const std::string& Info)
{
	auto shape = std::make_shared<NxIborShape>(
		StartOrToday(StartDate), IborDataId.ptr, Upper(CashTenors), CashQuotes,
		Dates(DiracDates), DiracRates, StringTool::upperCase(DiracBasis),
		InterpMethod(InterpMethodIn));

	return nx::Value(NxShapePtr{std::move(shape), Info});
}

nx::Value nxStrip_BuildOisShape(const nx::NxHandle<NxOisData>& OisDataId, long StartDate,
								const nx::NxHandle<NxIborData>* LtIborDataId,
								const std::string& InterpMethodIn, const std::string& Info)
{
	// The long end of an OIS curve can be pinned to an IBOR curve; without
	// one it is stripped from OIS quotes alone.
	std::shared_ptr<NxIborData> longEnd;
	if (LtIborDataId != nullptr && LtIborDataId->ptr)
		longEnd = LtIborDataId->ptr;

	auto shape = std::make_shared<NxOisShape>(StartOrToday(StartDate), OisDataId.ptr,
											  longEnd, InterpMethod(InterpMethodIn));

	return nx::Value(NxShapePtr{std::move(shape), Info});
}

// ---------------------------------------------------------------------------
// discounting

nx::Value nxStrip_BuildLocalDiscount(const nx::NxHandle<NxShape>& NxShapeId,
									 const std::vector<std::string>& FundTenors,
									 const std::vector<double>& FundMargins,
									 const std::string& MarginFreq,
									 const std::string& MarginBasis,
									 const std::string& Info)
{
	auto discount = std::make_shared<NxDiscountLoc>(
		NxShapeId.ptr, Upper(FundTenors), FundMargins,
		StringTool::firstChar(MarginFreq), MarginBasis);

	return nx::Value(NxDiscountLocPtr{std::move(discount), Info});
}

nx::Value nxStrip_BuildXccyDiscount(
	const nx::NxHandle<NxShape>& NxShapeId, const nx::NxHandle<NxShape>& XccyIndexShapeId,
	const std::vector<std::string>& XccyTenors, const std::vector<double>& XccyMargins,
	const std::string& XccyFreq, const std::string& XccyBasis,
	const nx::NxHandle<IndexLoc>& FundXccyIndexId,
	const std::vector<std::string>& FundXccyTenors,
	const std::vector<double>& FundXccyMargins, const std::string& FundXccyFreq,
	const std::string& FundXccyBasis, const std::string& BizzDaysRule,
	const std::string& RollHolidays, const std::string& RollRule, const std::string& Info)
{
	auto discount = std::make_shared<NxDiscountLoc>(
		NxShapeId.ptr, XccyIndexShapeId.ptr, Upper(XccyTenors), XccyMargins,
		StringTool::firstChar(XccyFreq), XccyBasis, FundXccyIndexId.ptr,
		Upper(FundXccyTenors), FundXccyMargins, StringTool::firstChar(FundXccyFreq),
		FundXccyBasis, BizzDaysRule, StringTool::firstChar(RollRule), RollHolidays);

	return nx::Value(NxDiscountLocPtr{std::move(discount), Info});
}

// ---------------------------------------------------------------------------
// indexes

nx::Value nxStrip_BuildIborIndex(const nx::NxHandle<DiscountLoc>& NxDiscountLocId,
								 const nx::NxHandle<NxShape>& NxShapeId,
								 const nx::NxHandle<NxIborData>& NxIborDataId,
								 const std::string& Info)
{
	auto index = std::make_shared<NxIborIndex>(NxDiscountLocId.ptr, NxShapeId.ptr,
											   NxIborDataId.ptr);
	return nx::Value(NxIndexLocPtr{std::move(index), Info});
}

nx::Value nxStrip_BuildOisIndex(const nx::NxHandle<DiscountLoc>& NxDiscountLocId,
								const nx::NxHandle<NxShape>& NxShapeId,
								const nx::NxHandle<NxOisData>& NxOisDataId,
								const std::string& Info)
{
	auto index = std::make_shared<NxOisIndex>(NxDiscountLocId.ptr, NxShapeId.ptr,
											  NxOisDataId.ptr);
	return nx::Value(NxIndexLocPtr{std::move(index), Info});
}

nx::Value nxStrip_BuildInflationIndex(const nx::NxHandle<DiscountLoc>& NxDiscountLocId,
									  const nx::NxHandle<NxInflationData>& NxInflationDataId,
									  const std::vector<double>& SeasonalityCoefs,
									  const std::string& Info)
{
	// SeasonalityCoefs is the one argument in the model with a fixed extent:
	// twelve monthly coefficients, checked by the adapter.
	auto index = std::make_shared<NxInflationIndex>(NxDiscountLocId.ptr,
													NxInflationDataId.ptr,
													SeasonalityCoefs);
	return nx::Value(NxIndexLocPtr{std::move(index), Info});
}

nx::Value nxStrip_BuildCcyIndexes(const nx::NxHandle<DiscountLoc>* NxDiscountLocId,
								  const std::vector<nx::NxHandle<IndexLoc>>& NxIndexLocIds,
								  const std::string& Info)
{
	const bool haveDiscount = NxDiscountLocId != nullptr && NxDiscountLocId->ptr;
	if (!haveDiscount && NxIndexLocIds.empty())
		throw NitroX::Error("At least a DiscountLoc object or an IndexLoc Object has to be "
						  "passed");

	auto ccyIndexes = std::make_shared<NxCcyIndexes>();
	if (haveDiscount)
		ccyIndexes->SetDiscountLoc(NxDiscountLocId->ptr);
	for (const nx::NxHandle<IndexLoc>& index : NxIndexLocIds)
		ccyIndexes->AddIndexLoc(index.ptr);

	return nx::Value(NxCcyIndexesPtr{std::move(ccyIndexes), Info});
}

nx::Value nxStrip_BuildGlobalIndex(
	const std::vector<nx::NxHandle<CcyIndexes>>& NxCcyIndexesIds, const std::string& Info)
{
	auto glob = std::make_shared<NxIndexGlob>();
	for (const nx::NxHandle<CcyIndexes>& ccy : NxCcyIndexesIds)
		if (ccy.ptr)
			glob->AddCcyIndexes(ccy.ptr);

	return nx::Value(NxIndexGlobPtr{std::move(glob), Info});
}

// ---------------------------------------------------------------------------
// risk: the same curves with one piece swapped out
//
// This is one of the most fragile mechanisms in the library -- MakeCopy
// plus a swap by pointer identity. Ported as they are.

nx::Value nxStrip_BuildCcyIndexesWithAlternativeDiscount(
	const nx::NxHandle<CcyIndexes>& NxCcyIndexesId,
	const nx::NxHandle<DiscountLoc>& NxDiscountLocId, const std::string& Info)
{
	std::shared_ptr<CcyIndexes> copy = NxCcyIndexesId->MakeCopy();
	copy->ChangeDiscountLoc(NxDiscountLocId.ptr);

	return nx::Value(NxCcyIndexesPtr{std::move(copy), Info});
}

nx::Value nxStrip_BuildCcyIndexesWithAlternativeShape(
	const nx::NxHandle<CcyIndexes>& NxCcyIndexesId,
	const nx::NxHandle<NxShape>& NxOldShapeId, const nx::NxHandle<NxShape>& NxNewShapeId,
	const std::string& Info)
{
	std::shared_ptr<CcyIndexes> copy = NxCcyIndexesId->MakeCopy();
	copy->ChangeShape(NxOldShapeId.ptr, NxNewShapeId.ptr);

	return nx::Value(NxCcyIndexesPtr{std::move(copy), Info});
}

nx::Value nxStrip_BuildGlobalIndexWithAlternativeShape(
	const nx::NxHandle<IndexGlob>& NxIndexGlobId,
	const nx::NxHandle<NxShape>& NxOldShapeId, const nx::NxHandle<NxShape>& NxNewShapeId,
	const std::string& Info)
{
	std::shared_ptr<IndexGlob> copy = NxIndexGlobId->MakeCopy();
	copy->ChangeShape(NxOldShapeId.ptr, NxNewShapeId.ptr);

	return nx::Value(NxIndexGlobPtr{std::move(copy), Info});
}

// ---------------------------------------------------------------------------
// reading a curve

nx::Value nxStrip_DiscountFactor(const nxStrip_DiscountFactor_CurveId& CurveId,
								 long StartDate, long EndDate, const std::string& Ccy)
{
	Date endDt;
	endDt.SetFromExcel(EndDate);

	// A start of zero means "from today", which each curve answers with its
	// own one-argument overload rather than being handed today's date.
	const bool forward = StartDate != 0;
	Date startDt;
	if (forward)
		startDt.SetFromExcel(StartDate);

	if (CurveId.index == 0)
	{
		const DiscountLoc& curve = *CurveId.NxDiscountLocId.ptr;
		return nx::Value(forward ? curve.DiscountFactor(startDt, endDt)
								 : curve.DiscountFactor(endDt));
	}

	// A global index holds every currency, so it has to be told which.
	if (Ccy.empty())
		throw NitroX::Error("Ccy has to be specified if CurveId is an IndexGlob.");

	const IndexGlob& curves = *CurveId.NxIndexGlobId.ptr;
	return nx::Value(forward ? curves.DiscountFactor(startDt, endDt, Ccy)
							 : curves.DiscountFactor(endDt, Ccy));
}

nx::Value nxStrip_GetPastFixing(const nx::NxHandle<IndexGlob>& NxIndexGlobId,
								const std::string& Ccy, const std::string& IndexName,
								long FixingDate)
{
	Date fixingDate;
	fixingDate.SetFromExcel(FixingDate);

	return nx::Value(NxIndexGlobId->GetPastFixing(fixingDate, Ccy, IndexName));
}

}  // namespace impl
}  // namespace NitroX
