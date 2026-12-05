// The NitroxDates category, ported off XLL+.
//
// Five date utilities, and the first category whose arguments are `long`
// rather than opers or text -- Excel serial dates, registered as type J.
// Everything they do lives in NitroX::Date already, so the bodies are thin,
// which is what a wrapper ought to look like.
//
// The case folding that used to be MFC's CString::MakeUpper is now
// StringTool::upperCase (130 sites across the wrappers wanted it).
// It is kept where it was, and not pushed down into Date::Coverage, because
// that would change what every other caller of Coverage accepts.

#include <string>

#include "nx_functions.gen.h"

#include "NX_Date.h"
#include "NX_StringTools.h"

namespace NitroX {
namespace impl {

nx::Value nxDate_Today()
{
	return nx::Value(static_cast<double>(Date::Today().ExcelJulian()));
}

nx::Value nxDate_AddBizzDays(long Dt, const std::string& Rule)
{
	Date dt;
	dt.SetFromExcel(Dt);

	// A leading '-' means count backwards; ValueDate takes the direction
	// separately from the rule, and the rule keeps its sign.
	const int way = (!Rule.empty() && Rule[0] == '-') ? -1 : 1;
	dt.ValueDate(Rule, way);

	return nx::Value(static_cast<double>(dt.ExcelJulian()));
}

nx::Value nxDate_Coverage(long Date1, long Date2, const std::string& Basis)
{
	Date dt1;
	Date dt2;
	dt1.SetFromExcel(Date1);
	dt2.SetFromExcel(Date2);

	// Reason: Date::Coverage compares against fixed spellings and is
	// case-sensitive, so this fold is load-bearing -- "mm" from a cell only
	// works because of it. It also makes "Act/360" unreachable from Excel
	// even though Coverage's own error message lists it; that is existing
	// behaviour, asserted in tests/test_xll_dates.cpp rather than quietly
	// changed here.
	return nx::Value(Date::Coverage(dt1, dt2, StringTool::upperCase(Basis)));
}

nx::Value nxDate_IsHoliday(long date, const std::string& ccy)
{
	Date dt;
	dt.SetFromExcel(date);

	// IsOpen is the library's question; the sheet asks the opposite one.
	return nx::Value(!dt.IsOpen(ccy));
}

nx::Value nxDate_TenorMatDate(long Start, const std::string& Tenor,
							  const std::string& ValueDateRule,
							  const std::string& RollHolidays,
							  const std::string& RollRule)
{
	Date start;
	start.SetFromExcel(Start);

	if (!ValueDateRule.empty())
		start.ValueDate(ValueDateRule);

	Date res = Date::GetFwdDate(start, Tenor);

	if (!RollRule.empty())
		res.Modify(RollHolidays, RollRule[0]);

	return nx::Value(static_cast<double>(res.ExcelJulian()));
}

}  // namespace impl
}  // namespace NitroX
