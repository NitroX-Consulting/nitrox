// NxOisIndex::IndexRate: the rate an OIS float period accrues.
//
// The index adds a calibrated ZC spread to its shape. Returning the period's
// continuously compounded zero-rate difference (Act/365.25), which the OIS
// float leg would then use as a simple rate in the float basis (Act/360), is
// wrong by an amount that depends on the period length -- about +4 bp on one
// day, +3 bp on a futures quarter, +2 bp on six months, ~0 on a year -- and the
// spread absorbs it. Beside quarterly futures and annual swap periods it piles up in
// the first gap after the strip: on the USD demo the overnight forward would jump
// +14.5 bp for the one day between U27's IMM end (2027-12-15, a spread knot)
// and the Dec-27 FOMC step (2027-12-16), and sit ~22 bp above the shape all
// the way to the 18M pillar.
//
// The curve here is the demo's: SOFR, four SR3 quarters Z26..U27, 1W and 18M
// to 30Y swaps (1M..1Y are dropped by pillar rule 4), FOMC steps. With no
// funding margin the shape alone already reprices every quote, so the index
// should add nothing: its forward must equal the shape's on every day.
#include "nx_test.h"

#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "NX_Date.h"
#include "NX_Datas_NxOisData.h"
#include "NX_DiscountLoc_NxDiscountLoc.h"
#include "NX_DiscountLoc_NxOisShape.h"
#include "NX_IndexLoc_NxCalibSwap.h"
#include "NX_IndexLoc_NxOisIndex.h"
#include "NX_Params_NxIndexParam.h"

using namespace NitroX;
using nxtest::Check;
using nxtest::CheckClose;

namespace
{
	const Date kToday(30, 11, 2026);

	const std::vector<std::string> kTenors = { "1W","1M","3M","6M","9M","1Y","18M","2Y","3Y","4Y",
	                                           "5Y","7Y","10Y","12Y","15Y","20Y","25Y","30Y" };
	const std::vector<double> kQuotesPct = { 3.630,3.620,3.560,3.470,3.390,3.320,3.240,3.200,3.210,
	                                         3.250,3.300,3.400,3.550,3.620,3.700,3.750,3.720,3.650 };
	const std::vector<Date> kFutStart = { Date(16,12,2026), Date(17,3,2027), Date(16,6,2027), Date(15,9,2027) };
	const std::vector<Date> kFutEnd   = { Date(17,3,2027), Date(16,6,2027), Date(15,9,2027), Date(15,12,2027) };
	const std::vector<double> kFutFwd = { 0.03579832, 0.03379374, 0.03198758, 0.03077982 };

	std::vector<Date> Fomc()
	{
		return { Date(10,12,2026), Date(28,1,2027), Date(18,3,2027), Date(29,4,2027), Date(17,6,2027),
		         Date(29,7,2027), Date(23,9,2027), Date(4,11,2027), Date(16,12,2027), Date(27,1,2028),
		         Date(16,3,2028), Date(4,5,2028), Date(15,6,2028), Date(27,7,2028), Date(21,9,2028),
		         Date(2,11,2028), Date(14,12,2028) };
	}

	struct Curve
	{
		std::shared_ptr<NxOisData> data;
		std::shared_ptr<NxOisShape> shape;
		std::shared_ptr<NxOisIndex> index;
	};

	/// The demo's SOFR curve; past fixings optional (for a seasoned period).
	Curve Demo(const std::vector<Date> & fixDates = {}, const std::vector<double> & fixRates = {})
	{
		auto param = std::make_shared<NxIndexParam>("USD", "SOFR", "USD", "2USD", 'm', "MM", 370,
		                                            "MM", 'A', 'A', "MM", 'A', 'A');
		std::vector<double> q;
		for(double x : kQuotesPct) q.push_back(x / 100.0);
		const std::vector<std::string> none;
		const std::vector<double> noQ;
		const std::vector<Date> noD;
		Curve c;
		c.data = std::make_shared<NxOisData>(param, 0.0363, kTenors, q, none, noQ, kFutStart, kFutEnd,
		                                     kFutFwd, noD, noQ, "MM", Fomc(), fixDates, fixRates, true);
		c.shape = std::make_shared<NxOisShape>(kToday, c.data, 'm');
		// Zero funding margin: the discount curve is the shape itself.
		c.index = std::make_shared<NxOisIndex>(std::make_shared<NxDiscountLoc>(c.shape), c.shape, c.data);
		return c;
	}

	/// The simple Act/360 rate the shape's discount factors give over [a, b).
	double ShapeRate(const Curve & c, const Date & a, const Date & b)
	{
		return (c.shape->DiscountFactor(a) / c.shape->DiscountFactor(b) - 1.0) / Date::Coverage(a, b, "MM");
	}

	Date NextDay(const Date & d)
	{
		Date n = d;
		n.AddDay(1);
		return n;
	}

