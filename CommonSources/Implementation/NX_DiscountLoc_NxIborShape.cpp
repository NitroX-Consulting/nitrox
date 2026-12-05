#include "NX_DiscountLoc_NxIborShape.h"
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
	std::shared_ptr<NitroX::NxShape> NxIborShape::MakeCopy()const
	{
		std::shared_ptr<NitroX::NxIborShape> res;
		res = std::shared_ptr<NitroX::NxIborShape>(new NitroX::NxIborShape);
		*res = *this;
		return res;
	}

	NxIborShape::NxIborShape()
	{
		this->mCcy = "";
		this->mDataName="";
	}

	NxIborShape::NxIborShape(
		const Date & startDate, 
		const std::shared_ptr<NitroX::NxIborData> nxIborData, 
		const std::vector<std::string> & cashTenors, const std::vector<double> & cashQuotes, 
		const std::vector<Date> & diracDates, const std::vector<double> & diracRates, const std::string & diracBasis, 
		char interp)
	{
		this->mCcy = "";
		this->mDataName="";
		this->mStartDate = startDate;
		this->mInterp = interp;
		if(interp=='m')
		{
			this->mBaseZc.InitHaganWest(startDate);
		}
		else
		{
			this->mBaseZc.Init(startDate, 'f', interp, 't');
		}
		this->mDiracs.Init(startDate);
		this->Calibrate(nxIborData, cashTenors, cashQuotes, diracDates, diracRates, diracBasis);
	}

	const std::string & NxIborShape::Ccy()const
	{
		return this->mCcy;
	}

	const std::string& NxIborShape::HolidayCurrencies()const
	{
		return this->pData->HolidayCurrencies();
	}

	const std::string& NxIborShape::BizzDayRule()const
	{
		return this->pData->BizzDayRule();
	}
	
	const char NxIborShape::RollRule()const
	{
		return this->pData->RollRule();
	}

	const std::string & NxIborShape::DataName()const
	{
		return this->mDataName;
	}

	const Date& NxIborShape::LastTenorMat()const
	{
		return this->mLastTenorMat;
	};

	double NxIborShape::ZcRate(const Date & date)const
	{
		Date dt = date;
		if(dt<=this->mStartDate)return 0.0;

		double df = this->DiscountFactor(date);
		double t = ((double)(dt - this->mStartDate))/365.25;
		double zcRate = - log(df)/t;
		return zcRate;
	}

	double NxIborShape::ZcRate(const Date & startDate, const Date & endDate)const
	{
		if(startDate==endDate)return 0.0;

		double df = this->DiscountFactor(startDate, endDate);
		double t = ((double)(endDate-startDate))/365.25;
		double zcRate = - log(df)/t;
		return zcRate;
	}

	double NxIborShape::DiscountFactor(const Date & date)const
	{
		double baseDf = this->mBaseZc.DiscountFactor(date);
		double diracDf = this->mDiracs.DiscountFactor(date);
		double res = baseDf * diracDf;
		return res;
	}

	double NxIborShape::DiscountFactor(const Date & toDate, const Date & fromDate)const
	{
		double res = this->DiscountFactor(fromDate)/this->DiscountFactor(toDate);
		return res;
	}

	bool NxIborShape::CalibBaseZc(const NxCalibBond & calBond, double accuracy, int maxSteps)
	{
		double epsi = 0.00001;
		double targetPrc = calBond.TargetRate();
		double rate0 = targetPrc;
		Date matDt = calBond.EndDate();

		this->mBaseZc.SetZeroRate(matDt, rate0);
		int i;
		double prc0, prc1;
		for (i=0; i<maxSteps; i++)
		{
			prc0 = calBond.CalcFixRate(this);
			if(std::fabs(prc0-targetPrc)< accuracy)
				return true;
			else
			{
				this->mBaseZc.SetZeroRate(matDt, rate0+epsi);

				prc1 = calBond.CalcFixRate(this);
				rate0 += (targetPrc-prc0) * epsi /(prc1-prc0);  
				this->mBaseZc.SetZeroRate(matDt, rate0);
			}
		}
		// throw if we have not converged within maxSteps iterations
		throw NitroX::Error("Error : NxIborShape could not calibrate.",
			this->mDataName + " pillar " + PillarDateText(matDt) + ", quote " + PillarRateText(targetPrc));
	}

	void NxIborShape::Calibrate(const std::shared_ptr<NitroX::NxIborData> nxIborData, const std::vector<std::string> & cashTenors, const std::vector<double> & cashQuotes, const std::vector<Date> & diracDates, const std::vector<double> & diracRates, const std::string & diracBasis)
	{
		this->pData = nxIborData;
		this->vCashTenors = cashTenors;
		this->vCashQuotes = cashQuotes;
		this->vDiracDates = diracDates;
		this->vDiracRates = diracRates;
		this->mDiracBasis = diracBasis;

		this->mCcy = nxIborData->Ccy();
		this->mDataName = nxIborData->Ccy() + "-" + nxIborData->Name();
		
		std::vector<std::string> swapTenors = nxIborData->SwapTenors();
		std::vector<double> swapQuotes = nxIborData->SwapQuotes();

		// add tenors if basis spreads were supplied

		if(nxIborData->SpreadIndex().get() != NULL && nxIborData->SpreadQuotes().size()>0)
		{
			std::shared_ptr<NitroX::NxIborData> spreadData = nxIborData->SpreadIndex();
			//the spread index's own swaps have to be stripped the old single-curve way
			std::vector<NxCalibBond> spreadCalBonds;
			NitroX::NxZcCurve spreadZcCurve;
			if(this->mInterp=='m')
			{
				spreadZcCurve.InitHaganWest(this->mStartDate);
			}
			else
			{
				spreadZcCurve.Init(this->mStartDate, 'f', this->mInterp, 't');
			}
			
			// put the fixing first
			std::string fixingTenor = StringTool::intToString(spreadData->FixingMat()) + "M";
			Date valueDate = this->mStartDate;
			valueDate.ValueDate(spreadData->BizzDayRule());
			std::string holidayCurrencies = spreadData->HolidayCurrencies();
			char rollRule = spreadData->RollRule();

			NxCalibBond tmpCalBond;
			tmpCalBond.Init(valueDate, fixingTenor, holidayCurrencies, 'f', 'A', spreadData->FloatBasis());
			tmpCalBond.SetTargetRate(spreadData->LastFixing());
			spreadCalBonds.push_back(tmpCalBond);

			std::vector<std::string> spreadSwapTenors = spreadData->SwapTenors();
			std::vector<double> spreadSwapQuotes = spreadData->SwapQuotes();

			int nbSpreadSwaps = spreadSwapTenors.size();
			int i;
			Date tmpMat;
			int tmpMatDays;
			for(i=0;i<nbSpreadSwaps;++i)
			{
				tmpMat = Date::GetFwdDate(valueDate, spreadSwapTenors[i], holidayCurrencies);
				tmpMatDays = tmpMat - valueDate;
				tmpCalBond.Init(valueDate, spreadSwapTenors[i], holidayCurrencies, rollRule, spreadData->FixFreq(tmpMatDays), spreadData->FixBasis(tmpMatDays));
				tmpCalBond.SetTargetRate(spreadSwapQuotes[i]);
				spreadCalBonds.push_back(tmpCalBond);
			}
			// One pillar per end date (NX_DiscountLoc_PillarRules.h). The fixing
			// (element 0) is the anchor.
			{
				std::vector<TaggedPillar<NxCalibBond>> tagged;
				for(i=0;i<(int)spreadCalBonds.size();++i)
					tagged.push_back({spreadCalBonds[i], i==0 ? PillarKind::Anchor : PillarKind::Swap});
				spreadCalBonds = ResolvePillars(tagged, [](const NxCalibBond & b){ return b.EndDate(); },
				                                "the basis-spread curve of " + this->mDataName);
			}
			std::sort(spreadCalBonds.begin(), spreadCalBonds.end());

			int nbSpreadCalBonds = spreadCalBonds.size();
			for(i=0;i<nbSpreadCalBonds;++i)
			{
				spreadCalBonds[i].CalibZcCurve(spreadZcCurve);
			}
			// A Hagan-West curve moves its earlier pillars as later ones
			// are added; sweep again until every instrument reprices. A no-op
			// for the local interpolants (NX_DiscountLoc_BootstrapSweeps.h).
			ResweepUntilRepriced(nbSpreadCalBonds,
				[&](int k){ return std::fabs(spreadCalBonds[k].CalcFixRate(&spreadZcCurve) - spreadCalBonds[k].TargetRate()) < kBootstrapAccuracy; },
				[&](int k){ spreadCalBonds[k].CalibZcCurve(spreadZcCurve); });
			// spreadZcCurve now lets us compute the sensitivity of any bond 

			// 1: build a smart vector of sensitivity * spread quote
			NitroXimp::NxSmartVectorImp sprdxsensi;
			sprdxsensi.Init('f', 'l', 'f');

			std::vector<std::string> spreadTenors = this->pData->SpreadTenors();
			std::vector<double> spreadQuotes = this->pData->SpreadQuotes();
			int nbSpreads = spreadTenors.size();
			double pos;
			double sensi;
			for(i=0;i<nbSpreads;++i)
			{
				tmpMat = Date::GetFwdDate(valueDate, spreadTenors[i], holidayCurrencies);
				tmpMatDays = tmpMat - valueDate;
				tmpCalBond.Init(valueDate, spreadTenors[i], holidayCurrencies, rollRule, spreadData->FixFreq(tmpMatDays), spreadData->FixBasis(tmpMatDays));
				Date endDt = tmpCalBond.EndDate();
				Date startDt;
				startDt = spreadZcCurve.StartDate();
				pos = ((double)(endDt-startDt))/365.25;
				sensi = tmpCalBond.CalcSensi(&spreadZcCurve);
				sprdxsensi.InsertData(pos, sensi*spreadQuotes[i]);
			}

			// 2: add each swap-spread tenor that is missing, interpolating on sensitivity across the gaps in the spread vector
			
			int nbBulletSwaps = this->pData->SwapTenors().size();
			int j;
			bool addSwap = true;
			for(i=0;i<nbSpreadSwaps;++i)
			{
				// a bullet tenor, if one exists, takes priority
				addSwap = true;
				for(j=0;j<nbBulletSwaps;++j)
				{
					if(spreadSwapTenors[i] == this->pData->SwapTenors()[j])
					{
						addSwap = false;
						break;
					}
				}
				if(addSwap)
				{
				tmpMat = Date::GetFwdDate(valueDate, spreadSwapTenors[i], holidayCurrencies);
				tmpMatDays = tmpMat - valueDate;
				tmpCalBond.Init(valueDate, spreadSwapTenors[i], holidayCurrencies, rollRule, spreadData->FixFreq(tmpMatDays), spreadData->FixBasis(tmpMatDays));
				double sensi = tmpCalBond.CalcSensi(&spreadZcCurve);
				Date endDt = tmpCalBond.EndDate();
				Date startDt;
				startDt = spreadZcCurve.StartDate();
				pos = ((double)(endDt-startDt))/365.25;
				double spread = sprdxsensi.getVal(pos)/sensi;
				swapTenors.push_back(spreadSwapTenors[i]);
				swapQuotes.push_back(spreadSwapQuotes[i]+spread);
				}
			}
		}
		int nbSwaps = swapTenors.size();

		// insert the FRAs for calibration
		std::vector<std::string> fraTenors = nxIborData->FraTenors();
		std::vector<double> fraQuotes = nxIborData->FraQuotes();
		int nbFras = fraTenors.size();
					
		//start with the FRAs, so we know how far the cash deposits are used
		NxCalibBond tmpCalBond;
		std::vector<NxCalibBond> calibBonds;
		// The same instruments with their kinds, for the pillar rules
		// applied once the list is complete (NX_DiscountLoc_PillarRules.h).
		std::vector<TaggedPillar<NxCalibBond>> tagged;

		int nbDays =0;
		std::string holidayCurrencies = nxIborData->HolidayCurrencies();
		char rollRule = nxIborData->RollRule();
		std::string floatBasis = nxIborData->FloatBasis();

		std::string fraMat = StringTool::intToString(nxIborData->FixingMat())+ "M";

		Date fraStart;
		int i;
		for(i=0;i<nbFras;++i)
		{
			fraStart = Date::GetFraInfo(this->mStartDate, fraTenors[i], fraMat);
			tmpCalBond.Init(fraStart, fraMat, holidayCurrencies, rollRule, 'A', floatBasis);
			tmpCalBond.SetTargetRate(fraQuotes[i]);
			calibBonds.push_back(tmpCalBond);
			tagged.push_back({tmpCalBond, PillarKind::FraOrFuture});	// FRA codes and futures codes alike
		}
		std::sort(calibBonds.begin(), calibBonds.end());
		Date firstFraStart;
		if(nbFras>0)
		{
			firstFraStart = calibBonds[0].StartDate();
		}
		
		int nbCash = cashTenors.size();
		if(nbCash != (int)cashQuotes.size())
		{
			std::string errMsg = "Error : CashTenors and CashQuotes vectors must have the same size.";
			throw NitroX::Error(errMsg);
		}

		Date valueDate = this->mStartDate;
		valueDate.ValueDate(nxIborData->BizzDayRule());

		bool noOvernight = true;
		bool lastCash = false;
		for(i=0;i<nbCash;++i)
		{
			PillarKind cashKind = PillarKind::Cash;
			if(cashTenors[i] == "1D" || cashTenors[i] == "1d")
			{
				noOvernight = false;
				cashKind = PillarKind::Anchor;	// the overnight the curve starts from
				tmpCalBond.Init(this->mStartDate, cashTenors[i], holidayCurrencies, 'f', 'A', floatBasis);
			}
			else
			{
				tmpCalBond.Init(valueDate, cashTenors[i], holidayCurrencies, rollRule, 'A', floatBasis);
				if(nbFras>0)
				{
					if(firstFraStart <=	tmpCalBond.EndDate())
					{
						lastCash = true;
					}
				};

			}
			tmpCalBond.SetTargetRate(cashQuotes[i]);
			calibBonds.push_back(tmpCalBond);
			tagged.push_back({tmpCalBond, cashKind});
			if(lastCash) break;
		}
		std::sort(calibBonds.begin(), calibBonds.end());

		if(noOvernight)
		{
			if(calibBonds.size()>0)
			{
				tmpCalBond.Init(this->mStartDate, "1D", holidayCurrencies, 'f', 'A', floatBasis);
				tmpCalBond.SetTargetRate(calibBonds[0].TargetRate());
				calibBonds.insert(calibBonds.begin(), tmpCalBond);
				tagged.push_back({tmpCalBond, PillarKind::Anchor});
			}
		}
		
		// then add the swaps
		Date tmpMat;
		int tmpMatDays;
		for(i=0;i<nbSwaps;++i)
		{
			tmpMat = Date::GetFwdDate(valueDate, swapTenors[i], holidayCurrencies);
			tmpMatDays = tmpMat - valueDate;
			tmpCalBond.Init(valueDate, swapTenors[i], holidayCurrencies, rollRule, nxIborData->FixFreq(tmpMatDays), nxIborData->FixBasis(tmpMatDays));
			tmpCalBond.SetTargetRate(swapQuotes[i]);
			calibBonds.push_back(tmpCalBond);
			tagged.push_back({tmpCalBond, PillarKind::Swap});
		}
		// One pillar per end date -- see NX_DiscountLoc_PillarRules.h.
		calibBonds = ResolvePillars(tagged, [](const NxCalibBond & b){ return b.EndDate(); },
		                            "the " + this->mDataName + " IBOR shape");
		std::sort(calibBonds.begin(), calibBonds.end());

		// calibBonds is built only from the cash and swap tenors, so it is
		// empty when both are. size()-1 is unsigned and would wrap to SIZE_MAX
		// and index far outside the vector -- a segfault, not an error, and
		// reachable from a cell formula with two empty ranges.
		if(calibBonds.empty())
		{
			std::string errMsg = "Error : a curve needs at least one cash or swap quote to calibrate.";
			throw NitroX::Error(errMsg);
		}

		this->mLastTenorMat = calibBonds[calibBonds.size()-1].EndDate();

		std::string tmpDiracBasis = diracBasis;
		if(diracBasis=="")tmpDiracBasis = this->pData->FloatBasis();

		// Set the Dirac (jump) dates and rates:
		this->mDiracs.SetDiracs(this->mStartDate, diracDates, diracRates, tmpDiracBasis);

		//first calibrate by adjusting devZc
		for(i=0;i<(int)calibBonds.size();++i)
		{
			this->CalibBaseZc(calibBonds[i]);
		}
		// A Hagan-West curve moves its earlier pillars as later ones are
		// added; sweep again until every instrument reprices. A no-op for the
		// local interpolants (NX_DiscountLoc_BootstrapSweeps.h).
		ResweepUntilRepriced((int)calibBonds.size(),
			[&](int k){ return std::fabs(calibBonds[k].CalcFixRate(this) - calibBonds[k].TargetRate()) < kBootstrapAccuracy; },
			[&](int k){ this->CalibBaseZc(calibBonds[k]); });
	};

	void NxIborShape::RiskRecalibrate(const std::vector<std::string> & fraTenors, const std::vector<double> & fraQuotes, const std::vector<std::string> & swapTenors, const std::vector<double> & swapQuotes, const std::vector<Date> & customStartDt, const std::vector<Date> & customEndDt, const std::vector<double> & customDtQuotes, char riskInterp)
	{

		if(customStartDt.size()>0)
		{
			std::string errMsg="Risk on custom dates is available only for IOS type shapes.";
			throw NitroX::Error(errMsg);
		}

		std::shared_ptr<NitroX::NxIborData> recalibrationData;
		recalibrationData = std::shared_ptr<NitroX::NxIborData>
			(
			new NitroX::NxIborData
				(
				this->pData->GetParamPtr(),
				this->pData->FixingMat(),   
				this->pData->SwapsFixFreq(),
				this->pData->LastFixing(),
				fraTenors,
				fraQuotes,
				swapTenors,
				swapQuotes,
				this->pData->GetPastFixingsPtr(),
				false
				)
			);

		this->pData = recalibrationData;
		this->mInterp = riskInterp;
		if(riskInterp=='m')
		{
			this->mBaseZc.InitHaganWest(this->mStartDate);
		}
		else
		{
			this->mBaseZc.Init(this->mStartDate, 'f', riskInterp, 't');
		}
		this->mDiracs.Init(this->mStartDate);
		this->Calibrate(this->pData, this->vCashTenors, this->vCashQuotes, this->vDiracDates, this->vDiracRates, this->mDiracBasis);
	}
}