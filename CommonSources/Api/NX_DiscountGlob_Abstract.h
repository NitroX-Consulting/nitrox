#ifndef __NX_DISCOUNTGLOB_ABSTRACT_H__
#define __NX_DISCOUNTGLOB_ABSTRACT_H__

#include <string>
#include <memory>

#include "NX_PricerInputs_Abstract.h"
#include "NX_Date.h"
#include "NX_DiscountLoc_Abstract.h"

namespace NitroX
{

	class DiscountGlob: public PricerInputs
	{
	public:
		virtual ~DiscountGlob(){};
		
		virtual std::shared_ptr<DiscountLoc> GetDiscountLoc(const std::string & ccy)const=0;
		
		virtual double DiscountFactor(const Date & date, const std::string & ccy)const=0;
		virtual double DiscountFactor(const Date & toDate, const Date & fromDate, const std::string & ccy)const=0;
	};
}

#endif /* __NX_DISCOUNTGLOB_ABSTRACT_H__ */