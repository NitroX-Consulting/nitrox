// NxInflationIndex::CalcSeasonalityCoefs, the seasonality estimator.
//
// Smoothing the seasonal + irregular component with (1,2,3,2,1)/9 across
// ADJACENT months would turn a pure +1 January effect into +0.250 in January,
// spread over November..March. The smoothing runs across the same month of
// neighbouring years (X-11's 3x3 seasonal filter, lags 12 and 24), so a pure
// seasonal pattern on a linear trend is recovered exactly. A series with a
// missing month is refused rather than silently misassigned.
#include "nx_test.h"

#include <cmath>
#include <numeric>
#include <string>
#include <vector>

#include "NX_Date.h"
#include "NX_IndexLoc_NxInflationIndex.h"

using namespace NitroX;
using nxtest::Check;
using nxtest::CheckClose;
using nxtest::CheckThrows;

namespace
{
	/// `months` monthly prints from January 2019: a linear trend plus `pattern`
	/// (index points, January first) plus an optional irregular term.
	void Series(int months, const std::vector<double> & pattern, std::vector<Date> & d,
	            std::vector<double> & v, double noise = 0.0)
	{
		d.clear();
		v.clear();
		for(int m = 0; m < months; ++m)
		{
			Date x(1, 1, 2019);
			x.AddMonth(m);
			d.push_back(x);
			// a deterministic +/- irregular term, alternating by month
			const double irregular = noise * ((m % 2 == 0) ? 1.0 : -1.0);
			v.push_back(250.0 + 0.6 * m + pattern[m % 12] + irregular);
		}
	}

	std::vector<double> Demeaned(std::vector<double> p)
	{
		const double mean = std::accumulate(p.begin(), p.end(), 0.0) / 12.0;
		for(double & x : p) x -= mean;
		return p;
	}

	void PureJanuaryEffectIsRecovered()
	{
		nxtest::Section("a pure +1 January effect comes back at +0.917 (was +0.250)");
		std::vector<double> pattern(12, 0.0);
		pattern[0] = 1.0;
		std::vector<Date> d;
		std::vector<double> v;
		Series(84, pattern, d, v);   // seven years
		const std::vector<double> c = NxInflationIndex::CalcSeasonalityCoefs(d, v);
		const std::vector<double> want = Demeaned(pattern);
		for(int m = 0; m < 12; ++m)
			CheckClose(c[m], want[m], 1e-10, "month " + std::to_string(m + 1));
		CheckClose(std::accumulate(c.begin(), c.end(), 0.0), 0.0, 1e-12, "the twelve sum to zero");
	}

	void FullPatternAndUnsortedInput()
	{
		nxtest::Section("a full twelve-month pattern, input in any order");
		const std::vector<double> pattern = { 0.30, 0.55, 0.80, 0.40, 0.20, 0.10,
		                                      -0.05, -0.15, 0.05, -0.10, -0.40, -0.55 };
		std::vector<Date> d;
		std::vector<double> v;
		Series(72, pattern, d, v);
		std::vector<Date> rd(d.rbegin(), d.rend());
		std::vector<double> rv(v.rbegin(), v.rend());
		const std::vector<double> c = NxInflationIndex::CalcSeasonalityCoefs(rd, rv);
		const std::vector<double> want = Demeaned(pattern);
		for(int m = 0; m < 12; ++m)
			CheckClose(c[m], want[m], 1e-10, "month " + std::to_string(m + 1));
	}

	void IrregularIsSmoothedAcrossYears()
	{
		nxtest::Section("an irregular term is averaged across years, not spread over months");
		std::vector<double> pattern(12, 0.0);
		pattern[6] = 0.8;   // July
		std::vector<Date> d;
		std::vector<double> v;
		Series(96, pattern, d, v, 0.05);
		const std::vector<double> c = NxInflationIndex::CalcSeasonalityCoefs(d, v);
		const std::vector<double> want = Demeaned(pattern);
		// The alternating +/-0.05 term is itself 2-periodic, so it shows up as
		// a +/-0.05 pattern by month parity; the July effect must not leak into
		// June or August beyond that.
		CheckClose(c[6] - c[4], want[6] - want[4], 1e-10, "July minus May: the effect, nothing spread");
		CheckClose(c[5] - c[7], 0.0, 1e-10, "June and August equal: no leakage from July");
	}

	void ShortSeriesGivesZeros()
	{
		nxtest::Section("edge: under two years after the trend, twelve zeros");
		std::vector<double> pattern(12, 0.0);
		pattern[0] = 1.0;
		std::vector<Date> d;
		std::vector<double> v;
		Series(23, pattern, d, v);
		const std::vector<double> c = NxInflationIndex::CalcSeasonalityCoefs(d, v);
		Check(c == std::vector<double>(12, 0.0), "23 prints: no estimate");
		Series(24, pattern, d, v);
		const std::vector<double> c24 = NxInflationIndex::CalcSeasonalityCoefs(d, v);
		CheckClose(c24[0], Demeaned(pattern)[0], 1e-10, "24 prints: one value per month, January recovered");
	}

	void GapIsRefused()
	{
		nxtest::Section("failure: a missing month is refused, not misassigned");
		std::vector<double> pattern(12, 0.0);
		std::vector<Date> d;
		std::vector<double> v;
		Series(48, pattern, d, v);
		d.erase(d.begin() + 20);
		v.erase(v.begin() + 20);
		CheckThrows([&]{ NxInflationIndex::CalcSeasonalityCoefs(d, v); }, "consecutive monthly",
		            "September 2020 missing");
		std::vector<Date> dd(d.begin(), d.begin() + 30);
		std::vector<double> vv(v.begin(), v.begin() + 29);
		CheckThrows([&]{ NxInflationIndex::CalcSeasonalityCoefs(dd, vv); }, "same number",
		            "dates and values of different lengths");
	}
}

int main()
{
	nxtest::Run("PureJanuaryEffectIsRecovered", PureJanuaryEffectIsRecovered);
	nxtest::Run("FullPatternAndUnsortedInput", FullPatternAndUnsortedInput);
	nxtest::Run("IrregularIsSmoothedAcrossYears", IrregularIsSmoothedAcrossYears);
	nxtest::Run("ShortSeriesGivesZeros", ShortSeriesGivesZeros);
	nxtest::Run("GapIsRefused", GapIsRefused);
	return nxtest::Report("test_seasonality_estimator");
}
