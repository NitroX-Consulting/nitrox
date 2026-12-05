// Helpers shared by the NitroxPortfolios bodies, which are split in three:
// nx_impl_NitroxPortfolios.cpp (in every build), nx_impl_NitroxPortfolios_ext.cpp
// (the instruments and pricers beyond step 1: options, credit, gamma) and
// nx_impl_NitroxPortfolios_step1.cpp (CreateTrade and CalcPv for the step-1
// profile, swaps on an IndexGlob only).
#ifndef NX_IMPL_PORTFOLIOS_H
#define NX_IMPL_PORTFOLIOS_H

#include <memory>
#include <string>
#include <vector>

#include "nx_functions.gen.h"

#include "NX_Error.h"
#include "NX_Portfolio.h"
#include "NX_StringTools.h"

namespace NitroX {
namespace impl {
namespace portfolios {


/// The five interpolation codes the risk functions accept.
///
/// `fold` is the difference between the three call sites: `CalcCcyRisk`
/// lower-cases before comparing and the other two do not. Both spellings of
/// the check are preserved, so passing "L" still succeeds in one function and
/// fails in the other two.
inline char InterpCode(const std::string& value, bool fold)
{
	const std::string interp = fold ? StringTool::lowerCase(value) : value;

	if (interp != "l" && interp != "t" && interp != "s" && interp != "f" && interp != "m")
		throw NitroX::Error("InterpMethod has to be l, t, s, f or m");

	return interp[0];
}

/// Risk tenors, upper-cased.
///
/// `dropBlanks` is the other difference between the call sites: `CalcCcyRisk`
/// skips empty cells and the other two keep them, so a blank in the middle of
/// a tenor range reaches the engine as an empty tenor code there.
inline std::vector<std::string> RiskTenors(const std::vector<std::string>& tenors,
									bool dropBlanks)
{
	std::vector<std::string> res;
	res.reserve(tenors.size());

	for (const std::string& tenor : tenors)
	{
		const std::string upper = StringTool::upperCase(tenor);
		if (dropBlanks && upper.empty())
			continue;
		res.push_back(upper);
	}

	return res;
}

/// `ResFormat` decides which way a vector is written into the sheet.
inline nx::Value::Orient Orient(bool resFormat)
{
	return resFormat ? nx::Value::Orient::Row : nx::Value::Orient::Column;
}

/// A freshly made risk-result handle holding `res`.
inline nx::Value RiskHandle(NxRiskResult res)
{
	return nx::Value(NxRiskResultPtr{std::make_shared<NxRiskResult>(std::move(res)), ""});
}


}  // namespace portfolios
}  // namespace impl
}  // namespace NitroX

#endif
