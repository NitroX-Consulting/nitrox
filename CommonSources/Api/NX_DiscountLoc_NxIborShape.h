#ifndef __NX_DISCOUNTLOC_NXIBORSHAPE_H__
#define __NX_DISCOUNTLOC_NXIBORSHAPE_H__

#include <string>
#include <vector>
#include <memory>

#include "NX_Datas_NxIborData.h"
#include "NX_DiscountLoc_NxShape.h"
#include "NX_DiscountLoc_NxZcCurve.h"
#include "NX_DiscountLoc_NxDiracs.h"
#include "NX_DiscountLoc_NxCalibBond.h"

namespace NitroX
{
	class NxIborShape: public NxShape
	{
	private:
		std::shared_ptr<NitroX::NxIborData> pData;

		std::string mCcy;
		std::string mDataName;
		std::vector<std::string>  vCashTenors;
		std::vector<double>  vCashQuotes;
		std::vector<Date> vDiracDates;
		std::vector<double> vDiracRates; 
		std::string mDiracBasis;

		char mInterp;
		
		NitroX::NxZcCurve mBaseZc;
		NitroX::NxDiracs mDiracs;

		Date mLastTenorMat;

		bool CalibBaseZc(const NxCalibBond & calBond, double accuracy=0.000000001, int maxSteps=30);
		void Calibrate(const std::shared_ptr<NitroX::NxIborData> nxIborData, const std::vector<std::string> & cashTenors, const std::vector<double> & cashQuotes, const std::vector<Date> & diracDates, const std::vector<double> & diracRates, const std::string & diracBasis);
	public:
		NxIborShape();
		std::shared_ptr<NitroX::NxShape> MakeCopy()const;
		
		NxIborShape(
			const Date & startDate, 
			const std::shared_ptr<NitroX::NxIborData> nxIborData, 
			const std::vector<std::string> & cashTenors, const std::vector<double> & cashQuotes, 
			const std::vector<Date> & diracDates, const std::vector<double> & diracRates, const std::string & diracBasis, 
			char interp = 'l'
			);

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
			return NitroX::StringTool::fixingMatToFreq(this->pData->FixingMat());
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
			return (this->pData->Name()+StringTool::intToString(this->pData->FixingMat()));
		};


	};
}

#endif /* __NX_DISCOUNTLOC_NXIBORSHAPE_H__ */