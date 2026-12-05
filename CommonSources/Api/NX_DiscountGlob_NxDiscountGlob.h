#ifndef __NX_DISCOUNTGLOB_NXDISCOUNTGLOB_H__
#define __NX_DISCOUNTGLOB_NXDISCOUNTGLOB_H__

#include <string>
#include <memory>
#include <vector>

#include "NX_DiscountGlob_Abstract.h"

namespace NitroX
{
	class NxDiscountGlob: public DiscountGlob
	{
	private:
		std::vector<std::shared_ptr<NitroX::DiscountLoc>> discLocList;


	public:
		NxDiscountGlob();
		NxDiscountGlob(const NxDiscountGlob &);
		NxDiscountGlob &operator=(const NxDiscountGlob &);

		// madatory implementation of the pure virtual functions declared in PricerInputs abstract class :
		std::string InputType()const;

		// madatory implementation of the pure virtual functions declared in DiscountGlob abstract class :

		void AddDiscountLoc(std::shared_ptr<DiscountLoc>);
		std::shared_ptr<DiscountLoc> GetDiscountLoc(const std::string & ccy)const;
		
		double DiscountFactor(const Date & date, const std::string & ccy)const;
		double DiscountFactor(const Date & toDate, const Date & fromDate, const std::string & ccy)const;
	};
}

#endif /* __NX_DISCOUNTGLOB_NXDISCOUNTGLOB_H__ */