#include "NX_DiscountLoc_NxDiscountLoc.h"
#include "NX_Error.h"

#include <cmath>
#include <vector>
#include <algorithm>
#include <memory>
#include <string>

#include "NX_DiscountLoc_NxCalibBond.h"
#include "NX_IndexLoc_Abstract.h"	//for calibraion with cross ccy.
#include "NX_SwapLeg_NxSwapLeg.h"	//for calibraion with cross ccy.


namespace NitroX
{
	std::shared_ptr<NitroX::DiscountLoc> NxDiscountLoc::MakeDuplicate()const
	{
		std::shared_ptr<NitroX::NxDiscountLoc> res;
		res = std::shared_ptr<NitroX::NxDiscountLoc>(new NitroX::NxDiscountLoc);
		*res = *this;
		res->pShape = this->pShape->MakeCopy();
		res->previousShape = this->pShape;
		return res;
	}

	void NxDiscountLoc::ChangeShape(std::shared_ptr<NxShape> oldShape, std::shared_ptr<NxShape> newShape)
	{
		if(this->previousShape==oldShape)	//replace the existing shape only when it is positively identified
		{
			this->previousShape = this->pShape;
			this->pShape = newShape;
		}
		
	}

	void NxDiscountLoc::RiskChangeShape(std::shared_ptr<NxShape> newShape)
	{
		this->pShape = newShape;
	}

	void NxDiscountLoc::RiskRecalibrate(std::shared_ptr<NitroX::NxShape> newShape)
	{
		std::vector<double> zcSpreadPos(0);
		std::vector<double> zcSpreadRates(0);

		this->mFundZcSpread.GetData(zcSpreadPos, zcSpreadRates);

		std::vector<Date> zcSpreadDates(0);
		std::vector<double> newZcSpreadRates(0);
		int i;
		for(i=0;i<(int)zcSpreadPos.size();++i)
		{
			Date zcSpreadDate = this->mStartDate;
			zcSpreadDate.AddDay((int)(zcSpreadPos[i] * 365.25));
			zcSpreadDates.push_back(zcSpreadDate);
			newZcSpreadRates.push_back(this->pShape->ZcRate(zcSpreadDate) + this->mFundZcSpread.ZcRate(zcSpreadDate) - newShape->ZcRate(zcSpreadDate));
		}

		// now swap the shape and the spreads

		this->pShape = newShape;
		this->mStartDate = newShape->StartDate();
		this->mFundZcSpread.Init(newShape->StartDate(), 'f', 'l', 't');
		this->mFundZcSpread.SetZeroRate(newShape->StartDate(), 0.0);
		this->mFundZcSpread.SetZeroRates(this->mStartDate, zcSpreadDates, newZcSpreadRates);
	}


	NxDiscountLoc::NxDiscountLoc()
	{
	}

	NxDiscountLoc::NxDiscountLoc(std::shared_ptr<NitroX::NxShape> shape)
	{
		this->pShape = shape;
		this->mStartDate = this->pShape->StartDate();
		this->mFundZcSpread.Init(shape->StartDate(), 'f', 'l', 't');
		this->mFundFreq = '\0';
		this->mFundBasis = "";
	}

	NxDiscountLoc::NxDiscountLoc(std::shared_ptr<NitroX::NxShape> shape, const std::vector<std::string> & fundTenors, const std::vector<double> & fundQuotes, char fundFreq, const std::string & fundBasis)
	{
		this->pShape = shape;
		this->mStartDate = this->pShape->StartDate();
		this->mFundZcSpread.Init(shape->StartDate(), 'f', 'l', 't');
		this->mFundZcSpread.SetZeroRate(shape->StartDate(), 0.0);

		if(fundTenors.size() != fundQuotes.size())
		{
			std::string errMsg = "Error : FundTenors and FundQuotes vectors must have the same size.";
			throw NitroX::Error(errMsg);
		};
		this->vFundTenors = fundTenors;
		this->vFundQuotes = fundQuotes;
		this->mFundFreq = fundFreq;
		this->mFundBasis = fundBasis;
		
		CalibFundSpreads();
	}

