#ifndef __NX_DISCOUNTLOC_NXCALIBBOND_H__
#define __NX_DISCOUNTLOC_NXCALIBBOND_H__

#include "NX_Date.h"
#include "NX_DiscountLoc_ZcCurve.h"
#include "NX_DiscountLoc_NxZcCurve.h"
#include "NX_DiscountLoc_NxShape.h"

#include "NX_Schedule.h"

namespace NitroX
{
	class NxCalibBond: public Schedule
	{
	private:
		double mTargetRate;
		double mTargetPv;

	public:
		void SetTargetRate(const double & target);
		const double & TargetRate()const;
		void SetTargetPv(const double & target);
		const double & TargetPv()const;
		double CalcPv(const NitroX::ZcCurve * zcCurve, double fixRate)const;
		double CalcSensi(const NitroX::ZcCurve * zcCurve)const;
		double CalcFixRate(const NitroX::ZcCurve * zcCurve, const double & targetPv=0.0)const;
		bool CalibZcCurve(NitroX::NxZcCurve & zcCurve, double accuracy=0.000000001, int maxSteps=30);
		
	};
}

#endif /* __NX_DISCOUNTLOC_NXCALIBBOND_H__ */