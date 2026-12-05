// The NitroxParams category, ported off XLL+.
//
// The five constructors are ordinary ports. NitroX_VersionInfo is not: it
// read the add-in's own version resource through CXllApp, which is a backend
// thing a ported body cannot reach, and it is the one function of the 160
// that returns a rectangle mixing text and a boolean. It is why nx_host.h
// grew host_info() and why nx::Value has a Grid.
//
// Three of the five constructors upper-case a code before using it, which is
// StringTool::upperCase now. Two of them also held the new handle in
// a raw pointer and deleted it by hand on the failure path -- the same shape
// that leaked in nxMatrix.Init and nxVector.Init, though these two remembered
// the delete. A shared_ptr held by value makes the question go away.

#include <memory>
#include <string>
#include <vector>

#include "nx_functions.gen.h"

#include "NX_Date.h"
#include "NX_Params_NxCcyCurvesParam.h"
#include "NX_Params_NxIndexParam.h"
#include "NX_Params_NxIrOptionParam.h"
#include "NX_Params_NxMarketParam.h"
#include "NX_StringTools.h"

namespace NitroX {
namespace impl {
namespace {

/// The first character of a convention code, or '\0' when it is empty.
///
/// The old bodies indexed [0] of an MFC CString with no check. On std::string
/// that is defined -- s[s.size()] is a reference to a null character -- so
/// porting removes the undefined behaviour without changing what a caller
/// sees. Named so that is deliberate rather than accidental.
char FirstOrNul(const std::string& code)
{
	return code.empty() ? '\0' : code[0];
}

}  // namespace

nx::Value NitroX_VersionInfo()
{
	// Six rows of label and value. The last is a boolean, which is the whole
	// reason nx::Value has a Grid: flattening it to "TRUE" would change what
	// the cell contains.
	std::vector<nx::Value> cells;
	cells.push_back(nx::Value(std::string("Version")));
	cells.push_back(nx::Value(nx::host_info("FileVersion")));
	cells.push_back(nx::Value(std::string("Released")));
	cells.push_back(nx::Value(nx::host_info("ReleaseDate")));
	cells.push_back(nx::Value(std::string("Author")));
	cells.push_back(nx::Value(nx::host_info("Author")));
	cells.push_back(nx::Value(std::string("Company")));
	cells.push_back(nx::Value(nx::host_info("CompanyName")));
	cells.push_back(nx::Value(std::string("File")));
	cells.push_back(nx::Value(nx::host_info("FileName")));
	cells.push_back(nx::Value(std::string("Debug")));
#ifdef NDEBUG
	cells.push_back(nx::Value(false));
#else
	cells.push_back(nx::Value(true));
#endif

	// The release date and author were `static LPCTSTR` literals in the
	// wrapper, last edited in 2014, with a comment asking whoever shipped a
	// release to update them. Nobody did. They are host_info keys now, so the
	// backend supplies them from the same place as the version -- which is
	// the only place that actually knows.
	return nx::Value::grid(6, 2, std::move(cells));
}

nx::Value nxParam_CreateIndex(const std::string& IndexCcy, const std::string& IndexName,
							  const std::string& HolidayCurrencies,
							  const std::string& ValueDateRule, const std::string& RollRule,
							  const std::string& FloatBasis, long ShortLimit,
							  const std::string& ShortBasis, const std::string& ShortFixFreq,
							  const std::string& ShortFloatFreq, const std::string& LongBasis,
							  const std::string& LongFixFreq, const std::string& LongFloatFreq,
							  long FloatFreqShortLimit, const std::string& Info)
{
	auto param = std::make_shared<NxIndexParam>(
		StringTool::upperCase(IndexCcy), StringTool::upperCase(IndexName),
		HolidayCurrencies, ValueDateRule, FirstOrNul(RollRule), FloatBasis,
		static_cast<int>(ShortLimit), ShortBasis, FirstOrNul(ShortFixFreq),
		FirstOrNul(ShortFloatFreq), LongBasis, FirstOrNul(LongFixFreq),
		FirstOrNul(LongFloatFreq), static_cast<int>(FloatFreqShortLimit));

	return nx::Value(NxIndexParamPtr{std::move(param), Info});
}

nx::Value nxParam_CreateCcy(const std::string& CcyCode,
							const std::vector<nx::NxHandle<NxIndexParam>>& NxIndexParamIds,
							const std::string& DefaultSwapIndex, const std::string& Info)
{
	auto param = std::make_shared<NxCcyCurvesParam>(StringTool::upperCase(CcyCode),
													DefaultSwapIndex);

	for (const nx::NxHandle<NxIndexParam>& index : NxIndexParamIds)
		param->InsertNxIndexParam(index.ptr);

	return nx::Value(NxCcyCurvesParamPtr{std::move(param), Info});
}

nx::Value nxParam_CreateIrOption(const std::string& UnderFixCcy,
								 const nx::NxHandle<NxIndexParam>& UnderIndexId,
								 const std::string& Settlement,
								 const std::string& PremiumPayment, const std::string& Info)
{
	auto param = std::make_shared<NxIrOptionParam>(
		StringTool::upperCase(UnderFixCcy), UnderIndexId.ptr,
		FirstOrNul(StringTool::upperCase(Settlement)),
		FirstOrNul(StringTool::upperCase(PremiumPayment)));

	return nx::Value(NxIrOptionParamPtr{std::move(param), Info});
}

nx::Value nxParam_CreateMarket(
	const std::string& MarketName, long Today,
	const std::vector<nx::NxHandle<NxCcyCurvesParam>>& NxCcyCurvesParamIds,
	const std::vector<nx::NxHandle<NxIrOptionParam>>& NxIrOptionParamIds,
	const std::string& Info)
{
	Date today;
	if (Today > 0)
		today.SetFromExcel(Today);
	else
		today = Date::Today();

	auto param = std::make_shared<NxMarketParam>(MarketName, today);

	// The null checks were on raw pointers in a vector that could hold them.
	// A vector of handles cannot, but an unfilled cell still decodes to a
	// handle with no payload, so the question survives in a different form.
	for (const nx::NxHandle<NxCcyCurvesParam>& ccy : NxCcyCurvesParamIds)
		if (ccy.ptr)
			param->InsertNxCcyCurvesParam(ccy.ptr);

	for (const nx::NxHandle<NxIrOptionParam>& option : NxIrOptionParamIds)
		if (option.ptr)
			param->InsertNxIrOptionParam(option.ptr);

	return nx::Value(NxMarketParamPtr{std::move(param), Info});
}

nx::Value nxTools_CheckLicenceCcy(const std::string& LicenceId, const std::string& Ccy)
{
	// Licensing was removed from NitroX; every currency is available to
	// everyone. The export is kept so existing workbooks calling it keep
	// evaluating instead of returning #NAME?, and it answers TRUE for any
	// pair. Both arguments are accepted and ignored.
	(void)LicenceId;
	(void)Ccy;
	return nx::Value(true);
}

}  // namespace impl
}  // namespace NitroX
