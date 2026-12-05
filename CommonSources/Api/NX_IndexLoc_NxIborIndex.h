#ifndef __NX_INDEXLOC_NXIBORINDEX_H__
#define __NX_INDEXLOC_NXIBORINDEX_H__

#include <string>
#include <memory>

#include "NX_IndexLoc_Abstract.h"
#include "NX_DiscountLoc_NxShape.h"
#include "NX_Datas_NxIborData.h"
#include "NX_SmartVector_NxSmartVectorImp.h"
#include "NX_IndexLoc_NxCalibSwap.h"


namespace NitroX
{
	class NxIborIndex: public IndexLoc
	{
	private:
		std::shared_ptr<NitroX::NxShape> pShape;
		std::shared_ptr<NitroX::NxIborData> pData;
		NitroXimp::NxSmartVectorImp mFwdSpreads;

		bool CalibFwdSpreads(const NxCalibSwap & calSwap, double accuracy=0.000000001, int maxSteps=30);
		void Calibrate();

	public:
		~NxIborIndex(){};

		std::shared_ptr<NitroX::IndexLoc> MakeCopy()const;
		
		std::shared_ptr<NitroX::NxShape> GetShape(){return pShape;};

		void RiskRecalibrate(std::shared_ptr<NitroX::NxShape> newShape, const IndexGlob & revaIndexGlob);	//recalibrates the forward spreads onto a new shape
		void RiskChangeShape(std::shared_ptr<NitroX::NxShape> newShape);

		std::shared_ptr<NitroX::NxShape> previousShape; //needed for risk when changing shapes
		void ChangeShape(std::shared_ptr<NxShape> oldShape, std::shared_ptr<NxShape> newShape);

		NxIborIndex();

		NxIborIndex
			(
			std::shared_ptr<NitroX::DiscountLoc> funding, 
			std::shared_ptr<NitroX::NxShape> shape, 
			std::shared_ptr<NitroX::NxIborData> data
			);

		const std::string & Ccy()const;
		const Date & StartDate()const;
		double DiscountFactor(const Date & date)const;
		double DiscountFactor(const Date & toDate, const Date & fromDate)const;

		const std::string & IndexName()const;
		double IndexRate(const Date & fromDate, const Date & toDate, const std::string & basis)const;
		double GetPastFixing(const Date & fixingDate)const;
	};
}

#endif /* __NX_INDEXLOC_NXIBORINDEX_H__ */