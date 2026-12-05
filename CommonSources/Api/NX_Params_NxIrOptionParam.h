#ifndef __NX_PARAMS_NXIROPTIONPARAM_H__
#define __NX_PARAMS_NXIROPTIONPARAM_H__

#include <string>
#include <vector>
#include <memory>

#include "NX_Params_NxIndexParam.h"

namespace NitroX
{
	class NxIrOptionParam
	{
	private:
		std::string mName;
		std::string mUnderFixCcy;
		std::shared_ptr<NxIndexParam> pUnderFloatIndex;

		char mSettlement;		// C for cash settlement, S for swap delivery
		char mPremiumPayment;	// S for spot payment, F for forward payment
	public:
		NxIrOptionParam(){};
		NxIrOptionParam(const std::string underFixCcy, std::shared_ptr<NxIndexParam> underFloatIndex, char settlement, char premiumPayment);

		const std::string& Name()const;
		char Settlement()const;
		char PremiumPayment()const;
		std::string UnderFixCcy()const;
		std::shared_ptr<NxIndexParam> UnderFloatIndex()const;
	};
}

#endif /* __NX_PARAMS_NXIROPTIONPARAM_H__ */