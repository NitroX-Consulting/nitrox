#include "NX_IndexLoc_Abstract.h"

#include <memory>

namespace NitroX
{
	const std::shared_ptr<NitroX::DiscountLoc> IndexLoc::GetFundingPtr() const
	{
		return this->pFunding;
	}

	void IndexLoc::ChangeFundingPtr(std::shared_ptr<NitroX::DiscountLoc> newFundingPtr)
	{
		this->pFunding = newFundingPtr;
	}
}