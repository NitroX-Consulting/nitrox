// nxTools and NitroxParams through the generated Excel layer.
//
// These two categories are here together because they are the first
// functions that could not be ported by type substitution alone. Three of
// them need something only the host knows:
//
//   nxTools.FlushHandlesMemory{Function,Macro} empty the handle table, which
//   belongs to the backend. nx_host.h grew clear_handles() for them.
//
//   NitroX_VersionInfo read the add-in's own version resource through
//   CXllApp. nx_host.h grew host_info() for it, and it is the one function
//   of the 160 that returns a rectangle mixing text with a boolean -- the
//   reason nx::Value has a Grid at all, exercised here for the first time.
//
// The flush is also the first case where the port deliberately does NOT
// reproduce what the add-in does: the old hand-written list of types to
// clear had 40 entries and the model has 43. See FlushesEverything below.

#include "nx_test.h"

#include <memory>
#include <string>

#include "NX_Date.h"
#include "NX_Params_NxIndexParam.h"
#include "nx_exports.gen.h"
#include "nx_host_portable.h"

using nx::portable::Handles;
using nx::portable::Oper;
using nx::portable::Result;
using nx::portable::Take;

namespace
{
	void VersionInfo()
	{
		nxtest::Section("NitroX_VersionInfo");

		nx::portable::SetHostInfo("FileVersion", "3.0.1.0");
		nx::portable::SetHostInfo("CompanyName", "NitroX Consulting");
		nx::portable::SetHostInfo("FileName", "C:\\NitroX\\NitroX.xll");

		const Result r = Take(NitroX_VersionInfo_4());

		nxtest::Check(r.ok(), std::string("it answers: ") + r.error);
		nxtest::Check(r.value.kind() == nx::Value::Kind::Grid,
			"with a grid, because the rows are not all the same type");
		nxtest::Check(r.value.rows() == 6 && r.value.cols() == 2,
			"six rows of label and value, as AllocArray(6, 2) made");

		nxtest::Check(r.value.cell(0, 0).text() == "Version", "row 0 is the version");
		nxtest::Check(r.value.cell(0, 1).text() == "3.0.1.0",
			"whose value comes from the host, not from the body");
		nxtest::Check(r.value.cell(3, 1).text() == "NitroX Consulting",
			"and so does the company");
		nxtest::Check(r.value.cell(4, 1).text() == "C:\\NitroX\\NitroX.xll",
			"and the file name");

		// Reason: this is the cell that made Grid necessary. A boolean in a
		// rectangle of strings; flattening it to "TRUE" would change what the
		// cell contains and how a formula reading it behaves.
		nxtest::Check(r.value.cell(5, 0).text() == "Debug", "row 5 is the build flag");
		nxtest::Check(r.value.cell(5, 1).kind() == nx::Value::Kind::Boolean,
			"and it is a boolean, not the word TRUE");
	}

	void VersionInfoWithNothingSet()
	{
		nxtest::Section("NitroX_VersionInfo when the host knows nothing");

		nx::portable::SetHostInfo("FileVersion", "");
		nx::portable::SetHostInfo("CompanyName", "");
		nx::portable::SetHostInfo("FileName", "");

		// Reason: host_info returns an empty string for a key it cannot
		// answer rather than throwing. A diagnostic function should not be
		// the thing that breaks -- it is often what someone runs *because*
		// something else is broken.
		const Result r = Take(NitroX_VersionInfo_4());
		nxtest::Check(r.ok(), std::string("it still answers: ") + r.error);
		nxtest::Check(r.value.cell(0, 1).text().empty(),
			"with empty cells rather than an error");
	}

	std::string MakeIndexHandle()
	{
		auto param = std::make_shared<NitroX::NxIndexParam>(
			"EUR", "EURIBOR", "EUR", "2EUR", 'm', "MM", 1, "MM", 'a', 'a', "AA", 'a', 'q', 1);
		return Handles::Instance().Add("NxIndexParamPtr", std::move(param), "EURIBOR");
	}

