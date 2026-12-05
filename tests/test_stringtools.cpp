// StringTool::arrangeMatCode -- fractional tenor codes.
//
// This function parses a user-supplied cell value, so it must survive any
// string. The cases below guard against overflowing a fixed-size buffer: a
// whole part of 10 characters or more, and a trailing separator that would
// make `nbchar - ptPos - 2` negative (a huge size_t).
//
// The parsing itself is known to be wrong: only "25", "5" and "75" are
// recognised and the unit character is discarded, so "0.50Y" gives 0M and
// "1.5M" gives 18M. Those are asserted as *current* behaviour, not as correct
// behaviour, so that fixing the parser shows up here as a failing test.
//
// Not asserted: `12 * atoi(...)` overflows int for a whole part beyond ~178
// million. Left alone because asserting on signed overflow is asserting on UB;
// it is a known limitation.

#include "nx_test.h"
#include "NX_Date.h"

#include <string>
#include "NX_StringTools.h"

using namespace NitroX;
using namespace nxtest;

namespace
{
	void Maps(const char* in, const char* expected)
	{
		std::string got = StringTool::arrangeMatCode(in);
		char buf[256];
		std::snprintf(buf, sizeof buf, "arrangeMatCode(\"%s\") -> expected \"%s\", got \"%s\"",
					  in, expected, got.c_str());
		Check(got == expected, buf);
	}
}

int main()
{
	Run("Codes without a separator pass through untouched", []{
		Section("Codes without a separator pass through untouched");
		Maps("1Y",   "1Y");
		Maps("3M",   "3M");
		Maps("10Y",  "10Y");
		Maps("",     "");
		Maps("Y",    "Y");
	});

	Run("Recognised fractions", []{
		Section("Recognised fractions");
		Maps("1.25Y", "15M");	// 12 + 3
		Maps("1.5Y",  "18M");	// 12 + 6
		Maps("1.75Y", "21M");	// 12 + 9
		Maps("2.5Y",  "30M");
		Maps("10.5Y", "126M");
		Maps("1,5Y",  "18M");	// comma, for French-localised Excel
	});

	Run("Long whole parts no longer overflow a 10-byte buffer", []{
		Section("Long whole parts no longer overflow a 10-byte buffer");
		// Each whole part below is at least 12 characters, which is what used to
		// write past the end of buff1. The values stay small so the assertion is
		// about the copy, not about integer range.
		Maps("000000000001.5Y",                     "18M");
		Maps("000000000000000.25Y",                 "3M");
		Maps("0000000000000000000000000000005.75Y", "69M");	// 12*5 + 9
	});

	Run("Degenerate separators are rejected, not overflowed", []{
		Section("Degenerate separators are rejected, not overflowed");
		// `nbchar - ptPos - 2` was negative for these.
		Maps(".",    ".");
		Maps("1.",   "1.");
		Maps(",",    ",");
		Maps("1,",   "1,");
	});

	Run("A separator with an empty fraction keeps the old behaviour", []{
		Section("A separator with an empty fraction keeps the old behaviour");
		// Not a degenerate case: there is one character after the separator, which
		// the function treats as the tenor unit, leaving the fraction empty.
		Maps("1.5",  "12M");
		Maps("2.5",  "24M");
	});

	Run("Unrecognised fractions fall through to the whole part (known limitation)", []{
		Section("Unrecognised fractions fall through to the whole part (known limitation)");
		Maps("1.3Y",  "12M");
		Maps("0.50Y", "0M");
		Maps("1.5M",  "18M");

		// Date::ValueDate parses its rule string the same way, and had the same
		// shape of bug: the digits were copied into a char[10] with no bound, so a
		// ten-digit count overflowed the stack. gcc's -Wstringop-overflow catches
		// it, clang does not, and AddressSanitizer confirms it as a genuine
		// stack-buffer-overflow (WRITE of size 1, NX_Date.cpp:276) on the old code.
		// The buffer is gone -- atoi reads the string directly.
	});

	Run("Date::ValueDate survives a long digit run", []{
		Section("Date::ValueDate survives a long digit run");
		{
			// A rule with far more digits than the old buffer held. The count is
			// nonsense, but parsing it must not corrupt the stack, and the huge
			// day count must not be acted on as a business-day walk.
			//
			// Assert the outcome, not just that ValueDate returned: on an `atoi`
			// that overflows, MSVC spent 520 seconds here walking business days
			// one at a time, while clang and gcc happened to land on a value
			// that returned at once.
			NitroX::Date big(15, 1, 2026);
			CheckThrows([&]{ big.ValueDate("12345678901234567890USD"); },
			            "business-day count",
			            "a 20-digit business-day count is refused, not walked");

			// Everything that is merely unusual still has to work. Leading zeros
			// are a long string but an ordinary count, and a rule with no digits
			// at all is a plain calendar adjustment.
			NitroX::Date zeros(15, 1, 2026);
			CheckNoThrow([&]{ zeros.ValueDate("0000000000000000000001USD"); },
			             "22 characters of leading zeros parse as a count of 1");
			Check(zeros == NitroX::Date(16, 1, 2026),
			      "and move the date one business day, to Friday 16 Jan 2026");

			NitroX::Date noDigits(15, 1, 2026);
			CheckNoThrow([&]{ noDigits.ValueDate("USD"); },
			             "a rule with no digits at all is accepted");
			NitroX::Date empty(15, 1, 2026);
			CheckNoThrow([&]{ empty.ValueDate(""); },
			             "an empty rule is accepted");

			// And the ordinary case still moves the date by two business days.
			NitroX::Date d(15, 1, 2026);		// a Thursday
			d.ValueDate("2USD");
			Check(d == NitroX::Date(20, 1, 2026) || d == NitroX::Date(19, 1, 2026),
			      "spot on a Thursday lands the following Monday or Tuesday");
		}
	});

	// -----------------------------------------------------------------
	// StringTool::interpCode
	//
	// Shared by the Excel wrappers. The empty check is not defensive
	// decoration: indexing an empty string at [0] is undefined and reachable
	// straight from a cell formula.
	Run("Interpolation codes", []{
		Section("Interpolation codes");

		Check(StringTool::interpCode("l", "LowInterp") == 'l',
		      "a lower-case code passes through");
		Check(StringTool::interpCode("L", "LowInterp") == 'l',
		      "an upper-case code is folded down, as MakeLower did");
		Check(StringTool::interpCode("Linear", "LowInterp") == 'l',
		      "only the first character counts, as [0] did");

		CheckThrows([]{ StringTool::interpCode("", "MidInterp"); },
		            "MidInterp",
		            "an empty code is refused, and the message names the argument");
	});

	return Report("stringtools");
}
