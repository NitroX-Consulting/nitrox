#include "NX_DiscountLoc_NxCalibBond.h"
#include "NX_Error.h"

#include <cmath>
#include <string>

namespace NitroX
{
	void NxCalibBond::SetTargetRate(const double & target)
	{
		this->mTargetRate = target;
	};

	const double & NxCalibBond::TargetRate()const
	{
		return this->mTargetRate;
	};

	void NxCalibBond::SetTargetPv(const double & target)
	{
		this->mTargetPv = target;
	};

	const double & NxCalibBond::TargetPv()const
	{
		return this->mTargetPv;
	};

	double NxCalibBond::CalcPv(const NitroX::ZcCurve * zcCurve, double fixRate)const
	{
		int nbFlows = this->vFlowDates.size();
		if(nbFlows==0)return 0.0;
		double res = 0.0;

		double dfEnd = zcCurve->DiscountFactor(this->vFlowDates[nbFlows-1]);
		double dfStart = zcCurve->DiscountFactor(this->vFlowDates[0]);
		res = dfEnd - dfStart;

		int i;
		for(i=1; i<nbFlows ;i++)
		{
			res += fixRate * this->vCoverage[i] * zcCurve->DiscountFactor(this->vFlowDates[i]);
		};
		return res;
	};

	double NxCalibBond::CalcSensi(const NitroX::ZcCurve * zcCurve)const
	{
		int nbFlows = this->vFlowDates.size();
		if(nbFlows==0)return 0.0;

		double res = 0.0;
		double df = 1.0;
		int i;
		for(i=1; i<nbFlows ;i++)
		{
			df = zcCurve->DiscountFactor(this->vFlowDates[i]);
			res += this->vCoverage[i] * df;
		}
		return res;
	};

	double NxCalibBond::CalcFixRate(const NitroX::ZcCurve * zcCurve, const double & targetPv)const
	{
		int nbFlows = this->vFlowDates.size();
		if(nbFlows==0)return 0.0;

		double res = (targetPv-this->CalcPv(zcCurve, 0.0))/this->CalcSensi(zcCurve);
		return res;			
	};

	bool NxCalibBond::CalibZcCurve(NitroX::NxZcCurve & zcCurve, double accuracy, int maxSteps)
	{
		double epsi = 0.00001;
		double targetPrc = this->TargetRate();
		double rate0 = targetPrc;
		Date matDt = this->EndDate();

		zcCurve.SetZeroRate(matDt, rate0);
		int i;
		double prc0, prc1;
		for (i=0; i<maxSteps; i++)
		{
			prc0 = this->CalcFixRate(&zcCurve);
			if(std::fabs(prc0-targetPrc)< accuracy)
				return true;
			else
			{
				zcCurve.SetZeroRate(matDt, rate0+epsi);

				prc1 = this->CalcFixRate(&zcCurve);
				rate0 += (targetPrc-prc0) * epsi /(prc1-prc0);  
				zcCurve.SetZeroRate(matDt, rate0);
			}
		}
		// throw if we have not converged within maxSteps iterations
		throw NitroX::Error("Error : ZcCurve could not be calibrated on CalibBond.");
	};
}
