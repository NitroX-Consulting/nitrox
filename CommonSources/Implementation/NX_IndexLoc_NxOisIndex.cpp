#include "NX_IndexLoc_NxOisIndex.h"
#include "NX_Error.h"
#include "NX_DiscountLoc_PillarRules.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "NX_Swap_NxSwap.h"

using namespace NitroXimp;

namespace NitroX
{
	std::shared_ptr<NitroX::IndexLoc> NxOisIndex::MakeCopy()const
	{
		std::shared_ptr<NitroX::NxOisIndex> res;
		res = std::shared_ptr<NitroX::NxOisIndex>(new NitroX::NxOisIndex);
		*res = *this;
		res->pShape = this->pShape->MakeCopy();
		res->previousShape = this->pShape;
		return res;
	}

	void NxOisIndex::ChangeShape(std::shared_ptr<NxShape> oldShape, std::shared_ptr<NxShape> newShape)
	{
		if(this->previousShape==oldShape)	//replace the existing shape only when it is positively identified
		{
			this->previousShape = this->pShape;
			this->pShape = newShape;
		}
	}

	NxOisIndex::NxOisIndex()
	{
	}
	
	NxOisIndex::NxOisIndex
		(
		std::shared_ptr<NitroX::DiscountLoc> funding, 
		std::shared_ptr<NitroX::NxShape> shape, 
		std::shared_ptr<NitroX::NxOisData> data
		)
	{
		if(funding->Ccy()!=data->Ccy())
		{
			throw NitroX::Error(("Error : " + data->Ccy() + "-" + data->Name() + " cannot be build on " + funding->Ccy() + " foreign funding."));
		}

		if(funding->Ccy()!=shape->Ccy())
		{
			throw NitroX::Error(("Error : " + data->Ccy() + "-" + data->Name() + " cannot be build on " + shape->Ccy() + " foreign shape."));
		}

		this->pFunding = funding;
		this->mStartDate = pFunding->StartDate();
		this->pShape = shape;
		this->pData = data;
		this->mZcSpreads.Init('f', 'l', 't');
		this->mZcSpreads.InsertData(0.0, 0.0);
		this->Calibrate();

	}

	const std::string & NxOisIndex::Ccy() const
	{
		return this->pFunding->Ccy();
	}

	const Date & NxOisIndex::StartDate()const
	{
		return this->pFunding->StartDate();
	}

	const std::string & NxOisIndex::IndexName()const
	{
		return this->pData->Name();	
	}
	
	double NxOisIndex::DiscountFactor(const Date & date)const
	{
		return this->pFunding->DiscountFactor(this->pFunding->StartDate(), date);
	}

	double NxOisIndex::DiscountFactor(const Date & toDate, const Date & fromDate)const
	{
		return this->pFunding->DiscountFactor(toDate, fromDate);	
	}

	double NxOisIndex::IndexRate(const Date & fromDate, const Date & toDate, const std::string & basis)const
	{
		if(fromDate==toDate)return 0.0;
		Date posStart = this->StartDate();
		Date startDt = fromDate;
		Date endDt = toDate;
		
		if(fromDate<this->StartDate())	//a seasoned OIS: accrual has to be taken into account
		{
			startDt = this->StartDate();
		}

		double fromPosShapeZc = this->pShape->ZcRate(posStart, startDt);
		double toPosShapeZc = this->pShape->ZcRate(posStart, endDt);

		double fromPosSprdPoint = (startDt-posStart)/365.25;
		double toPosSprdPoint = (endDt-posStart)/365.25;

		double fromPosTotZc = fromPosShapeZc + this->mZcSpreads.getVal(fromPosSprdPoint);
		double toPosTotZc = toPosShapeZc + this->mZcSpreads.getVal(toPosSprdPoint);

		// The continuously compounded zero-rate difference over the period
		// (Act/365.25), from the shape plus the calibrated ZC spread.
		const double contRate = ((toPosTotZc * toPosSprdPoint)-(fromPosTotZc * fromPosSprdPoint))/(toPosSprdPoint-fromPosSprdPoint);
		// Reason: an OIS float period accrues a simple rate in the float basis,
		// (compounded factor - 1) / coverage, and that is what every caller
		// uses this value as. Returning contRate itself would mix the
		// conventions with an error that depends on the period length (about
		// +4 bp on a day, +3 bp on a futures quarter, ~0 on a year); the ZC
		// spread would absorb it, and beside quarterly futures and annual swap
		// periods it piles up in the first gap after the futures strip (a
		// one-day spike of over 10 bp).
		double res = (std::exp(contRate * (toPosSprdPoint - fromPosSprdPoint)) - 1.0)
			/ Date::Coverage(startDt, endDt, this->pData->FloatBasis());
		
		if(fromDate<this->StartDate())	//a seasoned OIS: past accrual has to be taken into account
		{
			double pastAccr = this->pData->PastFixings().GetAccrued(fromDate, this->StartDate());
			double fwdAccr = 1 + res * Date::Coverage(this->StartDate(), toDate, this->pData->FloatBasis());
			res = ((pastAccr * fwdAccr) - 1)/Date::Coverage(fromDate, toDate, this->pData->FloatBasis());
		}

		if(this->pData->FloatBasis()!=basis)
		{
			res *= Date::Coverage(fromDate, toDate, this->pData->FloatBasis()) / Date::Coverage(fromDate, toDate, basis);
		}
		return res;	

	}

