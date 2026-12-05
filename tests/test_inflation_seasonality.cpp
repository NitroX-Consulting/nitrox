// SmartVector insertion, and the inflation index's inputs and interpolated-CPI
// formula.
//
// SmartVector::addData must keep a point that sits below every existing one;
// the inflation index's DateSmartVector and the SABR cube rely on it.
// The inflation index checks there are 12 seasonal coefficients and a
// non-empty publication list. The coefficients are shifted to sum to zero: a
// constant on all twelve only moves the deseasonalised curve, so CPI levels
// and every rate must come out the same.
#include "nx_test.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <numeric>
#include <string>
#include <vector>

#include "NX_Date.h"
#include "NX_Datas_NxInflationData.h"
#include "NX_Datas_NxOisData.h"
#include "NX_DiscountLoc_NxDiscountLoc.h"
#include "NX_DiscountLoc_NxOisShape.h"
#include "NX_IndexLoc_NxInflationIndex.h"
#include "NX_Params_NxIndexParam.h"
#include "SmartVector.h"

using namespace NitroX;
using nxtest::Check;
using nxtest::CheckClose;
using nxtest::CheckThrows;

namespace
{
	const Date kToday(30, 11, 2026);

	void InsertBelowTheMinimum()
	{
		nxtest::Section("SmartVector keeps every point, in order");
		SmartVector v;
		v.reset('l', 'l', 'l');
		v.insertData(5.0, 50.0);
		v.insertData(1.0, 10.0);   // below the minimum: was lost
		v.insertData(3.0, 30.0);   // in between
		v.insertData(9.0, 90.0);   // above
		v.insertData(3.0, 33.0);   // same position: replaced
		std::vector<double> pos, dat;
		v.getData(pos, dat);
		Check(pos == std::vector<double>({ 1.0, 3.0, 5.0, 9.0 }), "positions sorted, none lost (was [5, 5])");
		Check(dat == std::vector<double>({ 10.0, 33.0, 50.0, 90.0 }), "values follow their positions, 3 replaced");
		CheckClose(v.getVal(2.0), 21.5, 1e-12, "and it interpolates over the new first point");
	}

	struct Built
	{
		std::shared_ptr<NxInflationIndex> index;
	};

	/// A flat 3 % SOFR funding curve and a US CPI index on it.
	Built Cpi(const std::vector<double> & season, bool withFixings = true, bool interp = true)
	{
		auto sofr = std::make_shared<NxIndexParam>("USD", "SOFR", "USD", "2USD", 'm', "MM", 370,
		                                           "MM", 'A', 'A', "MM", 'A', 'A');
		const std::vector<std::string> none;
		const std::vector<double> noQ;
		const std::vector<Date> noD;
		auto ois = std::make_shared<NxOisData>(sofr, 0.03, std::vector<std::string>{ "1Y", "5Y", "10Y" },
		                                       std::vector<double>(3, 0.03), none, noQ, noD, noD, noQ,
		                                       noD, noQ, "MM", noD, noD, noQ, true);
		auto shape = std::make_shared<NxOisShape>(kToday, ois, 'm');
		auto funding = std::make_shared<NxDiscountLoc>(shape);

		auto cpiParam = std::make_shared<NxIndexParam>("USD", "USCPI", "USD", "2USD", 'm', "Z", 370,
		                                               "Z", 'Z', 'Z', "Z", 'Z', 'Z');
		std::vector<Date> pub;
		std::vector<double> val;
		if(withFixings)
			for(int m = 0; m < 14; ++m)
			{
				Date d(1, 1, 2025);
				d.AddMonth(m);
				pub.push_back(d);
				val.push_back(310.0 + 0.7 * m + (m % 12 == 2 ? 0.4 : 0.0));
			}
		auto data = std::make_shared<NxInflationData>(cpiParam, std::vector<std::string>{ "1Y", "2Y", "5Y" },
		                                              std::vector<double>{ 0.026, 0.025, 0.024 }, pub, val,
		                                              'Z', 3, interp);
		return { std::make_shared<NxInflationIndex>(funding, data, season) };
	}

	/// The published CPI of the fixture for a month of 2025-26 (m = 0 is Jan 2025).
	double Print(int m) { return 310.0 + 0.7 * m + (m % 12 == 2 ? 0.4 : 0.0); }

