#include "NX_DiscountLoc_NxOisShape.h"
#include "NX_Error.h"
#include "NX_DiscountLoc_BootstrapSweeps.h"
#include "NX_DiscountLoc_PillarRules.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>


namespace NitroX
{

	std::shared_ptr<NitroX::NxShape> NxOisShape::MakeCopy()const
	{
		std::shared_ptr<NitroX::NxOisShape> res;
		res = std::shared_ptr<NitroX::NxOisShape>(new NitroX::NxOisShape);
		*res = *this;
		res->DeactivateCache();
		return res;
	}

	NxOisShape::NxOisShape()
	{
		this->mCcy = "";
		this->mDataName="";
	}

	NxOisShape::NxOisShape(const Date & startDate, const std::shared_ptr<NitroX::NxOisData> nxOisData, char interp)
	{
		std::shared_ptr<NitroX::NxIborData> dummyNxIborData;
		this->mCcy = "";
		this->mDataName="";
		this->mStartDate = startDate;
		if(!this->mStartDate.IsOpen(nxOisData->HolidayCurrencies()))
		{
			this->mStartDate.Modify(nxOisData->HolidayCurrencies(), 'f');
		}

		this->mBaseZc.Init(this->mStartDate, 't', 't', 't');
		this->mInterp = interp;
		if(interp=='m')
		{
			// mDevZc is a deviation curve with small forwards of both signs by
			// construction, so it must never be sign-collared.
			this->mDevZc.InitHaganWest(this->mStartDate, NxMonotoneConvex::NoCollar);
		}
		else
		{
			this->mDevZc.Init(this->mStartDate, 'f', interp, 't');
		}
		this->mDiracs.Init(this->mStartDate);

		this->Calibrate(nxOisData, dummyNxIborData);
	}

	NxOisShape::NxOisShape(const Date & startDate, const std::shared_ptr<NitroX::NxOisData> nxOisData, const std::shared_ptr<NitroX::NxIborData> nxIborData, char interp)
	{
		this->mCcy = "";
		this->mDataName="";
		this->mStartDate = startDate;
		if(!this->mStartDate.IsOpen(nxOisData->HolidayCurrencies()))
		{
			this->mStartDate.Modify(nxOisData->HolidayCurrencies(), 'f');
		}

		this->mBaseZc.Init(this->mStartDate, 't', 't', 't');
		this->mInterp = interp;
		if(interp=='m')
		{
			// mDevZc is a deviation curve with small forwards of both signs by
			// construction, so it must never be sign-collared.
			this->mDevZc.InitHaganWest(this->mStartDate, NxMonotoneConvex::NoCollar);
		}
		else
		{
			this->mDevZc.Init(this->mStartDate, 'f', interp, 't');
		}
		this->mDiracs.Init(this->mStartDate);

		this->Calibrate(nxOisData, nxIborData);
	}

	const std::string & NxOisShape::Ccy()const
	{
		return this->mCcy;
	}

	const std::string& NxOisShape::HolidayCurrencies()const
	{
		return this->pData->HolidayCurrencies();
	}

	const std::string& NxOisShape::BizzDayRule()const
	{
		return this->pData->BizzDayRule();
	}
	
	const char NxOisShape::RollRule()const
	{
		return this->pData->RollRule();
	}

	const std::string & NxOisShape::DataName()const
	{
		return this->mDataName;
	}

	const Date& NxOisShape::LastTenorMat()const
	{
		return this->mLastTenorMat;
	};

	void NxOisShape::GetZcAndDf(const Date & date, double & zcRate, double & df)
	{
		if(this->mCache.Get(date, zcRate, df))
		{
		}
		else
		{
			if(date<this->mStartDate)
			{
				zcRate = 0.0;
				df = 1.0;
			}
			else
			{
				zcRate = 0.0;
				df = 1.0;
				if(date>this->mStartDate)
					{
						double baseDf = this->mBaseZc.DiscountFactor(date);
						double devDf = this->mDevZc.DiscountFactor(date);
						double diracDf = this->mDiracs.DiscountFactor(date);
						df = baseDf * devDf * diracDf;
						double t = ((double)(date - this->mStartDate))/365.25;
						zcRate = -log(df)/t;
					}
				this->mCache.Set(date, zcRate, df);
			}
		}
	}