	void NxOisIndex::Calibrate()
	{
		std::vector<std::string> swapTenors = this->pData->Tenors();
		std::vector<double> swapQuotes = this->pData->Quotes();
		
		int nbSwaps = swapTenors.size();
		std::vector<NitroX::NxCalibSwap> calSwaps(0);
		
		Date valueDate = this->mStartDate;
		valueDate.ValueDate(this->pData->BizzDayRule());

		std::string holidayCurrencies = this->pData->HolidayCurrencies();
		char rollRule = this->pData->RollRule();
		char floatFreq = this->pData->ShortFloatFreq();
		std::string floatBasis = this->pData->FloatBasis();
		NxCalibSwap tmpCalSwap;

		// insert the overnight rate for calibration
		std::string fraMat = "1D";
		tmpCalSwap.Init(this->mStartDate, fraMat, holidayCurrencies, 'f', 'A', floatBasis, 'A', floatBasis);
		tmpCalSwap.SetTargetRate(this->pData->OvernightRate());
		calSwaps.push_back(tmpCalSwap);
		// The same instruments with their kinds, for the pillar rules.
		std::vector<TaggedPillar<NxCalibSwap>> tagged;
		tagged.push_back({tmpCalSwap, PillarKind::Anchor});

		// insert the swaps for calibration
		Date tmpMat;
		long tmpMatDays;
		int i;
		for(i=0;i<nbSwaps;++i)
		{
			tmpMat = Date::GetFwdDate(valueDate, swapTenors[i], holidayCurrencies);
			tmpMatDays = tmpMat - valueDate;
			tmpCalSwap.Init(this->mStartDate,this->pData->BizzDayRule(), "", swapTenors[i], holidayCurrencies, rollRule, this->pData->FixFreq(tmpMatDays), this->pData->FixBasis(tmpMatDays), this->pData->FloatFreq(tmpMatDays), floatBasis);
			tmpCalSwap.SetTargetRate(swapQuotes[i]);
			calSwaps.push_back(tmpCalSwap);
			tagged.push_back({tmpCalSwap, PillarKind::Swap});
		}
		
		int nbFraTenors = pData->FraTenors().size();
		for(i=0;i<nbFraTenors;++i)
		{
			Date fraStart;
			std::string fraMat="";
			fraStart = Date::GetFraInfo(this->mStartDate, pData->FraTenors()[i], fraMat);
			tmpCalSwap.Init(fraStart, fraMat,holidayCurrencies, rollRule, 'A', floatBasis, 'A', floatBasis);
			tmpCalSwap.SetTargetRate(pData->FraQuotes()[i]);
			calSwaps.push_back(tmpCalSwap);
			tagged.push_back({tmpCalSwap, PillarKind::FraOrFuture});
		}

		int nbCustom = this->pData->CustomStartDates().size();
		for(i=0;i<nbCustom;++i)
		{
			tmpMatDays = this->pData->CustomEndDates()[i] - this->pData->CustomStartDates()[i];
			tmpCalSwap.Init(this->pData->CustomStartDates()[i],this->pData->CustomEndDates()[i], holidayCurrencies, rollRule, this->pData->FixFreq(tmpMatDays), this->pData->FixBasis(tmpMatDays), this->pData->FloatFreq(tmpMatDays), floatBasis);
			tmpCalSwap.SetTargetRate(this->pData->CustomQuotes()[i]);
			calSwaps.push_back(tmpCalSwap);
			// Custom-dated periods are how futures enter an OIS curve.
			tagged.push_back({tmpCalSwap, PillarKind::FraOrFuture});
		}

		// Rule 4: the futures strip beats every swap maturing inside it, as in
		// the OIS shape, so both calibrate to the same instruments.
		tagged = DropSwapsInsideFuturesStrip(tagged, [](const NxCalibSwap & c){ return c.MatDate(); },
		                                     this->pData->CustomStartDates(), this->pData->CustomEndDates());
		// One ZC spread per maturity, the key CalibZcSpreads places it
		// on -- see NX_DiscountLoc_PillarRules.h.
		calSwaps = ResolvePillars(tagged, [](const NxCalibSwap & c){ return c.MatDate(); },
		                          "the " + this->pData->Ccy() + "-" + this->pData->Name() + " OIS index");

		// sort on the swap maturities: this is OIS with a zero-coupon spread, not IBOR with forward spreads
		std::sort(calSwaps.begin(), calSwaps.end(), NxCalibSwap::EarlierMat);

		for(i=0;i<(int)calSwaps.size();++i)
		{
			this->CalibZcSpreads(calSwaps[i]);
		}
	};
		
