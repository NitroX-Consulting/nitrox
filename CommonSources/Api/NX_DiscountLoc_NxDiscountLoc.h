#ifndef __NX_DISCOUNTLOC_NXDISCOUNTLOC_H__
#define __NX_DISCOUNTLOC_NXDISCOUNTLOC_H__

#include <string>
#include <vector>
#include <memory>

#include "NX_Date.h"
#include "NX_DiscountLoc_NxShape.h"

#include "NX_DiscountLoc_Abstract.h"
#include "NX_IndexLoc_Abstract.h"
#include "NX_DiscountLoc_NxCalibBond.h"
#include "NX_DiscountLoc_NxZcCurve.h"

namespace NitroX
{
	class NxDiscountLoc: public DiscountLoc
	{
	private:
		std::shared_ptr<NitroX::NxShape> pShape;

		NitroX::NxZcCurve mFundZcSpread;

		std::vector<std::string> vFundTenors;
		std::vector<double> vFundQuotes;
		char mFundFreq;
		std::string mFundBasis;

		bool CalibSpreadZc(const NxCalibBond & calBond, double targetPv = 0.0, double accuracy=0.000000001, int maxSteps=30);
		bool CalibFundSpreads();

	public:
		NxDiscountLoc();
		NxDiscountLoc(std::shared_ptr<NitroX::NxShape> shape);
		NxDiscountLoc(
			std::shared_ptr<NitroX::NxShape> shape, const std::vector<std::string> & fundTenors, const std::vector<double> & fundQuotes, 
			char fundFreq, const std::string & fundBasis
			);


		std::shared_ptr<NitroX::NxShape> GetShape(){return pShape;};

		std::shared_ptr<NitroX::NxShape> previousShape; //needed for risk when changing shapes
		std::shared_ptr<NitroX::DiscountLoc> MakeDuplicate()const;
		void ChangeShape(std::shared_ptr<NxShape> oldShape, std::shared_ptr<NxShape> newShape);

		// discount loc constructor based on xCcy basis swaps and a funding in another currency
		NxDiscountLoc(
			std::shared_ptr<NitroX::NxShape> discShape,
			std::shared_ptr<NitroX::NxShape> xCcyIndexShape, const std::vector<std::string> & xCcyTenors, const std::vector<double> & xCcyQuotes, 
			char xCcyFreq, const std::string xCcyBasis,
			std::shared_ptr<NitroX::IndexLoc> fundRefXccyIndex, const std::vector<std::string> & fundRefXccyTenors, const std::vector<double> & fundRefXccyQuotes,
			char fundRefXccyFreq, const std::string & fundRefXccyBasis,
			const std::string & bizzDaysRule, char rollRule, const std::string & rollHolidays
			);

		// madatory implementation of the pure virtual functions declared in DiscountLoc abstract class :

		const std::string & Ccy()const;							// currency of this discount curve
		const Date& StartDate()const;
		double DiscountFactor(const Date & date)const;
		double DiscountFactor(const Date & toDate, const Date & fromDate)const;

		// for risk manipulation
		void RiskRecalibrate(std::shared_ptr<NitroX::NxShape> newShape);
		void RiskChangeShape(std::shared_ptr<NxShape> newShape);

		// for a more flexible calibration
		void SetFundZcSpread(const NitroX::Date & matDt,  const double & rate)
		{
			this->mFundZcSpread.SetZeroRate(matDt, rate);
		};

	};
}

#endif /* __NX_DISCOUNTLOC_NXDISCOUNTLOC_H__ */