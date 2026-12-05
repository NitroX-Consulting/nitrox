#include "NX_IndexLoc_NxIborIndex.h"
#include "NX_Error.h"
#include "NX_DiscountLoc_PillarRules.h"

#include <cmath>
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "NX_DiscountLoc_NxCalibBond.h"
#include "NX_IndexLoc_NxCalibSwap.h"
#include "NX_Swap_NxSwap.h"


using namespace NitroXimp;

namespace NitroX
{

	std::shared_ptr<NitroX::IndexLoc> NxIborIndex::MakeCopy()const
	{
		std::shared_ptr<NitroX::NxIborIndex> res;
		res = std::shared_ptr<NitroX::NxIborIndex>(new NitroX::NxIborIndex);
		*res = *this;
		res->pShape = this->pShape->MakeCopy();
		res->previousShape = this->pShape;
		return res;
	}

	void NxIborIndex::ChangeShape(std::shared_ptr<NxShape> oldShape, std::shared_ptr<NxShape> newShape)
	{
		if(this->previousShape==oldShape)	//replace the existing shape only when it is positively identified
		{
			this->previousShape = this->pShape;
			this->pShape = newShape;
		}
	}

	NxIborIndex::NxIborIndex()
	{
	}

	NxIborIndex::NxIborIndex
		(
		std::shared_ptr<NitroX::DiscountLoc> funding, 
		std::shared_ptr<NitroX::NxShape> shape, 
		std::shared_ptr<NitroX::NxIborData> data
		)
	{
		if(funding->Ccy()!=data->Ccy())
		{
			std::string errMsg = "Error : " + data->Ccy() + "-" + data->Name() + " cannot be build on " + funding->Ccy() + " foreign funding.";
			throw NitroX::Error(errMsg);
		}

		if(funding->Ccy()!=shape->Ccy())
		{
			std::string errMsg = "Error : " + data->Ccy() + "-" + data->Name() + " cannot be build on " + shape->Ccy() + " foreign shape.";
			throw NitroX::Error(errMsg);
		}

		this->pFunding = funding;
		this->mStartDate = pFunding->StartDate();
		this->pShape = shape;
		this->pData = data;
		this->mFwdSpreads.Init('f', 'l', 'f');
		this->Calibrate();
	}

	const std::string & NxIborIndex::Ccy() const
	{
		return this->pFunding->Ccy();
	}

	const Date & NxIborIndex::StartDate()const
	{
		return this->pFunding->StartDate();
	}

	const std::string & NxIborIndex::IndexName()const
	{
		return this->pData->Name();	
	}

	double NxIborIndex::DiscountFactor(const Date & date)const
	{
		return this->pFunding->DiscountFactor(this->pFunding->StartDate(), date);
	}

	
	double NxIborIndex::DiscountFactor(const Date & toDate, const Date & fromDate)const
	{
		return this->pFunding->DiscountFactor(toDate, fromDate);	
	}

	double NxIborIndex::IndexRate(const Date & fromDate, const Date & toDate, const std::string & basis)const
	{
		if(fromDate==toDate)return 0.0;
		Date posStart = this->StartDate(); // positions are measured from the curve start date
		
		Date startDt = fromDate;
		Date endDt = toDate;
		double pos = (startDt-posStart)/365.25;	// in years of 365.25 days
		
		double res=0.0;
		if(fromDate>=posStart)
		{
			if(fromDate==posStart)
			{
				res = this->pData->LastFixing();
			}
			else
			{
			res = this->pShape->ZcRate(fromDate, toDate);
			res += this->mFwdSpreads.getVal(pos);
			}
		}
		else
		{
			res = this->pData->GetPastFixing(fromDate, toDate);	//this version call the interpolayion on fixings if necessary
		}
		if(this->pData->FloatBasis()!=basis)
		{
			res *= Date::Coverage(startDt, endDt, this->pData->FloatBasis()) / Date::Coverage(startDt, endDt, basis);
		}
		return res;	
	}

	double NxIborIndex::GetPastFixing(const Date & fixingDate)const
	{
		return this->pData->GetPastFixing(fixingDate);
	}