	void OvernightForwardEqualsTheShape()
	{
		nxtest::Section("index O/N forward = shape O/N forward, every day to 2029");
		const Curve c = Demo();
		double worst = 0.0;
		Date worstDay = kToday;
		for(Date d = kToday; d < Date(1,1,2029); d = NextDay(d))
		{
			const double gap = std::fabs(c.index->IndexRate(d, NextDay(d), "MM") - ShapeRate(c, d, NextDay(d)));
			if(gap > worst) { worst = gap; worstDay = d; }
		}
		Check(worst < 1e-10, "worst |index - shape| " + std::to_string(worst * 1e4) + " bp on "
		      + std::to_string(worstDay.Year()) + "-" + std::to_string(worstDay.Month()) + "-"
		      + std::to_string(worstDay.Day()) + " (was 28.6 bp, the day before 18M)");
	}

	void NoJumpAtTheLastFuturesEnd()
	{
		nxtest::Section("edge: no jump on U27's IMM end, the day before an FOMC date");
		const Curve c = Demo();
		const double before = c.index->IndexRate(Date(14,12,2027), Date(15,12,2027), "MM");
		const double on = c.index->IndexRate(Date(15,12,2027), Date(16,12,2027), "MM");
		CheckClose(1e4 * (on - before), 0.0, 0.05, "2027-12-15 sits level with 2027-12-14 (was +14.5 bp)");
		// The FOMC step itself is a step of the shape, kept: it starts on 12-16.
		const double after = c.index->IndexRate(Date(16,12,2027), Date(17,12,2027), "MM");
		Check(std::fabs(1e4 * (after - on)) > 1.0, "the Dec-27 FOMC step is still there, on 12-16");
	}

	void EveryQuoteStillReprices()
	{
		nxtest::Section("every swap and future reprices on the index");
		const Curve c = Demo();
		Date vd = kToday;
		vd.ValueDate(c.data->BizzDayRule());
		double worst = 0.0;
		for(std::size_t i = 0; i < kTenors.size(); ++i)
		{
			// 1M..1Y are dropped by pillar rule 4; the rest are calibrated.
			if(kTenors[i] == "1M" || kTenors[i] == "3M" || kTenors[i] == "6M" || kTenors[i] == "9M"
			   || kTenors[i] == "1Y")
				continue;
			const Date mat = Date::GetFwdDate(vd, kTenors[i], c.data->HolidayCurrencies());
			const long days = mat - vd;
			NxCalibSwap s;
			s.Init(kToday, c.data->BizzDayRule(), "", kTenors[i], c.data->HolidayCurrencies(),
			       c.data->RollRule(), c.data->FixFreq(days), c.data->FixBasis(days),
			       c.data->FloatFreq(days), c.data->FloatBasis());
			worst = std::max(worst, std::fabs(s.CalcFixRate(c.index.get()) - kQuotesPct[i] / 100.0));
		}
		for(std::size_t i = 0; i < kFutStart.size(); ++i)
		{
			const long days = kFutEnd[i] - kFutStart[i];
			NxCalibSwap s;
			s.Init(kFutStart[i], kFutEnd[i], c.data->HolidayCurrencies(), c.data->RollRule(),
			       c.data->FixFreq(days), c.data->FixBasis(days), c.data->FloatFreq(days),
			       c.data->FloatBasis());
			worst = std::max(worst, std::fabs(s.CalcFixRate(c.index.get()) - kFutFwd[i]));
		}
		// The index's spread solver stops at 1e-9 in rate (CalibZcSpreads).
		Check(worst < 1e-9, "worst |par - quote| " + std::to_string(worst * 1e4) + " bp");
	}

	void SeasonedPeriodCompounds()
	{
		nxtest::Section("a seasoned period: past fixings compounded with the forward");
		// Five fixings of the week before the valuation date.
		const std::vector<Date> fd = { Date(23,11,2026), Date(24,11,2026), Date(25,11,2026),
		                               Date(26,11,2026), Date(27,11,2026) };
		const std::vector<double> fr(fd.size(), 0.0365);
		const Curve c = Demo(fd, fr);
		const Date from(23,11,2026), to(23,2,2027);
		const double past = c.data->PastFixings().GetAccrued(from, kToday);
		const double fwd = c.shape->DiscountFactor(kToday) / c.shape->DiscountFactor(to);
		const double want = (past * fwd - 1.0) / Date::Coverage(from, to, "MM");
		CheckClose(c.index->IndexRate(from, to, "MM"), want, 1e-12,
		           "(past accrual x forward accrual - 1) / coverage");
	}
}

int main()
{
	nxtest::Run("OvernightForwardEqualsTheShape", OvernightForwardEqualsTheShape);
	nxtest::Run("NoJumpAtTheLastFuturesEnd", NoJumpAtTheLastFuturesEnd);
	nxtest::Run("EveryQuoteStillReprices", EveryQuoteStillReprices);
	nxtest::Run("SeasonedPeriodCompounds", SeasonedPeriodCompounds);
	return nxtest::Report("test_ois_index_rate");
}
