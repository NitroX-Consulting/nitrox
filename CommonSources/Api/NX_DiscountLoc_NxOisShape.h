#ifndef __NX_DISCOUNTLOC_NXOISSHAPE_H__
#define __NX_DISCOUNTLOC_NXOISSHAPE_H__

#include <string>
#include <vector>
#include <memory>

#include "NX_Datas_NxOisData.h"
#include "NX_Datas_NxIborData.h"
#include "NX_DiscountLoc_NxShape.h"
#include "NX_DiscountLoc_NxZcCurve.h"
#include "NX_DiscountLoc_NxDiracs.h"
#include "NX_DiscountLoc_NxCalibBond.h"

#include "NX_DiscountLoc_ZcCurveCache.h"

namespace NitroX
{
	class NxOisShape: public NxShape
	{
	private:
		std::shared_ptr<NitroX::NxOisData> pData;

		std::string mCcy;
		std::string mDataName;
		char mInterp;
		NitroX::NxZcCurve mBaseZc;
		NitroX::NxZcCurve mDevZc;
		NitroX::NxDiracs mDiracs;
		NitroX::ZcCurveCache mCache;

		Date mLastTenorMat;
		bool CalibDevZc(const NxCalibBond & calBond, double accuracy=0.000000001, int maxSteps=100);
		void Calibrate(const std::shared_ptr<NitroX::NxOisData> nxOisData, const std::shared_ptr<NitroX::NxIborData> nxIborData);
		void GetZcAndDf(const Date & date, double & zcRate, double & df);
		
	public:
		NxOisShape();
		void DeactivateCache()
		{
			this->mCache.Deactivate();
		};
		std::shared_ptr<NitroX::NxShape> MakeCopy()const;

		NxOisShape(const Date & startDate, const std::shared_ptr<NitroX::NxOisData> nxOisData, char interp = 'l');
		NxOisShape(const Date & startDate, const std::shared_ptr<NitroX::NxOisData> nxOisData, const std::shared_ptr<NitroX::NxIborData> nxIborData, char interp = 'l');

		void RiskRecalibrate(const std::vector<std::string> & fraTenors, const std::vector<double> & fraQuotes, const std::vector<std::string> & swapTenors, const std::vector<double> & swapQuotes, const std::vector<Date> & customStartDt, const std::vector<Date> & customEndDt, const std::vector<double> & customDtQuotes, char riskInterp);	// recalibrate the shape on the swapTenors with swapQuotes

		const std::string & Ccy()const;
		const std::string& HolidayCurrencies()const;
		const std::string& BizzDayRule()const;
		const char RollRule()const;

		const std::string & DataName()const;
		const Date& LastTenorMat()const;

		double ZcRate(const Date & date)const;
		double ZcRate(const Date & startDate, const Date & endDate)const;

		double DiscountFactor(const Date & date)const;
		double DiscountFactor(const Date & toDate, const Date & fromDate)const;

		char CalibFloatFreq(long matDays)const
		{
			return this->pData->FloatFreq(matDays);
		};

		std::string CalibFloatBasis()const
		{
			return this->pData->FloatBasis();
		};

		char CalibFixFreq(long matDays)const
		{
			return this->pData->FixFreq(matDays);
		};
			
		std::string CalibFixBasis(long matDays)const
		{
			return this->pData->FixBasis(matDays);
		};
		
		std::string CalibIndexName()const
		{
			return this->pData->Name();
		};
		std::string CalibFullIndexName()const
		{
			return this->pData->Name();
		};
	};
}

#endif /* __NX_DISCOUNTLOC_NXOISSHAPE_H__ */