	void NxIborIndex::Calibrate()
	{
		std::vector<std::string> swapTenors = this->pData->SwapTenors();
		std::vector<double> swapQuotes = this->pData->SwapQuotes();

		// tenors and quotes may be added if the data carries basis spreads
		if(this->pData->SpreadIndex().get() != NULL && this->pData->SpreadQuotes().size()>0)
		{
			std::shared_ptr<NitroX::NxIborData> spreadData = this->pData->SpreadIndex();
			//the spread index's own swaps have to be stripped the old single-curve way
			std::vector<NxCalibBond> spreadCalBonds;
			NitroX::NxZcCurve spreadZcCurve;
			spreadZcCurve.Init(this->mStartDate, 'f', 'l', 't');
			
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
			std::sort(spreadCalBonds.begin(), spreadCalBonds.end());

			int nbSpreadCalBonds = spreadCalBonds.size();
			for(i=0;i<nbSpreadCalBonds;++i)
			{
				spreadCalBonds[i].CalibZcCurve(spreadZcCurve);
			}
			// spreadZcCurve now lets us compute the sensitivity of any bond 

			// 1: build a smart vector of sensitivity * spread quote
			NitroXimp::NxSmartVectorImp sprdxsensi;
			sprdxsensi.Init('f', 'l', 'f');

			std::vector<std::string> spreadTenors = this->pData->SpreadTenors();
			std::vector<double> spreadQuotes = this->pData->SpreadQuotes();
			int nbSpreads = spreadTenors.size();
			double pos;
			double sensi;

			Date sprdStartDt = spreadZcCurve.StartDate();;
			Date firstSpreadMat;
			for(i=0;i<nbSpreads;++i)
			{
				tmpMat = Date::GetFwdDate(valueDate, spreadTenors[i], holidayCurrencies);
				tmpMatDays = tmpMat - valueDate;
				tmpCalBond.Init(valueDate, spreadTenors[i], holidayCurrencies, rollRule, spreadData->FixFreq(tmpMatDays), spreadData->FixBasis(tmpMatDays));
				Date endDt = tmpCalBond.EndDate();
				if(i==0)
					firstSpreadMat = endDt;
				else
				{
					if(endDt<firstSpreadMat) firstSpreadMat = endDt;
				}
				pos = ((double)(endDt-sprdStartDt))/365.25;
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
					if(endDt>=firstSpreadMat)
					{
						Date startDt;
						startDt = spreadZcCurve.StartDate();
						pos = ((double)(endDt-startDt))/365.25;
						double spread = sprdxsensi.getVal(pos)/sensi;
						swapTenors.push_back(spreadSwapTenors[i]);
						swapQuotes.push_back(spreadSwapQuotes[i]+spread);
					}
				}
			}
		}

		int nbSwaps = swapTenors.size();
		std::vector<NitroX::NxCalibSwap> calSwaps(0);
		
		Date valueDate = this->mStartDate;
		valueDate.ValueDate(this->pData->BizzDayRule());

		std::string holidayCurrencies = this->pData->HolidayCurrencies();
		char rollRule = this->pData->RollRule();
		char floatFreq = StringTool::fixingMatToFreq(this->pData->FixingMat());
		std::string floatBasis = this->pData->FloatBasis();
		NxCalibSwap tmpCalSwap;

		// insert the fixing for calibration (the anchor pillar)
		std::string fraMat = StringTool::intToString(this->pData->FixingMat())+ "M";
		
		tmpCalSwap.Init(valueDate, fraMat, holidayCurrencies, rollRule, 'A', floatBasis, 'A', floatBasis);
		tmpCalSwap.SetTargetRate(this->pData->LastFixing());
		calSwaps.push_back(tmpCalSwap);
		// The same instruments with their kinds, for the pillar rules.
		std::vector<TaggedPillar<NxCalibSwap>> tagged;
		tagged.push_back({tmpCalSwap, PillarKind::Anchor});
		

		// insert the FRAs for calibration
		std::vector<std::string> fraTenors = this->pData->FraTenors();
		std::vector<double> fraQuotes = this->pData->FraQuotes();
		int nbFras = fraTenors.size();
		
		Date fraStart;
		int i;
		for(i=0;i<nbFras;++i)
		{
			fraStart = Date::GetFraInfo(this->mStartDate, fraTenors[i], fraMat);
			tmpCalSwap.Init(fraStart, fraMat, holidayCurrencies, rollRule, 'A', floatBasis, 'A', floatBasis);
			tmpCalSwap.SetTargetRate(fraQuotes[i]);
			calSwaps.push_back(tmpCalSwap);
			tagged.push_back({tmpCalSwap, PillarKind::FraOrFuture});
		}
		
