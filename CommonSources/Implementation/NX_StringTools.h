#ifndef __NX_STRINGTOOLS_H__
#define __NX_STRINGTOOLS_H__

#include <string>
#include "NX_Error.h"
#include <sstream>
#include <iomanip>
#include <cstdlib>
#include <cctype>


namespace NitroX
{
	class StringTool
	{
	public:
		static std::string intToString(int myInt)
		{
			return std::to_string(myInt);
		};

		static std::string doubleToString(double myDouble)
		{
			std::ostringstream oss;
			oss << std::fixed << std::setprecision(30);
			oss.setf(std::ostringstream::showpoint);
			oss << myDouble;
			return oss.str();
		};


		// Case folding for the convention codes that arrive from a cell.
		//
		// The Excel wrappers did this 130 times with MFC's MakeUpper and 13
		// with MakeLower, because almost every convention code in this
		// library -- bases, frequencies, roll rules -- is compared against a
		// fixed spelling.
		//
		// Note what upperCase does NOT do: make a comparison case-insensitive.
		// Date::Coverage advertises "Act/360" among its allowed codes, and
		// upper-casing turns that into "ACT/360", which it does not accept.
		// Folding the input is not the same as the comparison being tolerant.
		static std::string upperCase(const std::string & s)
		{
			std::string out(s);
			for(char & c : out)
				c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
			return out;
		};

		static std::string lowerCase(const std::string & s)
		{
			std::string out(s);
			for(char & c : out)
				c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			return out;
		};

		// The first character of a convention code, or '\0' when it is empty.
		//
		// The Excel wrappers take [0] of a code in dozens of places -- vol
		// model, option type, frequency, roll rule -- and did it on an MFC
		// CString, where indexing an empty one is undefined and reachable
		// straight from a cell. On std::string it is defined (s[s.size()] is
		// a reference to a null character), so this is named rather than
		// written out, to make the fall-back deliberate instead of
		// accidental. Where an empty code must be an error instead, use
		// interpCode below.
		static char firstChar(const std::string & code)
		{
			return code.empty() ? '\0' : code[0];
		};

		// The single-letter interpolation code an interpolating container
		// takes, from the string a caller supplies.
		//
		// This lived in the Excel wrappers, written out three times per
		// function against MFC's CString -- check non-empty, MakeLower,
		// take [0]. The check is not decoration: an empty CString indexed
		// at [0] is undefined, and the code reaches here straight from a
		// cell. It lives in the library, where it is testable, rather than
		// in a wrapper where it is not.
		//
		// `argName` names the argument in the message, which is the whole
		// of what the caller can act on.
		static char interpCode(const std::string & code, const std::string & argName)
		{
			if(code.empty())
				throw NitroX::Error(argName + " cannot be an empty string");
			return static_cast<char>(std::tolower(static_cast<unsigned char>(code[0])));
		};

		static int freqToFixingMat(char freq)
		{
			switch(freq)
			{
			case 'm': case'M':
				return 1;
			case 'q':case'Q':
				return 3;
			case 's': case'S':
				return 6;
			case 'a': case'A':case'y':case'Y':
				return 12;
			case 'z': case 'Z':	// zero-coupon
				return 0;
			case '*':
				return 28;	// Mexican TIIE: 28-day periods
			}
			return 0;
		};

		static char fixingMatToFreq(int fixMat)
		{
			switch(fixMat)
			{
			case 0:	return 'Z';
			case 1: return 'M';
			case 3: return 'Q';
			case 6: return 'S';
			case 12: return 'A';
			case 28: return '*';	// Mexican TIIE: 28-day periods
			}
			return 0;
		};

		static std::string arrangeMatCode(std::string inputCode)
		{
			// Works on std::string throughout, so a long whole part
			// ("1234567890.5Y") or a trailing separator ("1.") cannot overrun a
			// fixed buffer.
			size_t ptPos=inputCode.find('.');
			if(ptPos==std::string::npos)ptPos=inputCode.find(',');
			if(ptPos==std::string::npos)return inputCode; // No separator ('.', or ',' on French-localised Excel) means the tenor is not fractional, so leave it alone.

			// Otherwise the separator is at ptPos and the tenor unit is the last character.

			size_t nbchar = inputCode.size();
			// Need at least the separator and the tenor unit after it.
			if(ptPos + 2 > nbchar) return inputCode;

			int totMonth = 12 * atoi(inputCode.substr(0, ptPos).c_str());

			std::string yearFrac = inputCode.substr(ptPos + 1, nbchar - ptPos - 2);

			if(yearFrac == "25")
				totMonth += 3;
			else
			{
				if(yearFrac == "5")
					totMonth += 6;
				else
				{
					if(yearFrac == "75")
						totMonth += 9;
				}
			}

			std::string res = intToString(totMonth);
			res += "M";

			return res;
		};

	};
}

#endif /* __NX_STRINGTOOLS_H__ */