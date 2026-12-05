#ifndef __NX_DISCOUNTLOC_NXSHAPE_H__
#define __NX_DISCOUNTLOC_NXSHAPE_H__

#include <string>
#include <memory>
#include <vector>

#include "NX_DiscountLoc_ZcCurve.h"

namespace NitroX
{
	class Date;
	
	class NxShape: public ZcCurve
	{
	public:
		virtual ~NxShape(){};
		virtual std::shared_ptr<NitroX::NxShape> MakeCopy()const=0;

		virtual const std::string & Ccy()const=0;
		virtual const std::string& HolidayCurrencies()const=0;
		virtual const std::string& BizzDayRule()const=0;
		virtual const char RollRule()const=0;

		virtual const std::string & DataName()const=0;
		
		virtual double ZcRate(const Date & date)const=0;
		virtual double ZcRate(const Date & startDate, const Date & endDate)const=0;
		
		virtual void RiskRecalibrate(const std::vector<std::string> & fraTenors, const std::vector<double> & fraQuotes, const std::vector<std::string> & swapTenors, const std::vector<double> & swapQuotes, const std::vector<Date> & customStartDt, const std::vector<Date> & customEndDt, const std::vector<double> & customDtQuotes, char riskInterp){};
		virtual char CalibFloatFreq(long matDays)const=0;
		virtual std::string CalibFloatBasis()const=0;
		virtual char CalibFixFreq(long matDays)const=0;
		virtual	std::string CalibFixBasis(long matDays)const=0;
		virtual std::string CalibIndexName()const=0;
		virtual std::string CalibFullIndexName()const=0;
	};
}

#endif /* __NX_DISCOUNTLOC_NXSHAPE_H__ */