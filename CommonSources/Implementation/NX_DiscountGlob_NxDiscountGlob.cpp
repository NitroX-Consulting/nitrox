#include "NX_DiscountGlob_NxDiscountGlob.h"
#include "NX_Error.h"

#include <memory>
#include <string>

namespace NitroX
{
	NxDiscountGlob::NxDiscountGlob()
	{
		this->discLocList.resize(0);

	}

	std::string NxDiscountGlob::InputType()const
	{
		return "NxDiscountGlob";
	}
	// boiler plate :

	void NxDiscountGlob::AddDiscountLoc(std::shared_ptr<DiscountLoc> discLoc)
	{
		int i;
		int nbDiscLoc = (int)this->discLocList.size();
		for(i=0;i<nbDiscLoc;i++)
		{
			if(this->discLocList[i]->Ccy()==discLoc->Ccy())
			{
				this->discLocList[i] = discLoc;
				break;
			}
		}
		if(i>=nbDiscLoc)
		{
			this->discLocList.push_back(discLoc);
		}
	}
	
	std::shared_ptr<DiscountLoc> NxDiscountGlob::GetDiscountLoc(const std::string &ccy) const
	{
		int i;
		for(i=0;i<(int)this->discLocList.size();i++)
		{
			if(this->discLocList[i]->Ccy()==ccy)
			{
				return this->discLocList[i];
				break;
			}
		}
		// the currency is not in the list: raise
		std::string errMsg = "ERROR : No local discount curve found for " + ccy;
		throw NitroX::Error(errMsg);
	}

	double NxDiscountGlob::DiscountFactor(const NitroX::Date &date, const std::string &ccy) const
	{
		std::shared_ptr<DiscountLoc> locDiscount = this->GetDiscountLoc(ccy);
		return locDiscount->DiscountFactor(date);
	}

	double NxDiscountGlob::DiscountFactor(const NitroX::Date &toDate, const NitroX::Date &fromDate, const std::string &ccy) const
	{
		std::shared_ptr<DiscountLoc> locDiscount = this->GetDiscountLoc(ccy);
		return locDiscount->DiscountFactor(toDate, fromDate);
	}
}