	double NxOisShape::ZcRate(const Date & date)const
	{
		
		double zcRes, dfRes;
		if(this->mCache.Get(date, zcRes, dfRes))
		{
			return zcRes;
		}

		Date dt = date;
		if(dt<=this->mStartDate)return 0.0;

		double df = this->DiscountFactor(date);
		double t = ((double)(dt - this->mStartDate))/365.25;
		double zcRate = - log(df)/t;
		return zcRate;
	}

	double NxOisShape::ZcRate(const Date & startDate, const Date & endDate)const
	{
		if(startDate==endDate)return 0.0;

		double df = this->DiscountFactor(startDate, endDate);
		double t = ((double)(endDate-startDate))/365.25;
		double zcRate = - log(df)/t;
		return zcRate;
	}

	double NxOisShape::DiscountFactor(const Date & date)const
	{
		
		double zcRes, dfRes;
		if(this->mCache.Get(date, zcRes, dfRes))
		{
			return dfRes;
		}

		if(date<this->mStartDate)return 1.0;

		double baseDf = this->mBaseZc.DiscountFactor(date);
		double devDf = this->mDevZc.DiscountFactor(date);
		double diracDf = this->mDiracs.DiscountFactor(date);
		double res = baseDf * devDf * diracDf;
		return res;
		
	}

	double NxOisShape::DiscountFactor(const Date & toDate, const Date & fromDate)const
	{
		double res = this->DiscountFactor(fromDate)/this->DiscountFactor(toDate);
		return res;
	}

	bool NxOisShape::CalibDevZc(const NxCalibBond & calBond, double accuracy, int maxSteps)
	{
		double epsi = 0.00001;
		double targetPrc = calBond.TargetRate();
		double rate0 = targetPrc;
		Date matDt = calBond.EndDate();

		this->mDevZc.SetZeroRate(matDt, rate0);
		int i;
		double prc0, prc1;
		for (i=0; i<maxSteps; i++)
		{
			prc0 = calBond.CalcFixRate(this);
			if(std::fabs(prc0-targetPrc)< accuracy)
				return true;
			else
			{
				this->mDevZc.SetZeroRate(matDt, rate0+epsi);

				prc1 = calBond.CalcFixRate(this);
				rate0 += (targetPrc-prc0) * epsi /(prc1-prc0);  
				this->mDevZc.SetZeroRate(matDt, rate0);
			}
		}
		// throw if we have not converged within maxSteps iterations
		throw NitroX::Error("Error : NxOisShape could not calibrate.",
			this->mDataName + " pillar " + PillarDateText(matDt) + ", quote " + PillarRateText(targetPrc));
	};