	void FlushesEverything()
	{
		nxtest::Section("nxTools.FlushHandlesMemory");
		Handles::Instance().Clear();

		MakeIndexHandle();
		MakeIndexHandle();
		nxtest::Check(Handles::Instance().Count() == 2, "two handles are live");

		const Result r = Take(nxTools_FlushHandlesMemoryFunction_4("A1"));
		nxtest::Check(r.ok(), std::string("the flush runs: ") + r.error);
		nxtest::Check(r.value.text() == "Flush done : A1",
			"and echoes the trigger back, so a sheet can drive recalculation");
		nxtest::Check(Handles::Instance().Count() == 0, "and the table is empty");
	}

	void FlushCoversTypesTheOldListMissed()
	{
		nxtest::Section("the flush covers every handle type");
		Handles::Instance().Clear();

		// Reason: the old wrapper called psl::ClearHandleCache<T>() once per
		// type from a list written by hand. It had 40 entries and the model
		// has 43 handle types: NxCdsCurvePtr, NxCmsSpreadCapFloorPtr and
		// NxInflaSabrPtr were never added, so a flush left a bootstrapped
		// credit curve in memory. The backend owns the table now and empties
		// all of it, which is a deliberate difference -- a stale handle of
		// one of those three types used to keep resolving after a flush and
		// no longer does.
		auto curve = std::make_shared<int>(1);  // stands in for any payload
		Handles::Instance().Add("NxCdsCurvePtr", curve, "one the old list missed");
		Handles::Instance().Add("NxInflaSabrPtr", curve, "and another");
		MakeIndexHandle();
		nxtest::Check(Handles::Instance().Count() == 3, "three handles, two of them missed before");

		Take(nxTools_FlushHandlesMemoryMacro_4());
		nxtest::Check(Handles::Instance().Count() == 0,
			"the macro form clears all three, not 40 types out of 43");
	}

	void GetFutureCode()
	{
		nxtest::Section("nxTools.GetFutureCode");

		const long today = NitroX::Date(15, 1, 2026).ExcelJulian();

		// Order is optional in the model, so it arrives as an oper.
		const Oper one = Oper::Num(1);
		const Result first = Take(nxTools_GetFutureCode_4(today, &one));
		nxtest::Check(first.ok(), std::string("the first contract: ") + first.error);
		nxtest::Check(first.value.kind() == nx::Value::Kind::Text,
			"comes back as a code, not a number");
		nxtest::Check(!first.value.text().empty(), "and is not empty");

		const Oper two = Oper::Num(2);
		const Result second = Take(nxTools_GetFutureCode_4(today, &two));
		nxtest::Check(second.ok() && second.value.text() != first.value.text(),
			"and the second contract differs from the first");
	}

	void CheckLicenceCcy()
	{
		nxtest::Section("nxTools.CheckLicenceCcy");

		// Kept as an export that always answers TRUE so workbooks calling it
		// keep evaluating rather than showing #NAME? -- there is no licence
		// component any more.
		const Result r = Take(nxTools_CheckLicenceCcy_4("anything", "XYZ"));
		nxtest::Check(r.ok() && r.value.boolean(),
			"every currency is available to everyone");
	}

