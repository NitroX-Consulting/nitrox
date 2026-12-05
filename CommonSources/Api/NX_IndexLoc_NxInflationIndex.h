#ifndef __NX_INDEXLOC_NXINFLATIONINDEX_H__
#define __NX_INDEXLOC_NXINFLATIONINDEX_H__

#include <string>
#include "NX_Error.h"
#include <vector>
#include <memory>

#include "SmartVector.h"
#include "NX_Datas_NxInflationData.h"
#include "NX_IndexLoc_Abstract.h"
#include "NX_IndexLoc_NxCalibSwap.h"

namespace NitroX
{
	class Date;
	
	class NxInflationIndex: public IndexLoc
	{
	private:
		std::shared_ptr<NitroX::NxInflationData> pData;
		std::vector<double> vSeasonCoefs;
		DateSmartVector mDeseasonalizedCpiCurve;

		double GetCpi(const Date &dt, int lag, bool interp)const;
		/// CPI of a month (its first day): deseasonalised level + coefficient.
		double CpiOfMonth(const Date & firstOfMonth)const;
		bool CalibCpi(const NxCalibSwap & calSwap, double accuracy=0.000000001, int maxSteps=30);
		void Calibrate();

	public:
		~NxInflationIndex(){};
		
		std::shared_ptr<NitroX::IndexLoc> MakeCopy()const;
		void ChangeShape(std::shared_ptr<NxShape> oldShape, std::shared_ptr<NxShape> newShape);

		NxInflationIndex(){};
		NxInflationIndex(
			std::shared_ptr<NitroX::DiscountLoc> funding, 
			std::shared_ptr<NitroX::NxInflationData> data, 
			const std::vector<double> &seasonCoefs
			);

		static std::vector<double> CalcSeasonalityCoefs(std::vector<Date> &cpiDates, std::vector<double> &cpiValues);

		/// The first day of the month a swap maturing on `maturity` fixes: the
		/// month (maturity - lag), or the month after when interpolated, the
		/// last month its reference CPI reads.
		static Date PillarMonth(const Date & maturity, int lag, bool interp);

		/// The reference CPI of a date (lag and interpolation from the data):
		/// CPI(m - L), or interpolated CPI(m - L) + (d - 1)/N (CPI(m - L + 1) - CPI(m - L)).
		double ReferenceCpi(const Date & dt)const { return GetCpi(dt, pData->Lag(), pData->IndexInterp()); }

		/// The 12 additive monthly coefficients in use, January first, shifted
		/// to sum to zero (see the constructor). Empty input gives 12 zeros.
		const std::vector<double> & SeasonCoefs()const { return vSeasonCoefs; }

		/// Twelve additive monthly coefficients shifted by their mean so they
		/// sum to zero; an empty vector means no seasonality (12 zeros).
		/// Throws std::string on any other length.
		static std::vector<double> ZeroSumSeasonality(const std::vector<double> & coefs);

		const std::string & Ccy()const;
		const Date & StartDate()const;
		double DiscountFactor(const Date & date)const;
		double DiscountFactor(const Date & toDate, const Date & fromDate)const;

		const std::string & IndexName()const;
		double IndexRate(const Date & fromDate, const Date & toDate, const std::string & basis)const;

		std::shared_ptr<NitroX::NxShape> GetShape(){throw NitroX::Error("Error : GetShape() does not make sense in NxInflationIndex") ;};
	};
}

#endif /* __NX_INDEXLOC_NXINFLATIONINDEX_H__ */