	void MarketInterpolatedCpi()
	{
		nxtest::Section("Interpolated reference CPI, the market formula");
		const Built a = Cpi({});
		// 15 June 2025, lag 3: March and April 2025 (m = 2, 3), weight 14/30.
		const double want = Print(2) + 14.0 / 30.0 * (Print(3) - Print(2));
		CheckClose(a.index->ReferenceCpi(Date(15, 6, 2025)), want, 1e-10,
		           "CPI(m-3) + (d-1)/N (CPI(m-2) - CPI(m-3)) -- was CPI(m-4)..CPI(m-3), (d-1)/(N-1)");
		CheckClose(a.index->ReferenceCpi(Date(1, 6, 2025)), Print(2), 1e-10, "on the 1st: CPI(m-3) exactly");
		CheckClose(a.index->ReferenceCpi(Date(31, 7, 2025)), Print(3) + 30.0 / 31.0 * (Print(4) - Print(3)), 1e-10,
		           "31 July: 30/31 of the way to May");

		const Built flat = Cpi({}, true, false);
		CheckClose(flat.index->ReferenceCpi(Date(15, 6, 2025)), Print(2), 1e-10, "not interpolated: CPI(m-3)");
	}

	void PillarSitsOnTheLastMonthRead()
	{
		nxtest::Section("An interpolated swap's pillar is the month after (maturity - lag)");
		Check(NxInflationIndex::PillarMonth(Date(2, 12, 2027), 3, true) == Date(1, 10, 2027),
		      "Dec 2027 maturity, lag 3, interpolated: pillar October (reads Sep and Oct)");
		Check(NxInflationIndex::PillarMonth(Date(2, 12, 2027), 3, false) == Date(1, 9, 2027),
		      "not interpolated: September");
	}

	double SeasonSum(const std::vector<double> & c) { return std::accumulate(c.begin(), c.end(), 0.0); }

	void SeasonalityIsShiftedToZeroSum()
	{
		nxtest::Section("Seasonality shifted to sum to zero, prices unchanged");
		std::vector<double> raw = { 0.10, 0.25, 0.40, 0.20, 0.10, 0.00, -0.05, -0.10, 0.05, 0.00, -0.15, -0.20 };
		std::vector<double> shifted = raw;
		for(double & c : shifted) c += 0.70;   // the same pattern, offset

		const Built a = Cpi(raw), b = Cpi(shifted);
		CheckClose(SeasonSum(a.index->SeasonCoefs()), 0.0, 1e-14, "stored coefficients sum to zero");
		CheckClose(a.index->SeasonCoefs()[2] - a.index->SeasonCoefs()[1], 0.15, 1e-14,
		           "the pattern is kept: March - February is still 0.15");
		for(int i = 0; i < 12; ++i)
			CheckClose(a.index->SeasonCoefs()[i], b.index->SeasonCoefs()[i], 1e-14,
			           "an offset input gives the same coefficients, month " + std::to_string(i + 1));

		// Same rates, whatever the offset: the CPI is unchanged.
		double worst = 0.0;
		for(int y = 1; y <= 6; ++y)
		{
			Date end = kToday;
			end.AddMonth(12 * y + 1);
			worst = std::max(worst, std::fabs(a.index->IndexRate(kToday, end, "Z") - b.index->IndexRate(kToday, end, "Z")));
		}
		Check(worst < 1e-12, "index rates identical with offset coefficients (|d| " + std::to_string(worst) + ")");
	}

	void NoSeasonalityIsTwelveZeros()
	{
		nxtest::Section("edge: no coefficients means no seasonality");
		const Built a = Cpi({});
		Check(a.index->SeasonCoefs() == std::vector<double>(12, 0.0), "12 zeros");
		const Built b = Cpi(std::vector<double>(12, 0.3));
		double worst = 0.0;
		for(double c : b.index->SeasonCoefs()) worst = std::max(worst, std::fabs(c));
		Check(b.index->SeasonCoefs().size() == 12 && worst < 1e-15, "a constant is no seasonality either");
	}

	void BadInputsAreRefused()
	{
		nxtest::Section("failure: 11 coefficients, no published CPI");
		CheckThrows([]{ Cpi(std::vector<double>(11, 0.1)); }, "12 monthly coefficients", "11 coefficients (was an out-of-bounds read)");
		CheckThrows([]{ Cpi({}, false); }, "at least one published CPI", "no publication (was pubDt[0] on an empty vector)");
	}
}

int main()
{
	nxtest::Run("InsertBelowTheMinimum", InsertBelowTheMinimum);
	nxtest::Run("SeasonalityIsShiftedToZeroSum", SeasonalityIsShiftedToZeroSum);
	nxtest::Run("NoSeasonalityIsTwelveZeros", NoSeasonalityIsTwelveZeros);
	nxtest::Run("MarketInterpolatedCpi", MarketInterpolatedCpi);
	nxtest::Run("PillarSitsOnTheLastMonthRead", PillarSitsOnTheLastMonthRead);
	nxtest::Run("BadInputsAreRefused", BadInputsAreRefused);
	return nxtest::Report("test_inflation_seasonality");
}