	void NxOisShape::Calibrate(const std::shared_ptr<NitroX::NxOisData> nxOisData, const std::shared_ptr<NitroX::NxIborData> nxIborData)
	{
		Date cacheLastDate;	// for cache activation at the end of the calibration.
		this->pData = nxOisData;
		this->mCcy = nxOisData->Ccy();
		this->mDataName = nxOisData->Ccy() + "-" + nxOisData->Name();
		int nbTenors = nxOisData->Tenors().size();
		
		NxCalibBond tmpCalBond;
		std::vector<NxCalibBond> calibBonds;
		// The same instruments with their kinds, for the pillar rules.
		std::vector<TaggedPillar<NxCalibBond>> tagged;

		int i;
		int nbDays =0;
		std::vector<std::string> tenors = nxOisData->Tenors() ;
		std::string holidayCurrencies = nxOisData->HolidayCurrencies();
		char rollRule = nxOisData->RollRule();
		Date tmpMat;
		long tmpMatDays;
		

		// the overnight goes first

		tmpCalBond.Init(this->mStartDate, "1D", holidayCurrencies, 'f', 'A', nxOisData->FloatBasis());
		tmpCalBond.SetTargetRate(nxOisData->OvernightRate());
		calibBonds.push_back(tmpCalBond);
		tagged.push_back({tmpCalBond, PillarKind::Anchor});
		
		Date valueDate = this->mStartDate;
		valueDate.ValueDate(nxOisData->BizzDayRule());
		
		for(i=0;i<nbTenors;++i)
		{
			tmpMat = Date::GetFwdDate(valueDate, tenors[i], holidayCurrencies);
			tmpMatDays = tmpMat - valueDate;
			tmpCalBond.Init(this->mStartDate,nxOisData->BizzDayRule(), "",  tenors[i], holidayCurrencies, rollRule, nxOisData->FixFreq(tmpMatDays), nxOisData->FixBasis(tmpMatDays));
			tmpCalBond.SetTargetRate(nxOisData->Quotes()[i]);
			calibBonds.push_back(tmpCalBond);
			tagged.push_back({tmpCalBond, PillarKind::Swap});
		}

		int nbFraTenors = nxOisData->FraTenors().size();
		for(i=0;i<nbFraTenors;++i)
		{
			Date fraStart;
			std::string fraMat="";
			fraStart = Date::GetFraInfo(this->mStartDate, nxOisData->FraTenors()[i], fraMat);
			tmpCalBond.Init(fraStart, fraMat, holidayCurrencies, rollRule, 'A', nxOisData->FloatBasis());
			tmpCalBond.SetTargetRate(nxOisData->FraQuotes()[i]);
			calibBonds.push_back(tmpCalBond);
			tagged.push_back({tmpCalBond, PillarKind::FraOrFuture});
		}

		int nbCustom = nxOisData->CustomStartDates().size();
		for(i=0;i<nbCustom;++i)
		{
			tmpMatDays = nxOisData->CustomEndDates()[i] - nxOisData->CustomStartDates()[i];
			tmpCalBond.Init(nxOisData->CustomStartDates()[i],  nxOisData->CustomEndDates()[i], holidayCurrencies, rollRule, nxOisData->FixFreq(tmpMatDays), nxOisData->FixBasis(tmpMatDays));
			tmpCalBond.SetTargetRate(nxOisData->CustomQuotes()[i]);
			calibBonds.push_back(tmpCalBond);
			// Custom-dated periods are how futures enter an OIS curve.
			tagged.push_back({tmpCalBond, PillarKind::FraOrFuture});
		}
		// Rule 4: the futures strip beats every swap maturing inside it; the
		// OIS index applies the same rule to the same dates.
		tagged = DropSwapsInsideFuturesStrip(tagged, [](const NxCalibBond & b){ return b.EndDate(); },
		                                     nxOisData->CustomStartDates(), nxOisData->CustomEndDates());
		// One pillar per end date -- see NX_DiscountLoc_PillarRules.h.
		calibBonds = ResolvePillars(tagged, [](const NxCalibBond & b){ return b.EndDate(); },
		                            "the " + this->mDataName + " OIS shape");
		std::sort(calibBonds.begin(), calibBonds.end());
		
		this->mLastTenorMat = calibBonds[calibBonds.size()-1].EndDate();
		cacheLastDate = this->mLastTenorMat;

		// Set the Dirac (jump) dates and rates:
		this->mDiracs.SetDiracs(this->mStartDate, nxOisData->DiracDates(), nxOisData->DiracRates(), nxOisData->DiracBasis());

		//first calibrate by adjusting devZc
		for(i=0;i<(int)calibBonds.size();++i)
		{
			this->CalibDevZc(calibBonds[i]);
		}
		// A Hagan-West curve moves its earlier pillars as later ones are
		// added; sweep again until every instrument reprices, before the FOMC
		// steps are split out below. A no-op for the local interpolants
		// (NX_DiscountLoc_BootstrapSweeps.h).
		ResweepUntilRepriced((int)calibBonds.size(),
			[&](int k){ return std::fabs(calibBonds[k].CalcFixRate(this) - calibBonds[k].TargetRate()) < kBootstrapAccuracy; },
			[&](int k){ this->CalibDevZc(calibBonds[k]); });
		
		// then fit the steps (FOMC-style step dates).

		std::vector<Date> stepDates = nxOisData->StepDates();
		int nbStep = stepDates.size();
		if(nbStep>0)
		{
			std::sort(stepDates.begin(), stepDates.end());
			if(stepDates[0]>this->mStartDate)
			{
				stepDates.insert(stepDates.begin(), this->mStartDate);
				++nbStep;
			}

			std::vector<double> stepBaseR(nbStep,0.0);
			std::vector<double> stepDevR(nbStep,0.0);
			
			int nbDev = calibBonds.size();
			std::vector<double> tenorT(nbDev, 0.0);
			std::vector<double> tenorBaseR(nbDev, 0.0);
			std::vector<double> tenorDevR(nbDev, 0.0);
			std::vector<double> tenorTotR(nbDev, 0.0);
			for(i=0; i<nbDev; ++i)
				tenorTotR[i] = this->mDevZc.ZcRate(calibBonds[i].EndDate());

			int nbIter;
			for(nbIter=0;nbIter<30;nbIter++)
			{
				for(i=0; i<nbStep; ++i)
				{
					stepBaseR[i] = this->mBaseZc.ZcRate(stepDates[i]);
				}
				for(i=0; i<nbStep; ++i)
				{
					stepDevR[i] = this->mDevZc.ZcRate(stepDates[i]);
				}
				for(i=0;i<nbStep;i++)
					stepBaseR[i]+=stepDevR[i];

				this->mBaseZc.SetZeroRates(this->mStartDate, stepDates, stepBaseR, 't', 't', 't');

				for(i=0; i<nbDev; ++i)
					tenorBaseR[i] = this->mBaseZc.ZcRate(calibBonds[i].EndDate());

				for(i=0;i<nbDev;i++)
					tenorDevR[i]=tenorTotR[i]-tenorBaseR[i];

				for(i=0;i<nbDev;i++)
					this->mDevZc.SetZeroRate(calibBonds[i].EndDate(), tenorDevR[i]);
			}
		}
		// Second sweep: the step stage above re-splits the curve into a
		// step part (base) and the rest (dev), holding each instrument's end-date
		// zero rate but not the curve between pillars, so the instruments drift
		// off their quotes again -- 0.016 bp linear, 0.038 bp Hagan-West on a
		// SOFR-like set. Re-solving dev restores them and leaves the steps alone:
		// the forward between two FOMC dates stays flat to within 0.0005 bp.
		// Without steps this finds nothing to do. Repricing every quote is
		// preferred over leaving step curves off their quotes.
		ResweepUntilRepriced((int)calibBonds.size(),
			[&](int k){ return std::fabs(calibBonds[k].CalcFixRate(this) - calibBonds[k].TargetRate()) < kBootstrapAccuracy; },
			[&](int k){ this->CalibDevZc(calibBonds[k]); });
		
		// curve long end calibration
		if(nxIborData.get()!=NULL)
		{
			std::vector<NxCalibBond> iborCalBonds;
			NitroX::NxZcCurve iborZcCurve;
			if(this->mInterp=='m')
			{
				iborZcCurve.InitHaganWest(this->mStartDate);
			}
			else
			{
				iborZcCurve.Init(this->mStartDate, 'f', this->mInterp, 't');
			}

			// put the fixing first

			std::string fixingTenor = StringTool::intToString(nxIborData->FixingMat()) + "M";
			valueDate = this->mStartDate;
			valueDate.ValueDate(nxIborData->BizzDayRule());
			holidayCurrencies = nxIborData->HolidayCurrencies();
			rollRule = nxIborData->RollRule();


			tmpCalBond.Init(valueDate, fixingTenor, holidayCurrencies, 'f', 'A', nxIborData->FloatBasis());
			tmpCalBond.SetTargetRate(nxIborData->LastFixing());
			iborCalBonds.push_back(tmpCalBond);

			int nbIborSwaps = nxIborData->SwapTenors().size();
			for(i=0;i<nbIborSwaps;++i)
			{
				tmpMat = Date::GetFwdDate(valueDate, nxIborData->SwapTenors()[i], holidayCurrencies);
				tmpMatDays = tmpMat - valueDate;
				tmpCalBond.Init(valueDate, nxIborData->SwapTenors()[i], holidayCurrencies, rollRule, nxIborData->FixFreq(tmpMatDays), nxIborData->FixBasis(tmpMatDays));
				tmpCalBond.SetTargetRate(nxIborData->SwapQuotes()[i]);
				iborCalBonds.push_back(tmpCalBond);
			}
			std::sort(iborCalBonds.begin(), iborCalBonds.end());
			
			int nbOisCalBonds = calibBonds.size();
			int nbIborCalBonds = iborCalBonds.size();
			
			Date iborsEndDate = iborCalBonds[nbIborCalBonds-1].EndDate();
			if(cacheLastDate < iborsEndDate)cacheLastDate = iborsEndDate;

			if(nbOisCalBonds>0 && nbIborCalBonds>0)
			{
				if(calibBonds[nbOisCalBonds-1].EndDate() <  iborCalBonds[nbIborCalBonds-1].EndDate())
				{
					for(i=0;i<nbIborCalBonds;++i)
					{
						iborCalBonds[i].CalibZcCurve(iborZcCurve);
						// The result is unused and CalcFixRate is const: the call
						// has no effect and is kept only to leave the code unchanged.
						iborCalBonds[i].CalcFixRate(&iborZcCurve);
					}
					// As for the OIS pillars above -- re-sweep the
					// long-end IBOR curve until every instrument reprices.
					ResweepUntilRepriced(nbIborCalBonds,
						[&](int k){ return std::fabs(iborCalBonds[k].CalcFixRate(&iborZcCurve) - iborCalBonds[k].TargetRate()) < kBootstrapAccuracy; },
						[&](int k){ iborCalBonds[k].CalibZcCurve(iborZcCurve); });

					int iborBondIndex=0;
					Date lastOisMat = calibBonds[nbOisCalBonds-1].EndDate();
					Date iborBondMat;
					for(iborBondIndex=0;iborBondIndex<nbIborCalBonds;++iborBondIndex)
					{
						iborBondMat = iborCalBonds[iborBondIndex].EndDate();
						if(lastOisMat<=iborBondMat)
						{
							break;
						}
					}
					
					// The spread is measured on the IBOR segment that contains the
					// last OIS maturity, [previous IBOR end, this IBOR end].
					// Reason: when the OIS curve ends inside the very first IBOR
					// instrument (an OIS set shorter than the IBOR fixing tenor),
					// iborBondIndex is 0 and there is no previous IBOR end (reading
					// iborCalBonds[-1] would be out of bounds). The segment then
					// starts where the IBOR instruments do, at their value date.
					const Date spreadSegmentStart = (iborBondIndex > 0)
						? iborCalBonds[iborBondIndex-1].EndDate()
						: valueDate;
					NxCalibBond fwdCalBond ;
					fwdCalBond.Init(spreadSegmentStart, iborCalBonds[iborBondIndex].EndDate(), holidayCurrencies, rollRule, 'A', "BB");
					double ois1yFwd = fwdCalBond.CalcFixRate(this);
					double ibor1yFwd = fwdCalBond.CalcFixRate(&iborZcCurve);
					double longEndFwdSprd = ibor1yFwd-ois1yFwd;


					for(i=iborBondIndex+1; i<nbIborCalBonds; ++i)
					{
						fwdCalBond.Init(iborCalBonds[i-1].EndDate(), iborCalBonds[i].EndDate(), holidayCurrencies, rollRule, 'A', "BB");
						ibor1yFwd = fwdCalBond.CalcFixRate(&iborZcCurve);
						ois1yFwd = ibor1yFwd - longEndFwdSprd;
						fwdCalBond.SetTargetRate(ois1yFwd);
						this->CalibDevZc(fwdCalBond);
					}
				}
			}
		}
		// the shape is calibrated, so the cache can be switched on
		this->mCache.Activate(this->StartDate(), cacheLastDate);
		// fill the cache
		Date tmpDt = this->StartDate();
		while(tmpDt<=cacheLastDate)
		{
			double zcRate, df;
			this->GetZcAndDf(tmpDt, zcRate, df);
			tmpDt.AddDay();
		}
		int truc = 0;

	};

void NxOisShape::RiskRecalibrate(const std::vector<std::string> & fraTenors, const std::vector<double> & fraQuotes, const std::vector<std::string> & swapTenors, const std::vector<double> & swapQuotes, const std::vector<Date> & customStartDt, const std::vector<Date> & customEndDt, const std::vector<double> & customDtQuotes, char riskInterp)
	{

		std::shared_ptr<NitroX::NxOisData> recalibrationData;
		recalibrationData = std::shared_ptr<NitroX::NxOisData>
			(
			new NitroX::NxOisData
				(
				this->pData->GetParamPtr(),
				this->pData->OvernightRate(),
				swapTenors,
				swapQuotes,
				fraTenors,
				fraQuotes,
				customStartDt,
				customEndDt,
				customDtQuotes,
				this->pData->DiracDates(),
				this->pData->DiracRates(),
				this->pData->DiracBasis(),
				this->pData->StepDates(),
				this->pData->PastFixings(),
				false
				)
			);

		std::shared_ptr<NitroX::NxIborData> dummyNxIborData;
		this->mBaseZc.Init(this->mStartDate, 't', 't', 't');
		this->mInterp = riskInterp;
		if(this->mInterp=='m')
		{
			// mDevZc is a deviation curve with small forwards of both signs by
			// construction, so it must never be sign-collared.
			this->mDevZc.InitHaganWest(this->mStartDate, NxMonotoneConvex::NoCollar);
		}
		else
		{
			this->mDevZc.Init(this->mStartDate, 'f', this->mInterp, 't');
		}
		this->mDiracs.Init(this->mStartDate);

		this->mCache.Deactivate();
		this->Calibrate(recalibrationData, dummyNxIborData);
	}

}