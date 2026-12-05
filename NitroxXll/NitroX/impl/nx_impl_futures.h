// SR3 futures given to nxData.OisIndex as objects (sr3-future-object).
//
// Shared by nx_impl_NitroxFutures.cpp, which defines it beside the
// nxData.Sr3Future creator, and nx_impl_NitroxCurves.cpp, whose
// nxData_OisIndex body calls it.
#ifndef NX_IMPL_FUTURES_H
#define NX_IMPL_FUTURES_H

#include <vector>

#include "nx_functions.gen.h"

#include "NX_Date.h"

namespace NitroX {
namespace impl {

/// Appends each priced future in `futures` to the custom periods of an OIS
/// curve: its IMM start, its IMM end, and its forward as the quote. A blank
/// cell (a null handle) and an unpriced contract are skipped, so a sheet can
/// list contracts it has no price for. The futures then follow every rule a
/// custom period does, pillar rule 4 included.
void AppendFutures(const std::vector<nx::NxHandle<NxSr3Future>>& futures,
				   std::vector<Date>& starts, std::vector<Date>& ends,
				   std::vector<double>& quotes);

}  // namespace impl
}  // namespace NitroX

#endif
