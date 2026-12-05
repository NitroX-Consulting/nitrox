#ifndef __NX_RATETOOLS_H__
#define __NX_RATETOOLS_H__

#include <string>

#include "NX_Date.h"
#include <cmath>


namespace NitroX
{
	class RateTool
	{
	public:
		// House convention for rate sensitivities: shift 0.01bp, report per 1bp
		// (first-order, no convexity). Shared by the ZC leg PV01
		// (NxSwapLegPricer::CalcSensi) and the portfolio risk functions
		// (NxPortfolio::CalcShapeRisk, CalcCcyRisk), so they cannot drift apart.
		static constexpr double RATE_SENSI_BUMP = 0.000001;

		static double DiscountFactor(const Date& startdt, const Date& enddt, double rate, std::string basis)
		{
		if (basis == "C" || basis == "Z" || basis == "c" || basis == "z")	//continuously compounded
		{
			if(basis=="Z" || basis=="z")
			{
				double t = Date::Coverage(startdt, enddt, "BB"); //30/360 here so that whole years give integer powers
				return (1.0/pow(1+rate, t));
			}
			else
				return (exp(-rate*(double)(enddt-startdt)/365.25));
		}
		else
			return (1/(1+rate*Date::Coverage(startdt, enddt, basis)));

		};

		static double ImpliedRate(const Date& startdt, const Date& enddt, double df, std::string basis)
		{
			double res = 0;
			if (basis == "C" || basis == "Z" || basis == "c" || basis == "z") //C = zero coupon compounded continuously, Z = zero coupon compounded annually
			{
				if(basis=="Z" || basis=="z")
				{
					double t = Date::Coverage(startdt, enddt, "BB"); //30/360 here so that whole years give integer powers
					res = pow(1.0/df, 1.0/t)-1.0;
				}
				else
				{
					double t = ((double)(enddt-startdt))/365.25;
					res = -log(df)/t;
				}
				return res;
			}
			else
			{
				res = ((1/df)-1)/Date::Coverage(startdt, enddt, basis);
			}
			return res;
		};

		static double ConvertRate(const Date& startdt, const Date& enddt, double rate, std::string originBase, std::string destBase)
		{
			double df = DiscountFactor(startdt, enddt, rate, originBase);
			return  ImpliedRate(startdt ,enddt , df, destBase);
		};

	};
}

#endif /* __NX_RATETOOLS_H__ */