	void NullHandlesInRanges()
	{
		nxtest::Section("a blank cell inside a range of handles");
		Handles::Instance().Clear();

		const std::string index = MakeIndexHandle();

		// Reason: the two functions treat a hole in the range differently,
		// and it is the model that says so rather than an oversight. This is
		// what a review flagged as an inconsistency, so it is pinned.
		//
		// CreateCcy's NxIndexParamIds is TruncateOnNil | TruncateOnBlank with
		// no Cell*ToDefault, so trailing holes are trimmed and an interior
		// one is an error. No null handle can reach the body, which is why
		// the body has no null check.
		const Oper withHole = Oper::Grid(3, 1,
			{Oper::Str(index), Oper::Blank(), Oper::Str(index)});
		const Oper info = Oper::Str("x");
		const Result holed =
			Take(nxParam_CreateCcy_4("EUR", &withHole, "EURIBOR", &info));
		nxtest::Check(!holed.ok(), "CreateCcy refuses a hole in the middle");

		// A trailing hole is trimmed instead, by the same two flags.
		const Oper trailing = Oper::Grid(2, 1, {Oper::Str(index), Oper::Blank()});
		const Result trimmed =
			Take(nxParam_CreateCcy_4("EUR", &trailing, "EURIBOR", &info));
		nxtest::Check(trimmed.ok(), std::string("but trims a trailing one: ") + trimmed.error);

		// CreateMarket's ranges are FillAll with CellBlankToDefault, so a
		// hole becomes a handle with no payload and reaches the body. That is
		// why that body checks, and this is what the check is for.
		const Oper ccys = Oper::Grid(2, 1, {Oper::Str(trimmed.handle_key), Oper::Blank()});
		const Oper noOptions = Oper::Missing();
		const Oper marketInfo = Oper::Str("EOD");
		const Oper today = Oper::Num(0);
		const Result market =
			Take(nxParam_CreateMarket_4("EOD", &today, &ccys, &noOptions, &marketInfo));
		nxtest::Check(market.ok(),
			std::string("CreateMarket takes a hole and skips it: ") + market.error);
	}

	void CreatesParams()
	{
		nxtest::Section("nxParam constructors");
		Handles::Instance().Clear();

		const std::string index = MakeIndexHandle();

		// Reason: CcyCode is upper-cased before use, so a sheet holding "eur"
		// has always worked. StringTool::upperCase owns that now.
		const Oper indexes = Oper::Col(std::vector<std::string>{index});
		const Oper info = Oper::Str("euro curves");
		const Result ccy =
			Take(nxParam_CreateCcy_4("eur", &indexes, "EURIBOR", &info));

		nxtest::Check(ccy.ok(), std::string("nxParam.CreateCcy: ") + ccy.error);
		nxtest::Check(std::string(ccy.value.handle_type()) == "NxCcyCurvesParamPtr",
			"returns a currency-curves handle");
		nxtest::Check(ccy.value.handle_info() == "euro curves",
			"and this one does use its Info");

		// A vector of handles as an argument -- nine of the twelve vector
		// element types in the model are handles, and this is the first test
		// to pass one.
		const Oper ccys = Oper::Col(std::vector<std::string>{ccy.handle_key});
		const Oper noOptions = Oper::Missing();
		const Oper marketInfo = Oper::Str("EOD");
		const Oper today =
			Oper::Num(static_cast<double>(NitroX::Date(15, 1, 2026).ExcelJulian()));
		const Result market =
			Take(nxParam_CreateMarket_4("EOD", &today, &ccys, &noOptions, &marketInfo));

		nxtest::Check(market.ok(), std::string("nxParam.CreateMarket: ") + market.error);
		nxtest::Check(std::string(market.value.handle_type()) == "NxMarketParamPtr",
			"returns a market handle built from the currency above");
	}
}

int main()
{
	nxtest::Run("VersionInfo", VersionInfo);
	nxtest::Run("VersionInfoWithNothingSet", VersionInfoWithNothingSet);
	nxtest::Run("FlushesEverything", FlushesEverything);
	nxtest::Run("FlushCoversTypesTheOldListMissed", FlushCoversTypesTheOldListMissed);
	nxtest::Run("GetFutureCode", GetFutureCode);
	nxtest::Run("CheckLicenceCcy", CheckLicenceCcy);
	nxtest::Run("NullHandlesInRanges", NullHandlesInRanges);
	nxtest::Run("CreatesParams", CreatesParams);

	return nxtest::Report("test_xll_tools");
}
