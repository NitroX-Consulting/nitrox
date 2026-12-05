#include "NX_IndexLoc_NxInflationIndex.h"
#include "NX_Error.h"
#include "NX_DiscountLoc_PillarRules.h"
#include <algorithm>
#include <vector>
#include <cmath>
#include <memory>
#include <string>

#include "NX_RateTools.h"

namespace NitroX
{
	std::shared_ptr<NitroX::IndexLoc> NxInflationIndex::MakeCopy()const
	{
		std::shared_ptr<NitroX::NxInflationIndex> res;
		res = std::shared_ptr<NitroX::NxInflationIndex>(new NitroX::NxInflationIndex);
		*res = *this;
		return res;
	}
	
	void NxInflationIndex::ChangeShape(std::shared_ptr<NxShape> oldShape, std::shared_ptr<NxShape> newShape)
	{
		// An inflation index has no shape, so there is nothing to do.
	}

	NxInflationIndex::NxInflationIndex(
		std::shared_ptr<NitroX::DiscountLoc> funding, 
		std::shared_ptr<NitroX::NxInflationData> data, 
		const std::vector<double> &seasonCoefs
		)
	{
		this->pFunding = funding;
		this->mStartDate = funding->StartDate();
		this->pData = data;
		// The coefficients are indexed by month, so there must be 12, and
		// pubDt[0] below needs at least one publication.
		// Reason for the shift: seasonality is additive on the CPI and the
		// curve is fitted on the deseasonalised CPI, so a constant added to all
		// twelve only moves that curve the other way -- CPI levels and prices
		// are unchanged -- but with a zero sum the deseasonalised curve is the
		// CPI's trend, not the trend plus an arbitrary offset.
		this->vSeasonCoefs = ZeroSumSeasonality(seasonCoefs);
		if(pData->PubDates().empty())
			throw NitroX::Error("Error : the inflation index " + pData->Name()
							  + " needs at least one published CPI to start its curve from.");

		int nbDt = pData->PubDates().size();
		std::vector<Date> pubDt = pData->PubDates();
		std::vector<double> pubVal(nbDt, 0.0);
		// sort the publications and remove the seasonal coefficients from them
		std::sort(pubDt.begin(), pubDt.end());
		int i,j, mm;
		for(i=0;i<nbDt;i++)
		{
			for(j=0;j<nbDt;j++)
			{
				if(pubDt[i]==pData->PubDates()[j])
				{
				mm = pubDt[i].Month();
				pubVal[i] = pData->PubValues()[j] - this->vSeasonCoefs[mm-1];
				break;
				}
			}
		}
		this->mDeseasonalizedCpiCurve.init(pubDt[0], 'l', 'l', 'l', pubDt, pubVal);
		this->Calibrate();
	}

	std::vector<double> NxInflationIndex::ZeroSumSeasonality(const std::vector<double> & coefs)
	{
		if(coefs.empty())
			return std::vector<double>(12, 0.0);
		if(coefs.size() != 12)
			throw NitroX::Error("Error : seasonality takes 12 monthly coefficients (January first), not "
							  + std::to_string(coefs.size()) + ".");
		double mean = 0.0;
		for(double c : coefs) mean += c;
		mean /= 12.0;
		std::vector<double> out(coefs);
		for(double & c : out) c -= mean;
		return out;
	}

	const std::string & NxInflationIndex::Ccy() const
	{
		return this->pFunding->Ccy();
	}

	const Date & NxInflationIndex::StartDate()const
	{
		return this->pFunding->StartDate();
	}

	const std::string & NxInflationIndex::IndexName()const
	{
		return this->pData->Name();	
	}

	double NxInflationIndex::DiscountFactor(const Date & date)const
	{
		return this->pFunding->DiscountFactor(this->pFunding->StartDate(), date);
	}
	
	double NxInflationIndex::DiscountFactor(const Date & toDate, const Date & fromDate)const
	{
		return this->pFunding->DiscountFactor(toDate, fromDate);	
	}

	double NxInflationIndex::IndexRate(const Date & fromDate, const Date & toDate, const std::string & basis)const
	{
		double cpiStart = this->GetCpi(fromDate, this->pData->Lag(), this->pData->IndexInterp());
		double cpiEnd = this->GetCpi(toDate, this->pData->Lag(), this->pData->IndexInterp());
		// Workaround for the inflation zero-coupon convention: a ZC basis ("z"/"Z")
		// is backed out as 30/360 ("BB").
		std::string returnBasis = basis;
		if(basis == "z" || basis == "Z")returnBasis="BB";
		double rate = RateTool::ImpliedRate(fromDate, toDate, cpiStart/cpiEnd, returnBasis);
		return rate;
	}

	double NxInflationIndex::CpiOfMonth(const Date & firstOfMonth)const
	{
		return this->mDeseasonalizedCpiCurve.getVal(firstOfMonth) + this->vSeasonCoefs[firstOfMonth.Month()-1];
	}