	NxDiscountLoc::NxDiscountLoc(
		std::shared_ptr<NitroX::NxShape> discShape,
		std::shared_ptr<NitroX::NxShape> xCcyIndexShape, const std::vector<std::string> & xCcyTenors, const std::vector<double> & xCcyQuotes, 
		char xCcyFreq, const std::string xCcyBasis,
		std::shared_ptr<NitroX::IndexLoc> fundRefXccyIndex, const std::vector<std::string> & fundRefXccyTenors, const std::vector<double> & fundRefXccyQuotes,
		char fundRefXccyFreq, const std::string & fundRefXccyBasis,
		const std::string & bizzDaysRule, char rollRule, const std::string & rollHolidays
		)
	{
		int nbFundRef = fundRefXccyTenors.size();
		if(nbFundRef != (int)fundRefXccyQuotes.size())
		{
			std::string errMsg = "Error : fundRefXccyTenors and fundRefXccyQuotes don't have the same size.";
			throw NitroX::Error(errMsg);
		}

		int nbXccy = xCcyTenors.size();
		if(nbXccy != (int)xCcyQuotes.size())
		{
			std::string errMsg = "Error : xCcyTenors and xCcyQuotes don't have the same size.";
			throw NitroX::Error(errMsg);
		}

		this->pShape = discShape;
		this->mStartDate = this->pShape->StartDate();
		Date startDate = this->StartDate();
		this->mFundZcSpread.Init(startDate, 'f', 'l', 't');
		this->mFundZcSpread.SetZeroRate(startDate, 0.0);

		// 1 - build a SmartVector of the cross-currency funding margins 
		NxSwapLeg tmpSwapLeg;

		Date xCcyValueDate = startDate;
		xCcyValueDate.ValueDate(bizzDaysRule);
		std::string fundRefCcy = fundRefXccyIndex->Ccy();

		NitroXimp::NxSmartVectorImp fundRefMargins;
		fundRefMargins.Init('f', 'l', 'f');
		int i;
		for(i=0;i<nbFundRef; ++i)
		{
			tmpSwapLeg.Init(xCcyValueDate, fundRefXccyTenors[i], rollHolidays, rollRule, fundRefXccyFreq, fundRefXccyBasis, fundRefCcy);
			Date mat = tmpSwapLeg.EndDate();
			double pos = ((double)(mat-startDate))/365.25;
			fundRefMargins.InsertData(pos, fundRefXccyQuotes[i]);
		}

		// for each cross-currency tenor, calibrate the zero-coupon spread applied to the shape

		NxCalibBond tmpCalBond;
		std::vector<NxCalibBond> calibBonds;

		for(i=0;i<nbXccy;++i)
		{
			tmpCalBond.Init(xCcyValueDate, xCcyTenors[i], rollHolidays, rollRule, xCcyFreq, xCcyBasis);
			
			double noSpreadCoupon = tmpCalBond.CalcFixRate(xCcyIndexShape.get());
			tmpCalBond.SetTargetRate(noSpreadCoupon + xCcyQuotes[i]);

			// the target PV comes from a swap leg in the funding currency
			tmpSwapLeg.Init(xCcyValueDate, xCcyTenors[i], rollHolidays, rollRule, xCcyFreq, xCcyBasis, fundRefCcy);
			Date mat = tmpSwapLeg.EndDate();
			double pos = ((double)(mat-startDate))/365.25;
			double fundRefMargin = fundRefMargins.getVal(pos);
			tmpSwapLeg.Init(xCcyValueDate, xCcyTenors[i], rollHolidays, rollRule, xCcyFreq, xCcyBasis, fundRefCcy, fundRefMargin, fundRefXccyIndex->IndexName(), true);
			double fundRefLegPv = tmpSwapLeg.CalcPv(fundRefXccyIndex.get(), fundRefXccyIndex.get(), startDate);
			tmpCalBond.SetTargetPv(fundRefLegPv);
			calibBonds.push_back(tmpCalBond);
		}
		std::sort(calibBonds.begin(), calibBonds.end());

		for(i=0;i<nbXccy;++i)
		{
			this->CalibSpreadZc(calibBonds[i], calibBonds[i].TargetPv());
		}

	}

