// SR3 futures as objects.
//
// nxData.Sr3Future makes one NxSr3Future handle per contract: code, price and
// convexity in, IMM quarter and forward worked out by the library. The three
// getters let a sheet show what the object holds, and nxData.OisIndex takes a
// range of these handles (its Futures argument) instead of three bare ranges.
// These functions are post-port additions: scripts/xllgen/post_port.py lists
// them so `xllgen validate` does not look for them in the legacy NitroX.cpp.

#include <memory>
#include <string>
#include <vector>

#include "nx_functions.gen.h"
#include "nx_impl_futures.h"

#include "NX_Datas_NxSr3Future.h"
#include "NX_Date.h"

namespace NitroX {
namespace impl {

nx::Value nxData_Sr3Future(const std::string& Code, double Price, double ConvexityBp,
						   const std::string& Info)
{
	// The constructor refuses a code that is not a futures code and a price
	// of 100 or more; a blank price (0) makes an unpriced contract.
	auto future = std::make_shared<NxSr3Future>(Code, Price, ConvexityBp);
	return nx::Value(NxSr3FuturePtr{std::move(future), Info});
}

nx::Value nxData_FutureStart(const nx::NxHandle<NxSr3Future>& Sr3FutureId)
{
	return nx::Value(static_cast<double>(Sr3FutureId->StartDate().ExcelJulian()));
}

nx::Value nxData_FutureEnd(const nx::NxHandle<NxSr3Future>& Sr3FutureId)
{
	return nx::Value(static_cast<double>(Sr3FutureId->EndDate().ExcelJulian()));
}

nx::Value nxData_FutureForward(const nx::NxHandle<NxSr3Future>& Sr3FutureId)
{
	return nx::Value(Sr3FutureId->Forward());
}

void AppendFutures(const std::vector<nx::NxHandle<NxSr3Future>>& futures,
				   std::vector<Date>& starts, std::vector<Date>& ends,
				   std::vector<double>& quotes)
{
	for (const nx::NxHandle<NxSr3Future>& future : futures)
	{
		// Reason: a blank cell inside the range arrives as an empty handle
		// (CellBlankToDefault); text that is not a live handle -- a creator
		// that failed -- is refused by the conversion before it gets here.
		if (!future || !future->IsPriced())
			continue;
		starts.push_back(future->StartDate());
		ends.push_back(future->EndDate());
		quotes.push_back(future->Forward());
	}
}

}  // namespace impl
}  // namespace NitroX