	Date NxInflationIndex::PillarMonth(const Date & maturity, int lag, bool interp)
	{
		Date d = maturity;
		d.AddMonth(-lag);
		d.Set(1, d.Month(), d.Year());
		// In interpolated mode the reference CPI also reads the month after:
		// put the pillar there, so each swap fixes the last level it uses and
		// the bootstrap stays exact swap by swap.
		if(interp)
			d.AddMonth(1);
		return d;
	}

	double NxInflationIndex::GetCpi(const Date & dt, int lag, bool interp)const
	{
		// The reference CPI of date dt in month m, lag L. Not interpolated: the
		// CPI of month m - L. Interpolated, the market convention (US TIPS, ZC
		// inflation swaps):
		//     CPI(m - L) + (d - 1) / N * ( CPI(m - L + 1) - CPI(m - L) )
		// with d the day of dt and N the days in its month.
		// Reason: interpolating between CPI(m - L - 1) and CPI(m - L) would read
		// a month earlier than the market does.
		Date first = dt;
		first.AddMonth(-lag);
		first.Set(1, first.Month(), first.Year());
		const double cpiLag = this->CpiOfMonth(first);
		if(interp == false)
			return cpiLag;
		Date next = first;
		next.AddMonth(1);
		const double cpiNext = this->CpiOfMonth(next);
		return cpiLag + (dt.Day() - 1.0) / dt.NbDaysInMonth() * (cpiNext - cpiLag);
	}

	bool NxInflationIndex::CalibCpi(const NitroX::NxCalibSwap &calSwap, double accuracy, int maxSteps)
	{
		double epsi = 0.1;
		double targetPrc = calSwap.TargetRate();
		const Date cpiDt = PillarMonth(calSwap.MatDate(), this->pData->Lag(), this->pData->IndexInterp());

		double cpi0 = this->mDeseasonalizedCpiCurve.getVal(cpiDt);
		this->mDeseasonalizedCpiCurve.insertData(cpiDt, cpi0);
		
		int i;
		double prc0, prc1;
		for (i=0; i<maxSteps; i++)
		{
			prc0 = calSwap.CalcFixRate(this);
			if(std::fabs(prc0-targetPrc)< accuracy)
				return true;
			else
			{
				this->mDeseasonalizedCpiCurve.insertData(cpiDt, cpi0+epsi);
				prc1 = calSwap.CalcFixRate(this);
				cpi0 += (targetPrc-prc0) * epsi /(prc1-prc0);  
				this->mDeseasonalizedCpiCurve.insertData(cpiDt, cpi0);
			}
		}
		// throw if we have not converged within maxSteps iterations
		throw NitroX::Error("Error : NxInflationIndex could not calibrate.",
			this->pData->Name() + " pillar " + PillarDateText(cpiDt) + ", quote " + PillarRateText(targetPrc));
	}

	void NxInflationIndex::Calibrate()
	{
		std::vector<std::string> swapTenors = this->pData->SwapTenors();
		std::vector<double> swapQuotes = this->pData->SwapQuotes();

		int nbSwaps = swapTenors.size();
		std::vector<NitroX::NxCalibSwap> calSwaps(0);
		
		Date valueDate = this->mStartDate;
		valueDate.ValueDate(this->pData->BizzDayRule());

		std::string holidayCurrencies = this->pData->HolidayCurrencies();
		char rollRule = this->pData->RollRule();
		char freq = this->pData->Periodicity();
		NxCalibSwap tmpCalSwap;
		int i;
		for(i=0;i<nbSwaps;++i)
		{
			Date tmpMat = Date::GetFwdDate(valueDate, swapTenors[i], holidayCurrencies);
			int tmpMatDays = tmpMat - valueDate;
			std::string calSwapFixBasis = this->pData->FixBasis(tmpMatDays);
			std::string calSwapFloatBasis = this->pData->FloatBasis();
			const bool zeroCoupon = (calSwapFixBasis=="Z"||calSwapFixBasis=="z");
			if(zeroCoupon)
			{
				calSwapFixBasis = "BB";
			}
			if(calSwapFloatBasis=="Z"||calSwapFloatBasis=="z")
			{
				calSwapFloatBasis="BB";
			}
			tmpCalSwap.Init(valueDate, swapTenors[i], holidayCurrencies, rollRule, freq, calSwapFixBasis, freq, calSwapFloatBasis);

			double targetRate = swapQuotes[i];
			if(zeroCoupon)
			{
				// Reason: convert the quoted ZC rate to its simple 30/360 equivalent
				// over the calibration swap's own, business-day-adjusted maturity --
				// the date the swap actually pays on, and the one the par rate
				// (NxSwapLegPricer::CalcFixRate) and the PV (NxSwapLeg::CouponFixRate)
				// convert over. Converting over the unadjusted GetFwdDate maturity
				// instead left every tenor maturing on a weekend or holiday ~0.017bp
				// off its own quote after calibration.
				targetRate = RateTool::ConvertRate(valueDate, tmpCalSwap.MatDate(), targetRate, "Z", "BB");
			}
			tmpCalSwap.SetTargetRate(targetRate);
			calSwaps.push_back(tmpCalSwap);
		}

		// CalibCpi places each swap's pillar on the first of the month
		// of (maturity - lag), one month later when interpolated (PillarMonth),
		// so two tenors maturing in the same month share
		// one CPI level -- see NX_DiscountLoc_PillarRules.h. Every quote here
		// is a zero-coupon swap, so only the same-kind refusal can apply.
		{
			std::vector<TaggedPillar<NxCalibSwap>> tagged;
			for(i=0;i<(int)calSwaps.size();++i)
				tagged.push_back({calSwaps[i], PillarKind::Swap});
			const int lag = this->pData->Lag();
			const bool interp = this->pData->IndexInterp();
			calSwaps = ResolvePillars(tagged, [lag, interp](const NxCalibSwap & c){
					return PillarMonth(c.MatDate(), lag, interp);
				}, "the " + this->pData->Ccy() + "-" + this->pData->Name() + " inflation index");
		}

		std::sort(calSwaps.begin(), calSwaps.end());
		
		for(i=0;i<(int)calSwaps.size();++i)
		{
			this->CalibCpi(calSwaps[i]);
		}

	}

