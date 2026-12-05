// The NitroX category (nxTools.*), ported off XLL+.
//
// Two of these three are the first functions that cannot be ported by type
// substitution alone: flushing the handle cache is the backend's business,
// not the library's, and a ported body has no way to reach it. They are why
// nx_host.h grew clear_handles().
//
// What that replaced is worth stating. The old bodies called
// psl::ClearHandleCache<T>() once per handle type from a list written out by
// hand, 40 entries long, and the model has 43 handle types. NxCdsCurvePtr,
// NxCmsSpreadCapFloorPtr and NxInflaSabrPtr are not in it -- so "flush
// handles memory" left a bootstrapped credit curve, a CMS-spread capfloor and
// an inflation SABR behind. There is no list now, so it cannot drift again.
//
// The visible difference: a stale handle of one of those three types used to
// keep resolving after a flush and now does not. That is what a flush is
// supposed to do, but it is a visible change for those three types.

#include <string>

#include "nx_functions.gen.h"

#include "NX_Date.h"

namespace NitroX {
namespace impl {

nx::Value nxTools_FlushHandlesMemoryFunction(const std::string& Trigger)
{
	nx::clear_handles();

	// Trigger is not used for anything except being echoed back: it exists so
	// a sheet can make the flush depend on a cell and thus control when Excel
	// recalculates it.
	return nx::Value("Flush done : " + Trigger);
}

nx::Value nxTools_FlushHandlesMemoryMacro()
{
	nx::clear_handles();

	// The macro form returned an empty result and still does.
	return nx::Value();
}

nx::Value nxTools_GetFutureCode(long Today, long Order)
{
	Date today;
	today.SetFromExcel(Today);

	return nx::Value(Date::GetFutureCode(today, static_cast<int>(Order)));
}

}  // namespace impl
}  // namespace NitroX