	bool NxOisIndex::CalibZcSpreads(const NxCalibSwap & calSwap, double accuracy, int maxSteps)
	{
		double epsi = 0.000005123;  // weird value to avoid crash when OIS = -0.01%
		double targetPrc = calSwap.TargetRate();
		double rate0 = targetPrc;
		Date matDt = calSwap.MatDate();

		double pos = ((double)(matDt - this->mStartDate))/365.25;
		this->mZcSpreads.InsertData(pos,0.0);
		int i;
		double prc0, prc1;
		for (i=0; i<maxSteps; i++)
		{
			prc0 = calSwap.CalcFixRate(this);
			if(std::fabs(prc0-targetPrc)< accuracy)
				return true;
			else
			{
				this->mZcSpreads.InsertData(pos, rate0+epsi);

				prc1 = calSwap.CalcFixRate(this);
				rate0 += (targetPrc-prc0) * epsi /(prc1-prc0);  
				this->mZcSpreads.InsertData(pos, rate0);
			}
		}
		// throw if we have not converged within maxSteps iterations
		throw NitroX::Error("Error : NxOisIndex could not calibrate.",
			this->pData->Ccy() + "-" + this->pData->Name() + " pillar " + PillarDateText(matDt) + ", quote " + PillarRateText(targetPrc));
	};

	void NxOisIndex::RiskChangeShape(std::shared_ptr<NitroX::NxShape> newShape)
	{
		this->pShape = newShape;
	}

	void NxOisIndex::RiskRecalibrate(std::shared_ptr<NitroX::NxShape> newShape, const IndexGlob & revaIndexGlob)	//recalibrates the forward spreads onto a new shape
	{
		this->pShape = newShape;

		std::vector<std::string>  recalFraTenors(0);
		std::vector<double>  recalFraQuotes(0);

		std::vector<std::string>  recalSwapTenors(0);
		std::vector<double>  recalSwapQuotes(0);
		
		int i;
		
		// recalibrate on the swaps, not the FRAs

		std::string startTenor = "";
		for(i=1;i<=600;++i)	//this gives monthly FRAs out to 50Y
		{
			std::string endTenor = StringTool::intToString(i);
			endTenor += "M";
			NxSwap tmpSwap(
				this->Ccy(),
				this->mStartDate,
				this->pData->BizzDayRule(), 
				startTenor,
				endTenor, 
				this->pData->HolidayCurrencies(), 
				this->pData->RollRule(), 
				0.0,
				'A',
				this->pData->FloatBasis(),
				this->pData->Name(),
				'A',
				this->pData->FloatBasis()
				);
			double tmpQuote = tmpSwap.CalcFixRate(revaIndexGlob,0,this->mStartDate);

			recalSwapTenors.push_back(endTenor);
			recalSwapQuotes.push_back(tmpQuote);
		}

		std::vector<Date> customStartDates(0);
		std::vector<Date> customEndDates(0);
		std::vector<double> customQuotes(0);

		std::shared_ptr<NitroX::NxOisData> recalibrationData;
		recalibrationData = std::shared_ptr<NitroX::NxOisData>
			(
			new NitroX::NxOisData
				(
				this->pData->GetParamPtr(),
				this->pData->OvernightRate(),
				recalSwapTenors,
				recalSwapQuotes,
				recalFraTenors,
				recalFraQuotes,
				customStartDates,
				customEndDates,
				customQuotes,
				this->pData->DiracDates(),
				this->pData->DiracRates(),
				this->pData->DiracBasis(),
				this->pData->StepDates(),
				this->pData->PastFixings(),
				false
				)
			);

		this->pData = recalibrationData;
		this->mZcSpreads.Init('f', 'l', 't');
		this->mZcSpreads.InsertData(0.0, 0.0);
		this->Calibrate();
	};
}