	class CpiObservation
	{
	public:
		Date obsDate;
		double obsValue;
		bool operator<(const CpiObservation& that)const
		{
			return this->obsDate<that.obsDate;	
		};
	};

	class MonthData
	{
		int monthNb;
		double value;
	};

	std::vector<double> NxInflationIndex::CalcSeasonalityCoefs(std::vector <Date> &cpiDates, std::vector<double> &cpiValues)
	{
		// Additive seasonal factors from a monthly CPI series, X-11 style:
		//   1. trend T_t: the centred 2x12 moving average;
		//   2. seasonal + irregular SI_t = X_t - T_t;
		//   3. per calendar month, SI smoothed ACROSS YEARS with the 3x3
		//      seasonal filter (1,2,3,2,1)/9 at lags 0, +-12, +-24 (a plain
		//      average when a month has fewer than five values);
		//   4. the twelve factors shifted to sum to zero.
		// Reason: step 3 smooths across years, not across adjacent months
		// (t-2..t+2). Smoothing along time would smear a pure +1 January effect
		// into +0.250, spread over November..March.
		std::vector<double> res(12, 0.0);
		if(cpiDates.size() != cpiValues.size())
			throw NitroX::Error("Error : seasonality estimation needs the same number of CPI dates and values.");
		const int nbObs = static_cast<int>(cpiDates.size());
		// One SI value per calendar month needs 12 + 12 observations.
		if(nbObs < 24)
			return res;

		std::vector<CpiObservation> cpi(nbObs);
		for(int i = 0; i < nbObs; ++i)
		{
			cpi[i].obsDate = cpiDates[i];
			cpi[i].obsValue = cpiValues[i];
		}
		std::sort(cpi.begin(), cpi.end());
		// Reason: the filters work by position, so a missing or repeated
		// month would shift every later month's assignment; refuse it.
		for(int i = 1; i < nbObs; ++i)
		{
			const int prev = cpi[i-1].obsDate.Year() * 12 + cpi[i-1].obsDate.Month();
			const int here = cpi[i].obsDate.Year() * 12 + cpi[i].obsDate.Month();
			if(here != prev + 1)
				throw NitroX::Error("Error : seasonality estimation needs consecutive monthly CPI prints; "
								  "the series jumps from " + std::to_string(cpi[i-1].obsDate.Month()) + "/"
								  + std::to_string(cpi[i-1].obsDate.Year()) + " to "
								  + std::to_string(cpi[i].obsDate.Month()) + "/"
								  + std::to_string(cpi[i].obsDate.Year()) + ".");
		}

		// 1-2. Trend and SI on t = 6 .. nbObs-7, grouped by calendar month.
		std::vector<std::vector<double>> siByMonth(12);
		for(int t = 6; t + 6 < nbObs; ++t)
		{
			double trend = (cpi[t-6].obsValue + cpi[t+6].obsValue) / 24.0;
			for(int k = -5; k <= 5; ++k)
				trend += cpi[t+k].obsValue / 12.0;
			siByMonth[cpi[t].obsDate.Month() - 1].push_back(cpi[t].obsValue - trend);
		}

		// 3. Across years, per month.
		const double w[5] = { 1.0, 2.0, 3.0, 2.0, 1.0 };
		for(int m = 0; m < 12; ++m)
		{
			const std::vector<double> & si = siByMonth[m];
			const int n = static_cast<int>(si.size());
			double sum = 0.0;
			int count = 0;
			if(n >= 5)
			{
				for(int j = 2; j + 2 < n; ++j)
				{
					double s = 0.0;
					for(int k = 0; k < 5; ++k)
						s += w[k] * si[j - 2 + k];
					sum += s / 9.0;
					++count;
				}
			}
			else
			{
				for(double x : si) sum += x;
				count = n;
			}
			res[m] = sum / count;
		}

		// 4. Zero sum.
		double mean = 0.0;
		for(double c : res) mean += c;
		mean /= 12.0;
		for(double & c : res) c -= mean;
		return res;
	}


}