	const std::string & NxDiscountLoc::Ccy() const
	{
		return this->pShape->Ccy();
	}

	const Date& NxDiscountLoc::StartDate()const
	{
		return this->pShape->StartDate();
	}

	double NxDiscountLoc::DiscountFactor(const Date & date)const
	{
		if(date <= this->pShape->StartDate()) return 1.0;
		
		Date startDt = this->pShape->StartDate();
		Date endDt = date;
		double t = ((double)(endDt-startDt))/365.25;

		double r = pShape->ZcRate(date) + this->mFundZcSpread.ZcRate(date);
		return exp(-r*t);	
	};

	double NxDiscountLoc::DiscountFactor(const NitroX::Date &toDate, const NitroX::Date &fromDate) const
	{
		if(toDate==fromDate)return 1.0;

		double startDf = this->DiscountFactor(toDate);
		double endDf = this->DiscountFactor(fromDate);

		return endDf/startDf;
	}

	bool NxDiscountLoc::CalibSpreadZc(const NxCalibBond & calBond, double targetPv, double accuracy, int maxSteps)
	{
		double epsi = 0.00001;
		double targetPrc = calBond.TargetRate();
		double rate0 = targetPrc;
		Date matDt = calBond.EndDate();

		this->mFundZcSpread.SetZeroRate(matDt, rate0);
		int i;
		double prc0, prc1;
		for (i=0; i<maxSteps; i++)
		{
			prc0 = calBond.CalcFixRate(this, targetPv);
			if(std::fabs(prc0-targetPrc)< accuracy)
				return true;
			else
			{
				this->mFundZcSpread.SetZeroRate(matDt, rate0+epsi);

				prc1 = calBond.CalcFixRate(this, targetPv);
				rate0 += (targetPrc-prc0) * epsi /(prc1-prc0);  
				this->mFundZcSpread.SetZeroRate(matDt, rate0);
			}
		}
		// throw if we have not converged within maxSteps iterations
		throw NitroX::Error("Error : NxDiscountLoc could not calibrate on funding data.");
	};


	bool NxDiscountLoc::CalibFundSpreads()
	{
		NxCalibBond tmpCalBond;
		std::vector<NxCalibBond> calibBonds;

		int nbTenors = this->vFundTenors.size();

		int i;
		int nbDays =0;
		std::string holidayCurrencies = this->pShape->HolidayCurrencies();
		char rollRule = this->pShape->RollRule();
		double noSpreadCoupon=0.0;

		Date valueDate = this->StartDate();
		valueDate.ValueDate(this->pShape->BizzDayRule());
		for(i=0;i<nbTenors;++i)
		{
			if(this->vFundTenors[i] == "1D" || this->vFundTenors[i] == "1d")	// the overnight tenor starts today, not at spot:
				tmpCalBond.Init(this->StartDate(), this->vFundTenors[i], holidayCurrencies, 'f', this->mFundFreq, this->mFundBasis);
			else
				tmpCalBond.Init(valueDate, this->vFundTenors[i], holidayCurrencies, rollRule, this->mFundFreq, this->mFundBasis);
			
			noSpreadCoupon = tmpCalBond.CalcFixRate(this->pShape.get());
			tmpCalBond.SetTargetRate(noSpreadCoupon + this->vFundQuotes[i]);
			calibBonds.push_back(tmpCalBond);
		}
		std::sort(calibBonds.begin(), calibBonds.end());
		
		for(i=0;i<(int)calibBonds.size();++i)
		{
			this->CalibSpreadZc(calibBonds[i]);
		}

		return true;
	};
}