		// insert the swaps for calibration
		Date tmpMat;
		long tmpMatDays;
		for(i=0;i<nbSwaps;++i)
		{
			tmpMat = Date::GetFwdDate(valueDate, swapTenors[i], holidayCurrencies);
			tmpMatDays = tmpMat - valueDate;
			tmpCalSwap.Init(valueDate, swapTenors[i], holidayCurrencies, rollRule, this->pData->SwapsFixFreq(), this->pData->FixBasis(tmpMatDays), floatFreq, floatBasis);
			tmpCalSwap.SetTargetRate(swapQuotes[i]);
				calSwaps.push_back(tmpCalSwap);
				tagged.push_back({tmpCalSwap, PillarKind::Swap});
		}

		// One forward spread per last-fixing date, the key
		// CalibFwdSpreads places it on -- see NX_DiscountLoc_PillarRules.h.
		calSwaps = ResolvePillars(tagged, [](const NxCalibSwap & c){ return c.LastFixingDate(); },
		                          "the " + this->pData->Ccy() + "-" + this->pData->Name() + " IBOR index");

		// sort on the FRA fixing dates and the swaps' last-fixing dates
		std::sort(calSwaps.begin(), calSwaps.end());
		
		for(i=0;i<(int)calSwaps.size();++i)
		{
			this->CalibFwdSpreads(calSwaps[i]);
		}
	};

	bool NxIborIndex::CalibFwdSpreads(const NxCalibSwap & calSwap, double accuracy, int maxSteps)
	{
		double epsi = 0.00000456;
		double targetPrc = calSwap.TargetRate();
		double rate0 = targetPrc;
		Date fixingDt = calSwap.LastFixingDate();

		double pos = ((double)(fixingDt - this->mStartDate))/365.25;	// from the curve start date, in years of 365.25 days
				
		this->mFwdSpreads.InsertData(pos,0.0);
		int i;
		double prc0, prc1;
		for (i=0; i<maxSteps; i++)
		{
			prc0 = calSwap.CalcFixRate(this);
			if(std::fabs(prc0-targetPrc)< accuracy)
				return true;
			else
			{
				this->mFwdSpreads.InsertData(pos, rate0+epsi);

				prc1 = calSwap.CalcFixRate(this);
				rate0 += (targetPrc-prc0) * epsi /(prc1-prc0);  
				this->mFwdSpreads.InsertData(pos, rate0);
			}
		}
		// throw if we have not converged within maxSteps iterations
		throw NitroX::Error("Error : NxIborIndex could not calibrate.",
			this->pData->Ccy() + "-" + this->pData->Name() + " pillar " + PillarDateText(fixingDt) + ", quote " + PillarRateText(targetPrc));
	};

	void NxIborIndex::RiskChangeShape(std::shared_ptr<NitroX::NxShape> newShape)
	{
		this->pShape = newShape;
	}

	void NxIborIndex::RiskRecalibrate(std::shared_ptr<NitroX::NxShape> newShape, const IndexGlob & revaIndexGlob)	//recalibrates the forward spreads onto a new shape
	{
		this->pShape = newShape;

		std::vector<std::string>  recalFraTenors(0);
		std::vector<double>  recalFraQuotes(0);

		std::vector<std::string>  recalSwapTenors(0);
		std::vector<double>  recalSwapQuotes(0);
		
		//	generate and price the recalibration FRAs.
		
		int i;
		std::string endTenor = StringTool::intToString(this->pData->FixingMat());
		endTenor += "M";
		for(i=1;i<=600;++i)	//this gives monthly FRAs out to 50Y
		{
			std::string fraTenor = StringTool::intToString(i);
			std::string startTenor = fraTenor + "M";
			fraTenor += "x";
			fraTenor += StringTool::intToString(i+this->pData->FixingMat());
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
				this->pData->IndexName(),
				'A',
				this->pData->FloatBasis()
				);
			double tmpQuote = tmpSwap.CalcFixRate(revaIndexGlob,0,this->mStartDate);

			recalFraTenors.push_back(fraTenor);
			recalFraQuotes.push_back(tmpQuote);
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
				recalFraTenors,
				recalFraQuotes,
				recalSwapTenors,
				recalSwapQuotes,
				this->pData->GetPastFixingsPtr(),
				false
				)
			);

		this->pData = recalibrationData;
		this->mFwdSpreads.Init('f', 'l', 'f');
		this->Calibrate();
	};
}