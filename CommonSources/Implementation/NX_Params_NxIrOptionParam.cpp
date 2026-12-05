#include "NX_Params_NxIrOptionParam.h"

#include <memory>
#include <string>

namespace NitroX
{
	NxIrOptionParam::NxIrOptionParam(const std::string underFixCcy, std::shared_ptr<NxIndexParam> underFloatIndex, char settlement, char premiumPayment)
	{
		this->mUnderFixCcy=underFixCcy;
		this->pUnderFloatIndex=underFloatIndex;
		this->mSettlement=settlement;
		this->mPremiumPayment=premiumPayment;
		this->mName = this->mUnderFixCcy + "-" + this->pUnderFloatIndex->Ccy() +"-"+this->pUnderFloatIndex->Name();
	}

	const std::string& NxIrOptionParam::Name()const
	{
		return this->mName;
	}
	
	char NxIrOptionParam::Settlement()const
	{
		return this->mSettlement;
	}

	char NxIrOptionParam::PremiumPayment()const
	{
		return this->mPremiumPayment;
	}

	std::string NxIrOptionParam::UnderFixCcy() const
	{
		return this->mUnderFixCcy;
	}
	
	std::shared_ptr<NxIndexParam> NxIrOptionParam::UnderFloatIndex() const
	{
		return this->pUnderFloatIndex;
	}

}