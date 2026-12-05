#include "NX_SwapLegPricer_NxSwapLegPricer.h"

#include <algorithm>
#include <string>

#include "NX_RateTools.h"

namespace NitroX
{

	std::string NxSwapLegPricer::PricerType() const
	{
		std::string res = "NxSwapLegPricer";
		return res;
	}

	double NxSwapLegPricer::CalcPv(const NxSwapLeg & swapLeg, const DiscountLoc * discLoc, const IndexLoc * indexLoc,  const Date & dt, bool useFixRate)const
	{
		// Reason: cut at the curve's start date, not at dt -- a flow before the
		// curve date is paid. NxSwapLeg::Pv and CalcCancellation cut at the date
		// they are given; the two agree whenever dt is the curve date, which is
		// how every caller prices today.
		const double fixRate = useFixRate ? swapLeg.CouponFixRate() : 0.0;	// simple rate, so Coverage(i) * fixRate is the coupon even on a "Z" leg
		const std::vector<NxLegFlow> flows = swapLeg.Flows(discLoc->StartDate(), indexLoc, fixRate);
		double res = 0.0;
		for(size_t k = 0; k < flows.size(); ++k)
		{
			res += discLoc->DiscountFactor(dt, flows[k].date) * (flows[k].interest + flows[k].principal);
		}
		return res;
	}

	NxSwapLegCancelRes NxSwapLegPricer::CalcCancellation(const NxSwapLeg & swapLeg, const DiscountLoc * discLoc, const IndexLoc * indexLoc,  const Date & cancelDt)
	{
		NxSwapLegCancelRes res;
		res.pvDate = cancelDt;
		res.totPv = 0.0;

		// The report shows the rate as quoted; the cash flows use its simple
		// equivalent, which is what Coverage(i) multiplies (see CouponFixRate).
		const double quotedFixRate = swapLeg.FixRate();
		const std::vector<NxLegFlow> flows = swapLeg.Flows(cancelDt, indexLoc, swapLeg.CouponFixRate());
		for(size_t k = 0; k < flows.size(); ++k)
		{
			const NxLegFlow & f = flows[k];
			const double df = discLoc->DiscountFactor(cancelDt, f.date);
			res.flowDates.push_back(f.date);
			res.notional.push_back(f.notional);
			res.fixRate.push_back(f.period == 0 ? 0.0 : quotedFixRate);	// the exchange row pays no coupon
			res.floatRate.push_back(f.floatRate);
			res.coverage.push_back(f.coverage);
			res.expInterest.push_back(f.interest);
			res.expPrincipal.push_back(f.principal);
			// Reason: every row, the exchange row included, shows the discount
			// factor its pv uses, so pv = (interest + principal) * df holds on
			// each one.
			res.df.push_back(df);
			// Principal and interest fall on the same date and share the discount
			// factor.
			res.pv.push_back(df * (f.interest + f.principal));
			res.totPv += res.pv.back();
		}
		// A first row with nothing to pay -- no exchange on a leg that has not
		// started, or a zero coupon -- is dropped from the table; it adds zero.
		if(!res.pv.empty() && res.expInterest[0] == 0.0 && res.expPrincipal[0] == 0.0)
		{
			res.flowDates.erase(res.flowDates.begin());
			res.notional.erase(res.notional.begin());
			res.floatRate.erase(res.floatRate.begin());
			res.fixRate.erase(res.fixRate.begin());
			res.coverage.erase(res.coverage.begin());
			res.expInterest.erase(res.expInterest.begin());
			res.expPrincipal.erase(res.expPrincipal.begin());
			res.df.erase(res.df.begin());
			res.pv.erase(res.pv.begin());
		}
		return res;
	}

	double NxSwapLegPricer::CalcSensi(const NxSwapLeg & swapLeg, const DiscountLoc * discLoc,  const Date & dt, const double inflaRate)const
	{
		if(swapLeg.NbFlowDates() < 2)return 0.0;

		// Reason: the annuity runs over exactly the periods CalcPv values -- the
		// same generator, the same cut-off at the curve date, the running period
		// at full coverage -- so a seasoned par rate zeroes the PV. Keeping only
		// periods *starting* on or after today would drop a seasoned leg's
		// running coupon; sharing one generator keeps the two consistent.
		const std::vector<NxLegFlow> flows = swapLeg.Flows(discLoc->StartDate(), NULL, 0.0);
		double res = 0.0;
		for(size_t k = 0; k < flows.size(); ++k)
		{
			if(flows[k].period == 0)continue;	// the exchange row has no coupon
			res += discLoc->DiscountFactor(dt, flows[k].date) * flows[k].coverage * flows[k].notional;
		}

		// A zero-coupon leg's annuity above is per unit of the simple 30/360 rate;
		// its PV01 is per unit of the quoted ZC rate, so multiply by d(simple)/d(ZC).
		std::string basis = swapLeg.Basis();
		if(inflaRate != -100.0 && (basis == "z" || basis == "Z"))
		{
			// Reason: the derivative is taken with a 0.01bp central difference
			// and scaled to 1bp -- first-order, with none of the convexity a
			// one-sided 1bp step carries (that overstates a 5Y PV01 by ~2e-4).
			// The library convention for every sensitivity, as CalcShapeRisk's
			// epsi = 1e-6 already does.
			const double epsi = RateTool::RATE_SENSI_BUMP;
			const double zcRate = inflaRate;
			const double bbUp = RateTool::ConvertRate(swapLeg.StartDate(), swapLeg.EndDate(), zcRate + 0.5*epsi, "Z", "BB");
			const double bbDown = RateTool::ConvertRate(swapLeg.StartDate(), swapLeg.EndDate(), zcRate - 0.5*epsi, "Z", "BB");
			res *= (bbUp - bbDown) / epsi;
		}
		return res;	
	}

	double NxSwapLegPricer::CalcFixRate(const NxSwapLeg & swapLeg, const DiscountLoc * discLoc, const IndexLoc * indexLoc,  const Date & dt, double targetPv)const
	{
		double floatPv = this->CalcPv(swapLeg, discLoc, indexLoc, dt, false);	//PV of the floating side alone
		double res = (targetPv-floatPv)/this->CalcSensi(swapLeg, discLoc, dt);
		std::string basis = swapLeg.Basis();
		if(basis == "z" || basis == "Z")	//a workaround for the zero-coupon inflation swap conventions
		{
			res = RateTool::ConvertRate(swapLeg.StartDate(), swapLeg.EndDate(), res, "BB", "Z");
		}
		return res;	
	}
}