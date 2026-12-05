// Date::GetFraInfo -- what a FRA code is, and what it is not.
//
// A code starting with a digit is a FRA, <start>x<end> in months. Read
// loosely, "1M" passed as a FRA risk tenor would be start 1, end 0, build a
// -1M FRA, and fail much later as "-1M is not a correct future code" -- an
// error about futures, for an input that was neither. So the code is checked
// where it is read.

#include "nx_test.h"
#include "NX_Error.h"
#include "NX_Date.h"

#include <string>

using namespace NitroX;
using nxtest::Check;

namespace
{
	const Date kToday(15, 1, 2026);

	/// The error GetFraInfo throws for `code`, or "" if it accepts it.
	std::string Refusal(const std::string& code)
	{
		std::string mat;
		try {
			Date::GetFraInfo(kToday, code, mat);
		}
		catch (const NitroX::Error& e) {
			return e.what();
		}
		return "";
	}

	void ReadsAFra()
	{
		nxtest::Section("AxB codes");

		std::string mat;
		const Date s0 = Date::GetFraInfo(kToday, "0x3", mat);
		Check(s0 == kToday && mat == "3M", "0x3 starts today and runs 3M");

		mat.clear();
		const Date s3 = Date::GetFraInfo(kToday, "3x6", mat);
		Check(s3 == Date(15, 4, 2026) && mat == "3M", "3x6 starts in 3M and runs 3M");

		mat.clear();
		Date::GetFraInfo(kToday, "6X12", mat);
		Check(mat == "6M", "the X may be upper case");

		// Reason: the old atoi() parse stopped at the M, so "3Mx6M" worked
		// and a workbook may hold it. Kept.
		mat.clear();
		const Date sm = Date::GetFraInfo(kToday, "3Mx6M", mat);
		Check(sm == s3 && mat == "3M", "a trailing M on either half is accepted");
	}

	void RefusesWhatIsNotOne()
	{
		nxtest::Section("not FRA codes");

		const std::string plain = Refusal("1M");
		Check(plain.find("\"1M\" is not of the form AxB") != std::string::npos,
			"a plain tenor is refused, naming the form: " + plain);

		Check(!Refusal("6x3").empty(), "an end before the start is refused");
		Check(!Refusal("3x3").empty(), "and a zero-length FRA");
		Check(!Refusal("3x").empty(), "a missing end");
		Check(!Refusal("1x4Y").empty(), "an end in years");
		Check(!Refusal("1.5x4").empty(), "and a fractional start");
	}

	void FuturesAreUntouched()
	{
		nxtest::Section("future codes still go to GetFutureDate");

		// A code not starting with a digit is a future code; the check above
		// must not reach it.
		std::string mat;
		const Date d = Date::GetFraInfo(kToday, "H6", mat);
		Check(mat == "3M", "a future code defaults to a 3M period");
		// Reason: the year comes from the clock, not from `today`, so only
		// the month is pinned here.
		Check(d.Month() == 3, "and starts on its IMM date in March");
	}
}

int main()
{
	nxtest::Run("ReadsAFra", ReadsAFra);
	nxtest::Run("RefusesWhatIsNotOne", RefusesWhatIsNotOne);
	nxtest::Run("FuturesAreUntouched", FuturesAreUntouched);
	return nxtest::Report("test_fracodes");
}
